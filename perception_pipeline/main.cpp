#include <algorithm>
#include <filesystem>
#include <iostream>
#include <limits>
#include <regex>
#include <stdexcept>
#include <string>
#include <vector>

#include "../tracking/tracker.hpp"
#include "../tracking/metrics.hpp"
#include "../tracking/multi_object_tracker.hpp"
#include "../tracking/ground_truth_reader.hpp"
#include "../tracking/evaluation.hpp"
#include "../tracking/report_export.hpp"
#include "../tracking/csv_report_export.hpp"
#include "frame_loader.hpp"
#include "trajectory_export.hpp"
#include "frame_export.hpp"

namespace fs = std::filesystem;

struct FrameFile {
    int number;
    std::string path;
};

std::vector<FrameFile> getFrameFiles(const std::string& folderPath) {
    if (!fs::is_directory(folderPath)) {
        throw std::runtime_error("Frames folder not found: " + folderPath);
    }
    const std::regex pattern("frame_([0-9]+)\\.txt");
    std::vector<FrameFile> files;
    for (const auto& entry : fs::directory_iterator(folderPath)) {
        if (!entry.is_regular_file()) continue;
        const auto name = entry.path().filename().string();
        std::smatch match;
        if (std::regex_match(name, match, pattern)) {
            const auto number = std::stoll(match[1].str());
            if (number > std::numeric_limits<int>::max()) {
                throw std::runtime_error("Frame number is too large: " + name);
            }
            files.push_back({static_cast<int>(number), entry.path().string()});
        } else if (name.rfind("frame_", 0) == 0 && entry.path().extension() == ".txt") {
            throw std::runtime_error("Invalid frame filename: " + name);
        }
    }
    std::sort(files.begin(), files.end(), [](const auto& first, const auto& second) {
        return first.number < second.number;
    });
    if (files.empty()) throw std::runtime_error("No frame files found in " + folderPath);
    for (std::size_t i = 1; i < files.size(); ++i) {
        if (static_cast<long long>(files[i].number) - files[i - 1].number != 1) {
            throw std::runtime_error("Duplicate or missing numbered frame before " + files[i].path +
                                     "; represent missed detections with an empty frame file");
        }
    }
    return files;
}

void removeStaleRunArtifacts(const fs::path& directory) {
    // These names belong to the pipeline and its visualization tool. Keep other
    // files and subdirectories, including outputs from different experiments.
    const std::regex generated("(track_[0-9]+\\.csv|tracker_frame_[0-9]+\\.png|trajectory_plot\\.png|tracking_demo\\.gif)");
    for (const auto& entry : fs::directory_iterator(directory)) {
        if ((entry.is_regular_file() || entry.is_symlink()) &&
            std::regex_match(entry.path().filename().string(), generated)) {
            fs::remove(entry.path());
        }
    }
}

int runPipeline(int argc, char** argv) {
    if (argc > 4) {
        throw std::runtime_error("Usage: perception_pipeline <frame_folder> [greedy|hungarian] [output_directory]");
    }
    const std::string frameFolder = argc > 1 ? argv[1] : "frames";
    const fs::path outputDirectory = argc > 3 ? argv[3] : "output";
    TrackerConfig config;
    config.velocitySmoothing = 0.0;
    if (argc > 2) {
        const std::string method = argv[2];
        if (method == "greedy") config.associationMethod = AssociationMethod::Greedy;
        else if (method == "hungarian") config.associationMethod = AssociationMethod::Hungarian;
        else throw std::runtime_error("Unknown association method: " + method);
    }

    // A report is the completion marker for this attempt. Old data may remain on
    // failure, but cannot be presented as a successfully completed new experiment.
    fs::remove(outputDirectory / "benchmark_report.csv");
    const auto frameFiles = getFrameFiles(frameFolder);
    const auto groundTruth = loadGroundTruth((fs::path(frameFolder) / "ground_truth_tracks.csv").string());
    MultiObjectTracker tracker(config);
    std::vector<FrameRecord> frameRecords;
    double totalAssociationRuntimeMs = 0.0;
    std::size_t processedAssociationFrames = 0;

    for (const auto& frame : frameFiles) {
        printFrameHeader(frame.number);
        const auto detections = loadFrame(frame.path);
        if (tracker.activeTrackCount() != 0 && !detections.empty()) {
            std::cout << "Association Method: "
                      << (config.associationMethod == AssociationMethod::Greedy ? "Greedy" : "Hungarian") << '\n';
        }
        const auto result = tracker.processFrame(frame.number, detections);
        frameRecords.insert(frameRecords.end(), result.records.begin(), result.records.end());
        totalAssociationRuntimeMs += result.associationRuntimeMs;
        if (result.associationExecuted) ++processedAssociationFrames;

        #ifdef HUNGARIAN_DEBUG
        for (const auto& match : result.matches) {
            std::cout << "Track ID " << match.trackId << " -> Detection " << match.detectionIndex << '\n';
        }
        #endif
        #ifdef TRACK_HISTORY_DEBUG
        for (const auto& match : result.matches) {
            printMatchResult(detections[match.detectionIndex], match.trackId);
        }
        for (const auto& record : result.records) {
            if (record.state == FrameState::Created) printNewTrackResult(record.position, record.trackId);
        }
        #endif
        for (int trackId : result.deletedTrackIds) {
            std::cout << "Deleting track " << trackId << " due to inactivity.\n";
        }
        #ifdef TRACK_HISTORY_DEBUG
        for (const auto& track : tracker.activeTrackSnapshot()) printTrackHistory(track);
        #endif
    }

    const auto allTracks = tracker.allTracks();
    const auto& metrics = tracker.metrics();
    BenchmarkReport report;
    auto datasetPath = fs::path(frameFolder).lexically_normal();
    if (datasetPath.filename().empty()) datasetPath = datasetPath.parent_path();
    report.datasetName = datasetPath.filename().string();
    report.associationMethod = config.associationMethod;
    report.evaluation = evaluateTracking(groundTruth, allTracks);
    report.trackerMetrics = metrics;
    report.totalAssociationRuntimeMs = totalAssociationRuntimeMs;
    report.processedAssociationFrames = processedAssociationFrames;

    fs::create_directories(outputDirectory);
    removeStaleRunArtifacts(outputDirectory);
    exportTrackHistories(allTracks, outputDirectory.string());
    exportFrameData(frameRecords, (outputDirectory / "frame_data.csv").string());
    exportEvaluationReport(report, outputDirectory.string());
    exportBenchmarkReportCsv(report, outputDirectory.string()); // Publish completion last.
    std::cout << "\nFinal Summary\nTotal tracks remaining: " << tracker.activeTrackCount() << '\n';
    printTrackerMetrics(metrics);
    std::cout << "Total Association Runtime (ms): " << totalAssociationRuntimeMs << '\n';
    std::cout << "Average Association Time (ms): "
              << (processedAssociationFrames ? totalAssociationRuntimeMs / processedAssociationFrames : 0.0) << '\n';
    return 0;
}

int main(int argc, char** argv) {
    try {
        return runPipeline(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << "Pipeline failed: " << error.what() << '\n';
        return 1;
    }
}

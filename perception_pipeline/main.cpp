#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <regex>
#include <stdexcept>
#include <string>
#include <vector>

#include "../tracking/tracker.hpp"
#include "../tracking/metrics.hpp"
#include "../tracking/kalman_filter.hpp"
#include "../tracking/association.hpp"
#include "../tracking/hungarian.hpp"
#include "../tracking/ground_truth_reader.hpp"
#include "../tracking/evaluation.hpp"
#include "../tracking/report_export.hpp"
#include "../tracking/csv_report_export.hpp"
#include "frame_loader.hpp"
#include "trajectory_export.hpp"
#include "frame_export.hpp"

namespace fs = std::filesystem;

struct ActiveTrack {
    Track track;
    KalmanFilter filter;
};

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

void recordFrame(std::vector<FrameRecord>& records, const Track& track,
                 int frame, FrameState state, double predictionError = 0.0) {
    records.push_back({frame, track.id, track.predictedPosition, track.position,
                       track.velocity, predictionError, state});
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
    std::vector<ActiveTrack> activeTracks;
    std::vector<Track> completedTracks;
    std::vector<FrameRecord> frameRecords;
    TrackerMetrics metrics;
    int nextTrackId = 0;
    double totalAssociationRuntimeMs = 0.0;
    std::size_t processedAssociationFrames = 0;

    for (const auto& frame : frameFiles) {
        printFrameHeader(frame.number);
        const auto detections = loadFrame(frame.path);
        std::vector<Point> predictions;
        for (auto& active : activeTracks) {
            active.filter.predict();
            active.track.predictedPosition = active.filter.position();
            predictions.push_back(active.track.predictedPosition);
        }

        std::vector<Association> associations;
        if (!predictions.empty() && !detections.empty()) {
            std::cout << "Association Method: "
                      << (config.associationMethod == AssociationMethod::Greedy ? "Greedy" : "Hungarian") << '\n';
            const auto start = std::chrono::steady_clock::now();
            if (config.associationMethod == AssociationMethod::Greedy) {
                associations = greedyAssignment(predictions, detections, config.maxAssociationDistanceSquared);
            } else {
                associations = hungarianAssignment(buildCostMatrix(predictions, detections));
            }
            const auto end = std::chrono::steady_clock::now();
            totalAssociationRuntimeMs += std::chrono::duration<double, std::milli>(end - start).count();
            ++processedAssociationFrames;
        }
        #ifdef HUNGARIAN_DEBUG
        for (const auto& association : associations) {
            std::cout << "Track index " << association.trackIndex
                      << " -> Detection " << association.detectionIndex << '\n';
        }
        #endif
        std::vector<bool> trackUsed(activeTracks.size(), false);
        std::vector<bool> detectionUsed(detections.size(), false);
        for (const auto& association : associations) {
            auto& active = activeTracks[association.trackIndex];
            const auto& detection = detections[association.detectionIndex];
            const auto predicted = active.track.predictedPosition;
            const double error = std::sqrt(squaredDistance(predicted, detection));
            active.filter.update(detection);
            recordTrackObservation(active.track, active.filter.position(), active.filter.velocity(),
                                   predicted, error, frame.number);
            metrics.totalPredictionError += error;
            metrics.maxPredictionError = std::max(metrics.maxPredictionError, error);
            ++metrics.predictionSamples;
            ++metrics.successfulAssociations;
            recordFrame(frameRecords, active.track, frame.number, FrameState::Matched, error);
            trackUsed[association.trackIndex] = true;
            detectionUsed[association.detectionIndex] = true;
            #ifdef TRACK_HISTORY_DEBUG
            printMatchResult(detection, active.track.id);
            #endif
        }
        for (std::size_t i = 0; i < activeTracks.size(); ++i) {
            if (trackUsed[i]) continue;
            auto& active = activeTracks[i];
            active.track.position = active.filter.position();
            active.track.velocity = active.filter.velocity();
            ++active.track.missedFrames;
            ++metrics.missedAssociations;
            // Predictions are visible for debugging, but are not observations
            // and must not earn evaluation credit in track.history.
            recordFrame(frameRecords, active.track, frame.number, FrameState::Predicted);
        }
        for (std::size_t i = 0; i < detections.size(); ++i) {
            if (detectionUsed[i]) continue;
            ActiveTrack active;
            active.track = createTrack(nextTrackId++, detections[i], frame.number);
            active.filter.initialize(detections[i]);
            recordFrame(frameRecords, active.track, frame.number, FrameState::Created);
            activeTracks.push_back(active);
            ++metrics.tracksCreated;
            #ifdef TRACK_HISTORY_DEBUG
            printNewTrackResult(detections[i], active.track.id);
            #endif
        }
        for (int i = static_cast<int>(activeTracks.size()) - 1; i >= 0; --i) {
            if (activeTracks[i].track.missedFrames > config.maxMissedFrames) {
                std::cout << "Deleting track " << activeTracks[i].track.id << " due to inactivity.\n";
                completedTracks.push_back(activeTracks[i].track);
                activeTracks.erase(activeTracks.begin() + i);
                ++metrics.tracksDeleted;
            }
        }
        #ifdef TRACK_HISTORY_DEBUG
        for (const auto& active : activeTracks) printTrackHistory(active.track);
        #endif
    }

    std::vector<Track> allTracks = completedTracks;
    for (const auto& active : activeTracks) allTracks.push_back(active.track);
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
    std::cout << "\nFinal Summary\nTotal tracks remaining: " << activeTracks.size() << '\n';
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

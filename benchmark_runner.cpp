#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <iostream>
#include <string>
#include <vector>

#include "tracking/csv_aggregator.hpp"
#include "tracking/benchmark_results_export.hpp"
#include "tracking/config.hpp"

namespace fs = std::filesystem;

struct BenchmarkDataset {
    std::string datasetName;
    std::string datasetPath;
};

struct BenchmarkExperiment {
    std::string datasetName;
    std::string datasetPath;
    AssociationMethod associationMethod;
};

std::string methodName(AssociationMethod method) {
    return method == AssociationMethod::Greedy ? "greedy" : "hungarian";
}

fs::path experimentDirectory(const BenchmarkExperiment& experiment) {
    return fs::path("output") / experiment.datasetName / methodName(experiment.associationMethod);
}

std::string buildCommand(const BenchmarkExperiment& experiment) {
    return "./bin/perception_pipeline " + experiment.datasetPath + " " +
        methodName(experiment.associationMethod) + " " + experimentDirectory(experiment).generic_string();
}

bool runExperiment(const BenchmarkExperiment& experiment) {
    const auto report = experimentDirectory(experiment) / "benchmark_report.csv";
    try {
        fs::remove(report); // An exit-zero child must produce a new completion marker.
        const auto command = buildCommand(experiment);
        std::cout << "Dataset: " << experiment.datasetName << '\n'
                  << "Association Method: " << methodName(experiment.associationMethod) << '\n'
                  << "Command:\n" << command << "\n\n" << std::flush;
        const int result = std::system(command.c_str());
        if (result != 0) {
            throw std::runtime_error("Pipeline process status " + std::to_string(result));
        }
        if (!fs::is_regular_file(report)) {
            throw std::runtime_error("Pipeline did not produce a fresh benchmark_report.csv");
        }
        std::ifstream input(report);
        std::string header, row;
        const std::string expected = experiment.datasetName + "," +
            (experiment.associationMethod == AssociationMethod::Greedy ? "Greedy" : "Hungarian");
        if (!std::getline(input, header) || !std::getline(input, row) ||
            (header != "Dataset,Method" && header.rfind("Dataset,Method,", 0) != 0) ||
            (row != expected && row.rfind(expected + ",", 0) != 0)) {
            throw std::runtime_error("Fresh report has missing or incorrect experiment identity");
        }
        std::cout << "Experiment completed successfully.\n\n";
        return true;
    } catch (const std::exception& error) {
        std::error_code cleanupError;
        fs::remove(report, cleanupError);
        if (cleanupError) std::cerr << "Could not invalidate failed report: " << cleanupError.message() << '\n';
        std::cerr << "Experiment failed: " << experiment.datasetName << " / "
                  << methodName(experiment.associationMethod) << ": " << error.what() << '\n';
        return false;
    }
}

void removeSummaries() {
    fs::remove("output/benchmark_results.csv");
    fs::remove("docs/BENCHMARK_RESULTS.md");
}

int runBenchmarks() {
    removeSummaries(); // Never leave an earlier summary looking like this run's result.
    const std::vector<BenchmarkDataset> datasets{
        {"prediction_demo_clean", "perception_pipeline/frames/prediction_demo_clean"},
        {"prediction_demo_noisy", "perception_pipeline/frames/prediction_demo_noisy"},
        {"acceleration_demo", "perception_pipeline/frames/acceleration_demo"},
        {"curved_demo", "perception_pipeline/frames/curved_demo"},
        {"occlusion_demo", "perception_pipeline/frames/occlusion_demo"},
        {"crossing_demo", "perception_pipeline/frames/crossing_demo"},
        {"false_detection_demo", "perception_pipeline/frames/false_detection_demo"}
    };
    std::vector<fs::path> successfulReports;
    std::vector<BenchmarkExperiment> failedExperiments;
    for (const auto& dataset : datasets) {
        for (const auto method : {AssociationMethod::Greedy, AssociationMethod::Hungarian}) {
            const BenchmarkExperiment experiment{dataset.datasetName, dataset.datasetPath, method};
            if (runExperiment(experiment)) successfulReports.push_back(experimentDirectory(experiment) / "benchmark_report.csv");
            else failedExperiments.push_back(experiment);
        }
    }
    std::cout << "=====================================\nBenchmark Summary\n"
              << "=====================================\nSuccessful Experiments: " << successfulReports.size()
              << "\nFailed Experiments: " << failedExperiments.size() << '\n';
    for (const auto& experiment : failedExperiments) {
        std::cout << experiment.datasetName << " - " << methodName(experiment.associationMethod) << '\n';
    }
    if (successfulReports.empty()) {
        std::cerr << "No benchmark summaries published: no experiments succeeded.\n";
        return 1;
    }
    try {
        aggregateBenchmarkReports("output", successfulReports);
        exportBenchmarkResultsMarkdown("output/benchmark_results.csv", "docs/BENCHMARK_RESULTS.md", failedExperiments.size());
    } catch (...) {
        // Neither summary may advertise a run if validation/publication failed.
        std::error_code error;
        fs::remove("output/benchmark_results.csv", error);
        if (error) std::cerr << "Could not invalidate CSV summary: " << error.message() << '\n';
        fs::remove("docs/BENCHMARK_RESULTS.md", error);
        if (error) std::cerr << "Could not invalidate Markdown summary: " << error.message() << '\n';
        throw;
    }
    if (!failedExperiments.empty()) {
        std::cerr << "Partial benchmark summaries contain only this run's successful experiments.\n";
        return 1;
    }
    return 0;
}

int main() {
    try {
        return runBenchmarks();
    } catch (const std::exception& error) {
        std::cerr << "Benchmark run failed: " << error.what() << '\n';
        return 1;
    }
}

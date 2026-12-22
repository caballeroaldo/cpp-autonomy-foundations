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

struct BenchmarkOptions {
    fs::path pipeline = AUTONOMY_DEFAULT_PIPELINE;
    fs::path framesRoot = AUTONOMY_DEFAULT_FRAMES;
    fs::path output = AUTONOMY_DEFAULT_OUTPUT;
    fs::path summary;
};

// std::system uses a POSIX shell on the supported macOS/Linux targets.
std::string shellQuote(const std::string& value) {
    std::string result = "'";
    for (char c : value) result += c == '\'' ? "'\\''" : std::string(1, c);
    return result + "'";
}

BenchmarkOptions parseOptions(int argc, char** argv) {
    BenchmarkOptions options;
    for (int i = 1; i < argc; i += 2) {
        if (i + 1 >= argc) throw std::runtime_error("Missing value for " + std::string(argv[i]));
        const std::string key = argv[i];
        const fs::path value = fs::absolute(argv[i + 1]).lexically_normal();
        if (key == "--pipeline") options.pipeline = value;
        else if (key == "--frames-root") options.framesRoot = value;
        else if (key == "--output") options.output = value;
        else if (key == "--summary") options.summary = value;
        else throw std::runtime_error("Unknown option: " + key);
    }
    if (options.summary.empty()) options.summary = options.output / "BENCHMARK_RESULTS.md";
    if (fs::absolute(options.summary).lexically_normal() ==
        fs::absolute(options.output / "benchmark_results.csv").lexically_normal()) {
        throw std::runtime_error("CSV and Markdown summaries must use different output paths");
    }
    return options;
}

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

fs::path experimentDirectory(const BenchmarkExperiment& experiment, const BenchmarkOptions& options) {
    return options.output / experiment.datasetName / methodName(experiment.associationMethod);
}

std::string buildCommand(const BenchmarkExperiment& experiment, const BenchmarkOptions& options) {
    return shellQuote(options.pipeline.string()) + " " + shellQuote(experiment.datasetPath) + " " +
        shellQuote(methodName(experiment.associationMethod)) + " " +
        shellQuote(experimentDirectory(experiment, options).string());
}

bool runExperiment(const BenchmarkExperiment& experiment, const BenchmarkOptions& options) {
    const auto report = experimentDirectory(experiment, options) / "benchmark_report.csv";
    try {
        fs::remove(report); // An exit-zero child must produce a new completion marker.
        const auto command = buildCommand(experiment, options);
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

void removeSummaries(const BenchmarkOptions& options) {
    fs::remove(options.output / "benchmark_results.csv");
    fs::remove(options.summary);
}

int runBenchmarks(const BenchmarkOptions& options) {
    removeSummaries(options); // Never leave an earlier summary looking like this run's result.
    const std::vector<BenchmarkDataset> datasets{
        {"prediction_demo_clean", (options.framesRoot / "prediction_demo_clean").string()},
        {"prediction_demo_noisy", (options.framesRoot / "prediction_demo_noisy").string()},
        {"acceleration_demo", (options.framesRoot / "acceleration_demo").string()},
        {"curved_demo", (options.framesRoot / "curved_demo").string()},
        {"occlusion_demo", (options.framesRoot / "occlusion_demo").string()},
        {"crossing_demo", (options.framesRoot / "crossing_demo").string()},
        {"false_detection_demo", (options.framesRoot / "false_detection_demo").string()}
    };
    std::vector<fs::path> successfulReports;
    std::vector<BenchmarkExperiment> failedExperiments;
    for (const auto& dataset : datasets) {
        for (const auto method : {AssociationMethod::Greedy, AssociationMethod::Hungarian}) {
            const BenchmarkExperiment experiment{dataset.datasetName, dataset.datasetPath, method};
            if (runExperiment(experiment, options)) successfulReports.push_back(experimentDirectory(experiment, options) / "benchmark_report.csv");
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
        aggregateBenchmarkReports(options.output.string(), successfulReports);
        exportBenchmarkResultsMarkdown((options.output / "benchmark_results.csv").string(), options.summary.string(), failedExperiments.size());
    } catch (...) {
        // Neither summary may advertise a run if validation/publication failed.
        std::error_code error;
        fs::remove(options.output / "benchmark_results.csv", error);
        if (error) std::cerr << "Could not invalidate CSV summary: " << error.message() << '\n';
        fs::remove(options.summary, error);
        if (error) std::cerr << "Could not invalidate Markdown summary: " << error.message() << '\n';
        throw;
    }
    if (!failedExperiments.empty()) {
        std::cerr << "Partial benchmark summaries contain only this run's successful experiments.\n";
        return 1;
    }
    return 0;
}

int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string(argv[1]) == "--help") {
            std::cout << "Usage: benchmark_runner [--pipeline FILE] [--frames-root DIR] "
                      << "[--output DIR] [--summary FILE]\n";
            return 0;
        }
        return runBenchmarks(parseOptions(argc, argv));
    } catch (const std::exception& error) {
        std::cerr << "Benchmark run failed: " << error.what() << '\n';
        return 1;
    }
}

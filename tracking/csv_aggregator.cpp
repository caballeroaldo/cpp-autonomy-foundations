#include "csv_aggregator.hpp"
#include "artifact_io.hpp"

#include <algorithm>
#include <fstream>
#include <set>
#include <stdexcept>

namespace fs = std::filesystem;

void aggregateBenchmarkReports(const std::string& outputDirectory,
                               const std::vector<fs::path>& reportPaths) {
    std::vector<fs::path> reports = reportPaths;
    std::sort(reports.begin(), reports.end());
    std::string header;
    std::vector<std::string> rows;
    std::set<std::string> experiments;
    // Validate all inputs before replacing the previous aggregate.
    for (const auto& path : reports) {
        std::ifstream input(path);
        std::string currentHeader, row, extra;
        if (!input || !std::getline(input, currentHeader) || !std::getline(input, row) ||
            (currentHeader != "Dataset,Method" && currentHeader.rfind("Dataset,Method,", 0) != 0) ||
            row.empty() || row.back() == ',' || row.find(",,") != std::string::npos ||
            std::count(currentHeader.begin(), currentHeader.end(), ',') != std::count(row.begin(), row.end(), ',')) {
            throw std::runtime_error("Invalid benchmark report: " + path.string());
        }
        while (std::getline(input, extra)) {
            if (extra.find_first_not_of(" \t\r") != std::string::npos) {
                throw std::runtime_error("Expected one experiment row in " + path.string());
            }
        }
        if (input.bad()) throw std::runtime_error("Could not read benchmark report: " + path.string());
        if (header.empty()) header = currentHeader;
        if (header != currentHeader) throw std::runtime_error("Benchmark report headers differ: " + path.string());
        const auto firstComma = row.find(',');
        const auto secondComma = row.find(',', firstComma + 1);
        if (firstComma == 0 || firstComma == std::string::npos || firstComma + 1 == row.size() ||
            secondComma == firstComma + 1 || !experiments.insert(row.substr(0, secondComma)).second) {
            throw std::runtime_error("Invalid or duplicate benchmark experiment in " + path.string());
        }
        rows.push_back(row);
    }
    artifact_io::writeFile(fs::path(outputDirectory) / "benchmark_results.csv", [&](std::ostream& output) {
        if (!header.empty()) output << header << '\n';
        for (const auto& row : rows) output << row << '\n';
    });
}

void aggregateBenchmarkReports(const std::string& outputDirectory) {
    fs::create_directories(outputDirectory);
    std::vector<fs::path> reports;
    for (const auto& entry : fs::recursive_directory_iterator(outputDirectory)) {
        if (entry.is_regular_file() && entry.path().filename() == "benchmark_report.csv") {
            reports.push_back(entry.path());
        }
    }
    aggregateBenchmarkReports(outputDirectory, reports);
}

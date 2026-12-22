#include "benchmark_results_export.hpp"
#include "artifact_io.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <vector>

void exportBenchmarkResultsMarkdown(const std::string& benchmarkResultsCsv, const std::string& outputFile,
                                    std::size_t failedExperiments) {
    std::ifstream input(benchmarkResultsCsv);
    if (!input) throw std::runtime_error("Unable to open benchmark results: " + benchmarkResultsCsv);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(input, line)) lines.push_back(line);
    if (input.bad()) throw std::runtime_error("Unable to read benchmark results: " + benchmarkResultsCsv);
    artifact_io::writeFile(outputFile, [&](std::ostream& markdown) {
        markdown << "# Benchmark Results\n\n";
        if (failedExperiments != 0) {
            markdown << "Partial run: " << failedExperiments << " experiments failed. "
                     << "This table contains only successful experiments from this invocation.\n\n";
        }
        bool header = true;
        for (auto row : lines) {
            std::replace(row.begin(), row.end(), ',', '|');
            markdown << "| " << row << " |\n";
            if (header) {
                const auto columns = std::count(row.begin(), row.end(), '|') + 1;
                markdown << '|';
                for (int i = 0; i < columns; ++i) markdown << " --- |";
                markdown << '\n';
                header = false;
            }
        }
    });
}

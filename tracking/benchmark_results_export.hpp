#ifndef BENCHMARK_RESULTS_EXPORT_HPP
#define BENCHMARK_RESULTS_EXPORT_HPP

#include <string>
#include <cstddef>

void exportBenchmarkResultsMarkdown(
    const std::string& benchmarkResultsCsv,
    const std::string& outputFile,
    std::size_t failedExperiments = 0);

#endif
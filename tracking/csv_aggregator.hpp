#ifndef CSV_AGGREGATOR_HPP
#define CSV_AGGREGATOR_HPP

#include <string>
#include <vector>
#include <filesystem>

void aggregateBenchmarkReports(
    const std::string& outputDirectory);

// Aggregate only an explicit current-run manifest; reject malformed/duplicate reports.
void aggregateBenchmarkReports(const std::string& outputDirectory,
                               const std::vector<std::filesystem::path>& reportPaths);

#endif
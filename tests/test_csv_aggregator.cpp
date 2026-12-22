#include <fstream>
#include <iostream>
#include <iterator>
#include <set>

#include "../tracking/csv_aggregator.hpp"
#include "test_support.hpp"

int main(int argc, char** argv) {
    try {
        TemporaryDirectory temporary;
        const auto output = temporary.path() / "output";
        if (argc > 1) {
            require(argc == 2 && std::string(argv[1]) == "missing_output",
                    "Unknown CSV aggregator test case");
            aggregateBenchmarkReports(output.string());
            require(std::filesystem::is_regular_file(output / "benchmark_results.csv"),
                    "Aggregation must create its output when no reports exist yet");
            std::cout << "Missing-output regression passed.\n";
            return 0;
        }
        const std::string header = "Dataset,Method,IdentitySwitches";
        const std::set<std::string> expected{
            "clean,Greedy,0", "clean,Hungarian,1"};
        std::vector<std::filesystem::path> manifest;
        int index = 0;
        for (const auto& row : expected) {
            auto folder = output / std::to_string(index++);
            std::filesystem::create_directories(folder);
            manifest.push_back(folder / "benchmark_report.csv");
            std::ofstream report(manifest.back());
            require(static_cast<bool>(report), "Unable to create test report");
            report << header << '\n' << row << '\n';
        }
        for (int run = 0; run < 2; ++run) {
            aggregateBenchmarkReports(output.string());
            std::ifstream result(output / "benchmark_results.csv");
            require(static_cast<bool>(result), "Missing aggregate output");
            std::string line;
            require(static_cast<bool>(std::getline(result, line)) && line == header,
                    "Aggregate header mismatch");
            std::set<std::string> rows;
            int count = 0;
            while (std::getline(result, line)) {
                rows.insert(line);
                ++count;
            }
            require(count == 2 && rows == expected, "Aggregate must contain exactly the two fixture rows");
        }
        const auto extra = output / "unregistered";
        std::filesystem::create_directory(extra);
        std::ofstream(extra / "benchmark_report.csv") << header << "\nstale,Greedy,99\n";
        aggregateBenchmarkReports(output.string(), manifest);
        auto readAggregate = [&]() {
            std::ifstream input(output / "benchmark_results.csv");
            return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
        };
        const auto complete = readAggregate();
        require(complete.find("stale") == std::string::npos, "Explicit manifest must exclude unregistered reports");
        const auto bad = temporary.path() / "invalid.csv";
        auto invalidManifest = manifest;
        invalidManifest.push_back(bad);
        for (const auto& content : std::vector<std::string>{
                std::string(), header + "\n", "Dataset,Method,Other\nnew,Greedy,0\n",
                header + "\nclean,Greedy,9\n", header + "\nnew,Greedy,0\nextra,Greedy,1\n",
                header + "\nnew,Greedy,\n"}) {
            std::ofstream(bad) << content;
            bool rejected = false;
            try { aggregateBenchmarkReports(output.string(), invalidManifest); }
            catch (const std::runtime_error&) { rejected = true; }
            require(rejected, "Malformed, inconsistent, or duplicate reports must fail aggregation");
            require(readAggregate() == complete, "Invalid input must not overwrite the previous complete aggregate");
        }
        std::cout << "CSV aggregation checks passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}

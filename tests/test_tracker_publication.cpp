#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "multi_object_tracker.hpp"
#include "evaluation.hpp"
#include "report_export.hpp"
#include "csv_report_export.hpp"
#include "csv_aggregator.hpp"
#include "benchmark_results_export.hpp"
#include "../perception_pipeline/frame_export.hpp"
#include "test_support.hpp"

namespace {
    std::string readText(const std::filesystem::path& path) {
        std::ifstream input(path);
        require(static_cast<bool>(input), "Missing output: " + path.string());
        return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    }

    std::vector<std::map<std::string, std::string>> readCsv(const std::filesystem::path& path) {
        std::istringstream input(readText(path));
        std::string line, field;
        require(static_cast<bool>(std::getline(input, line)), "Missing CSV header");
        std::istringstream header(line);
        std::vector<std::string> fields;
        while (std::getline(header, field, ',')) fields.push_back(field);
        std::vector<std::map<std::string, std::string>> rows;
        while (std::getline(input, line)) {
            std::istringstream values(line);
            std::map<std::string, std::string> row;
            for (const auto& name : fields) {
                require(static_cast<bool>(std::getline(values, field, ',')) && !field.empty(), "Missing CSV value: " + name);
                require(row.emplace(name, field).second, "Duplicate CSV column");
            }
            require(!std::getline(values, field, ','), "Unexpected extra CSV value");
            rows.push_back(row);
        }
        return rows;
    }

    void testHistories(TrackerConfig config) {
        MultiObjectTracker tracker(config);
        require(tracker.confirmedTracks().empty(), "New tracker publishes nothing");
        const auto birth = tracker.processFrame(10, {{0, 0}});
        require(tracker.confirmedTracks().empty() && birth.records[0].trackStatus == TrackStatus::Tentative,
                "Candidate birth must remain diagnostic");
        const auto second = tracker.processFrame(11, {{0, 0}});
        require(tracker.confirmedTracks().empty() && second.records[0].trackStatus == TrackStatus::Tentative,
                "Two hits must not be published with the three-hit default");
        const auto promotion = tracker.processFrame(12, {{0, 0}});
        require(promotion.records[0].trackStatus == TrackStatus::Confirmed, "Promotion frame status");
        auto published = tracker.confirmedTracks();
        require(published.size() == 1 && published[0].id == 0 && published[0].confirmedAtFrame == 12 &&
                published[0].history.size() == 1 && published[0].history[0].frameNumber == 12,
                "Published observations start exactly at confirmation");
        const GroundTruthObject truth{0, {{10, {0, 0}}, {11, {0, 0}}, {12, {0, 0}}}};
        requireNear(evaluateTracking({truth}, published).identityPreservationRate, 1.0 / 3.0,
                    "Evaluation must account for the confirmation delay");
        requireNear(evaluateTracking({truth}, tracker.allTracks()).identityPreservationRate, 1.0,
                    "Raw diagnostic observations remain available");
        published[0].history.clear();
        tracker.processFrame(13, {{0, 0}});
        const auto coast = tracker.processFrame(14, {});
        require(coast.records[0].state == FrameState::Predicted && coast.records[0].trackStatus == TrackStatus::Confirmed,
                "Prediction and confirmation status are independent fields");
        require(tracker.confirmedTracks()[0].history.size() == 2 && tracker.allTracks()[0].history.size() == 4,
                "Publication copies must not mutate diagnostic history or add predictions");
        require(birth.records[0].trackStatus == TrackStatus::Tentative && second.records[0].trackStatus == TrackStatus::Tentative,
                "Later confirmation must not rewrite earlier frame statuses");
        config.minConsecutiveHits = 1;
        MultiObjectTracker immediate(config);
        const auto created = immediate.processFrame(7, {{1, 2}});
        require(created.records[0].trackStatus == TrackStatus::Confirmed &&
                immediate.confirmedTracks()[0].history[0].frameNumber == 7, "Immediate confirmation publishes birth");
    }

    void testCompleted(TrackerConfig config) {
        config.minConsecutiveHits = 2;
        config.maxMissedFrames = 0;
        MultiObjectTracker tracker(config);
        tracker.processFrame(0, {{0, 0}, {100, 0}});
        tracker.processFrame(1, {{0, 0}});
        tracker.processFrame(2, {});
        require(tracker.allTracks().size() == 2 && tracker.allTracks()[0].id == 1, "Raw deletion ordering");
        const auto completed = tracker.confirmedTracks();
        require(completed.size() == 1 && completed[0].id == 0 && completed[0].history.size() == 1 &&
                completed[0].history[0].frameNumber == 1, "Completed confirmed history survives; rejected candidate is excluded");
        tracker.processFrame(3, {{200, 0}});
        require(tracker.confirmedTracks().size() == 1, "New unconfirmed candidate cannot erase completed publication");
        tracker.processFrame(4, {{200, 0}});
        const auto both = tracker.confirmedTracks();
        require(both.size() == 2 && both[0].id == 0 && both[1].id == 2 && both[1].history[0].frameNumber == 4,
                "Publication preserves completed-then-active order and stable IDs");
    }

    void testMetricsReset(TrackerConfig config) {
        MultiObjectTracker tracker(config);
        tracker.processFrame(0, {{0, 0}, {100, 0}});
        require(tracker.metrics().tracksCreated == 2 && tracker.metrics().tracksConfirmed == 0, "Births are not confirmations");
        tracker.processFrame(1, {{0, 0}});
        require(tracker.metrics().tentativeTracksDeleted == 1, "Count rejected candidate once");
        tracker.processFrame(2, {{0, 0}});
        tracker.processFrame(3, {{0, 0}});
        for (int frame = 4; frame <= 7; ++frame) tracker.processFrame(frame, {});
        const auto metrics = tracker.metrics();
        require(metrics.tracksCreated == 2 && metrics.tracksDeleted == 2 && metrics.tracksConfirmed == 1 &&
                metrics.tentativeTracksDeleted == 1 && metrics.successfulAssociations == 3 && metrics.missedAssociations == 5,
                "Lifecycle totals include both statuses without double-counting confirmations/deletions");
        tracker.reset();
        require(tracker.confirmedTracks().empty() && tracker.allTracks().empty() &&
                tracker.metrics().tracksConfirmed == 0 && tracker.metrics().tentativeTracksDeleted == 0,
                "Reset clears publication and lifecycle counters");
        config.minConsecutiveHits = 1;
        MultiObjectTracker immediate(config);
        immediate.processFrame(0, {{0, 0}, {100, 0}});
        immediate.processFrame(1, {});
        require(immediate.metrics().tracksConfirmed == 2 && immediate.metrics().tentativeTracksDeleted == 0,
                "Immediate confirmations count births, not subsequent misses");
    }

    void testReports() {
        TemporaryDirectory temporary;
        TrackerConfig config;
        config.associationMethod = AssociationMethod::Greedy;
        config.minConsecutiveHits = 2;
        config.maxMissedFrames = 0;
        config.maxAssociationDistanceSquared = 25.0;
        MultiObjectTracker tracker(config);
        std::vector<FrameRecord> records;
        for (int frame = 0; frame <= 2; ++frame) {
            const auto result = tracker.processFrame(frame, frame == 0 ? std::vector<Point>{{0, 0}, {100, 0}} :
                frame == 1 ? std::vector<Point>{{0, 0}} : std::vector<Point>{});
            records.insert(records.end(), result.records.begin(), result.records.end());
        }
        BenchmarkReport report;
        report.datasetName = "publication";
        report.associationMethod = config.associationMethod;
        report.trackerConfig = config;
        report.trackerMetrics = tracker.metrics();
        report.evaluation = evaluateTracking({{0, {{0, {0, 0}}, {1, {0, 0}}, {2, {0, 0}}}}}, tracker.confirmedTracks());
        const auto first = temporary.path() / "first";
        exportBenchmarkReportCsv(report, first.string());
        exportEvaluationReport(report, first.string());
        exportFrameData(records, (first / "frame_data.csv").string());
        const auto rows = readCsv(first / "benchmark_report.csv");
        require(rows.size() == 1, "One report row");
        const auto& row = rows[0];
        for (const auto& expected : std::map<std::string, std::string>{
                {"TracksCreated", "2"}, {"TracksDeleted", "2"}, {"TracksConfirmed", "1"},
                {"TentativeTracksDeleted", "1"}, {"MaxAssociationDistanceSquared", "25"},
                {"MinConsecutiveHits", "2"}, {"TentativeMaxMissedFrames", "0"}, {"MaxMissedFrames", "0"},
                {"PublicationPolicy", "confirmed_from_confirmation"}}) {
            require(row.at(expected.first) == expected.second, "Report field: " + expected.first);
        }
        requireNear(std::stod(row.at("IdentityPreservationRate")), 33.3333, "Serialized confirmation-aware score");
        const auto markdown = readText(first / "metrics.md");
        require(markdown.find("| Tracks Confirmed | 1 |") != std::string::npos &&
                markdown.find("| Tentative Tracks Deleted | 1 |") != std::string::npos &&
                markdown.find("| Minimum Consecutive Hits | 2 |") != std::string::npos &&
                markdown.find("confirmed_from_confirmation") != std::string::npos, "Markdown lifecycle/policy metadata");
        const auto frameRows = readCsv(first / "frame_data.csv");
        require(frameRows.size() == 5, "All diagnostic states remain exported");
        for (const auto& frame : frameRows) {
            const bool confirmed = frame.at("track_id") == "0" && frame.at("frame") != "0";
            require(frame.at("track_status") == (confirmed ? "confirmed" : "tentative"), "Historical CSV status");
        }
        report.datasetName = "other";
        const auto second = temporary.path() / "second";
        exportBenchmarkReportCsv(report, second.string());
        aggregateBenchmarkReports(temporary.path().string(), {first / "benchmark_report.csv", second / "benchmark_report.csv"});
        const auto aggregate = readCsv(temporary.path() / "benchmark_results.csv");
        require(aggregate.size() == 2 && aggregate[0].at("TracksConfirmed") == "1" &&
                aggregate[1].at("PublicationPolicy") == "confirmed_from_confirmation", "Aggregator retains new fields");
        exportBenchmarkResultsMarkdown((temporary.path() / "benchmark_results.csv").string(),
                                       (temporary.path() / "summary.md").string());
        require(readText(temporary.path() / "summary.md").find("TentativeTracksDeleted") != std::string::npos,
                "Aggregate Markdown retains lifecycle columns");
    }
}

int main(int argc, char** argv) {
    try {
        require(argc >= 2, "Expected publication case");
        const std::string name = argv[1];
        if (name == "reports") {
            require(argc == 2, "Reports case takes no method");
            testReports();
        } else {
            require(argc == 3, "Expected association method");
            const std::string method = argv[2];
            require(method == "greedy" || method == "hungarian", "Unknown association method");
            TrackerConfig config;
            config.associationMethod = method == "greedy" ? AssociationMethod::Greedy : AssociationMethod::Hungarian;
            if (name == "histories") testHistories(config);
            else if (name == "completed") testCompleted(config);
            else if (name == "metrics_reset") testMetricsReset(config);
            else throw std::runtime_error("Unknown publication case: " + name);
        }
        std::cout << "PASSED: " << name << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}

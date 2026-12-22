#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <stdexcept>
#include <string>

#include "../tracking/artifact_io.hpp"
#include "opencv_video_source.hpp"

namespace fs = std::filesystem;

namespace {
    // Keep arbitrary local paths/backend names inside a Markdown table cell.
    std::string tableText(const std::string& value) {
        std::string escaped;
        for (char character : value) {
            switch (character) {
                case '&': escaped += "&amp;"; break;
                case '<': escaped += "&lt;"; break;
                case '>': escaped += "&gt;"; break;
                case '|': escaped += "&#124;"; break;
                case '`': escaped += "&#96;"; break;
                case '\\': escaped += "&#92;"; break;
                case '\n': escaped += "&#10;"; break;
                case '\r': escaped += "&#13;"; break;
                default: escaped += character;
            }
        }
        return escaped;
    }

    void prepareOutput(const fs::path& input, const fs::path& output) {
        // Check every reserved path before deleting anything: lexical aliases,
        // symlinks, and hard links must never cause the input to be removed.
        for (const auto* name : {"ingestion_report.md", "frame_manifest.csv"}) {
            const auto destination = output / name;
            if (fs::weakly_canonical(input) == fs::weakly_canonical(destination) ||
                (fs::exists(input) && fs::exists(destination) && fs::equivalent(input, destination))) {
                throw std::runtime_error("Video input collides with reserved output: " + destination.string());
            }
        }
        fs::create_directories(output);
        // Invalidate completion first, even if opening the new source later fails.
        // Never remove directories or their contents to make room for an artifact.
        for (const auto* name : {"ingestion_report.md", "frame_manifest.csv"}) {
            const auto destination = output / name;
            if (fs::is_symlink(destination) || fs::is_regular_file(destination)) fs::remove(destination);
            else if (fs::exists(destination)) {
                throw std::runtime_error("Reserved artifact is not a file: " + destination.string());
            }
        }
    }

    void writeOptional(std::ostream& output, const std::optional<double>& value) {
        if (value) output << *value;
        else output << "unavailable";
    }

    int runIngestion(int argc, char** argv) {
        if (argc == 2 && std::string(argv[1]) == "--help") {
            std::cout << "Usage: video_ingestion <video_file> <output_directory>\n";
            return 0;
        }
        if (argc != 3 || std::string(argv[1]).empty() || std::string(argv[2]).empty()) {
            throw std::invalid_argument("Usage: video_ingestion <video_file> <output_directory>");
        }
        const auto input = fs::absolute(argv[1]).lexically_normal();
        const auto output = fs::absolute(argv[2]).lexically_normal();
        prepareOutput(input, output);
        OpenCvVideoSource source(input.string());
        std::uint64_t framesWithTimestamps = 0;
        // Stream rows rather than retaining images or an unbounded manifest in memory.
        artifact_io::writeFile(output / "frame_manifest.csv", [&](std::ostream& manifest) {
            manifest.imbue(std::locale::classic());
            manifest << std::setprecision(std::numeric_limits<double>::max_digits10)
                     << "frame_number,width,height,timestamp_seconds\n";
            while (const auto frame = source.next()) {
                manifest << frame->frameNumber << ',' << frame->image.cols << ',' << frame->image.rows << ',';
                if (frame->timestampSeconds) {
                    manifest << *frame->timestampSeconds;
                    ++framesWithTimestamps;
                }
                manifest << '\n';
            }
        });
        // Completion is published only after decoding and manifest publication.
        artifact_io::writeFile(output / "ingestion_report.md", [&](std::ostream& report) {
            report.imbue(std::locale::classic());
            report << std::setprecision(std::numeric_limits<double>::max_digits10)
                   << "# Video ingestion report\n\n| Field | Value |\n| --- | --- |\n"
                   << "| completion_status | completed |\n"
                   << "| source_file | " << tableText(input.string()) << " |\n"
                   << "| backend | " << tableText(source.metadata().backendName) << " |\n"
                   << "| pixel_format | BGR8 |\n"
                   << "| decoded_frames | " << source.decodedFrameCount() << " |\n"
                   << "| frames_with_timestamps | " << framesWithTimestamps << " |\n"
                   << "| nominal_fps_hint | ";
            writeOptional(report, source.metadata().framesPerSecond);
            report << " |\n| reported_frame_count_hint | ";
            writeOptional(report, source.metadata().reportedFrameCount);
            report << " |\n| termination | decoder_stopped |\n\n"
                   << "Manifest: `frame_manifest.csv`. Blank timestamps mean unavailable metadata.\n\n"
                   << "Decoder stop does not certify clean EOF or file integrity. FPS and reported frame count "
                   << "are backend hints; decoded_frames counts returned images. Timestamps are best-effort "
                   << "backend positions, without FPS inference or certified presentation-time alignment.\n";
        });
        std::cout << "Decoded frames: " << source.decodedFrameCount()
                  << "\nTermination: decoder_stopped (not verified clean EOF)\n"
                  << "Artifacts: " << output.string() << '\n';
        return 0;
    }
}

int main(int argc, char** argv) {
    try { return runIngestion(argc, argv); }
    catch (const std::exception& error) {
        std::cerr << "Video ingestion failed: " << error.what() << '\n';
        return 1;
    }
}

#include "../perception_pipeline/text_directory_detection_source.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>

#include "test_support.hpp"

namespace fs = std::filesystem;

namespace {
    void writeText(const fs::path& path, const std::string& text) {
        std::ofstream output(path);
        output << text;
        output.close();
        require(!output.fail(), "Could not write fixture: " + path.string());
    }

    template <typename Function>
    void requireFailure(Function action, const std::string& diagnostic) {
        try {
            action();
        } catch (const std::runtime_error& error) {
            require(std::string(error.what()).find(diagnostic) != std::string::npos,
                    "Unexpected diagnostic: " + std::string(error.what()));
            return;
        }
        throw std::runtime_error("Expected input failure: " + diagnostic);
    }

    void requireFailedSource(DetectionSource& source) {
        try {
            source.next();
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("Failed source must require reconstruction, even if input is repaired");
    }

    void requireFrame(DetectionSource& source, int expected) {
        const auto frame = source.next();
        require(frame && frame->frameNumber == expected,
                "Expected frame " + std::to_string(expected) + " rather than EOF or another frame");
    }

    void testOrdering() {
        TemporaryDirectory temporary;
        // Deliberately reverse creation order and cross two filename-width boundaries.
        for (int frame = 100; frame >= 8; --frame) {
            writeText(temporary.path() / ("frame_" + std::to_string(frame) + ".txt"),
                      std::to_string(frame + 0.25) + " -2.5\n-3.75 1.5\n");
        }
        for (const auto& name : {"notes.txt", "frame_ignored.csv", "frame_999.TXT", "ground_truth_tracks.csv"}) {
            writeText(temporary.path() / name, "unrelated contents\n");
        }
        fs::create_directory(temporary.path() / "frame_bad.txt");
        TextDirectoryDetectionSource text(temporary.path().string());
        DetectionSource& source = text;
        for (int expected = 8; expected <= 100; ++expected) {
            const auto frame = source.next();
            require(frame.has_value() && frame->frameNumber == expected && frame->detections.size() == 2,
                    "Frames must be returned in numeric order with preserved detection count");
            requireNear(frame->detections[0].x, expected + 0.25, "First detection x");
            requireNear(frame->detections[0].y, -2.5, "First detection y");
            requireNear(frame->detections[1].x, -3.75, "Second detection x");
            requireNear(frame->detections[1].y, 1.5, "Second detection y");
        }
        require(!source.next(), "EOF must follow all numbered frames");
    }

    void testEmptyFrames() {
        TemporaryDirectory temporary;
        writeText(temporary.path() / "frame_00.txt", "");
        writeText(temporary.path() / "frame_01.txt", " \n\t\n");
        writeText(temporary.path() / "frame_02.txt", "\n1.25 -2.5\n\t\n");
        writeText(temporary.path() / "frame_03.txt", "");
        TextDirectoryDetectionSource source(temporary.path().string());
        for (int expected = 0; expected <= 3; ++expected) {
            const auto frame = source.next();
            require(frame.has_value() && frame->frameNumber == expected, "Empty frames must still advance time");
            require(frame->detections.size() == (expected == 2 ? 1u : 0u), "Whitespace must not become a detection");
        }
        require(!source.next(), "Trailing empty frame precedes EOF");
        writeText(temporary.path() / "frame_02.txt", "\t\n");
        TextDirectoryDetectionSource allEmpty(temporary.path().string());
        for (int expected = 0; expected <= 3; ++expected) {
            const auto frame = allEmpty.next();
            require(frame.has_value() && frame->frameNumber == expected && frame->detections.empty(),
                    "Completely empty sequence must emit every numbered frame");
        }
    }

    void testEof() {
        TemporaryDirectory temporary;
        const auto folder = temporary.path() / "frames";
        fs::create_directory(folder);
        const auto number = std::to_string(std::numeric_limits<int>::max());
        writeText(folder / ("frame_" + number + ".txt"), "1.25 -2.5\n");
        std::optional<DetectionFrame> retained;
        {
            TextDirectoryDetectionSource source(folder.string());
            retained = source.next();
            require(retained && retained->frameNumber == std::numeric_limits<int>::max(),
                    "Largest supported frame number is a valid first frame");
            fs::remove_all(folder);
            for (int attempt = 0; attempt < 3; ++attempt) {
                require(!source.next(), "EOF remains EOF without accessing the deleted directory");
            }
        }
        require(retained->detections.size() == 1, "Frame data must survive source destruction");
        requireNear(retained->detections[0].x, 1.25, "Owned detection after source destruction");
    }

    void testInvalidFilenames() {
        TemporaryDirectory temporary;
        writeText(temporary.path() / "frame_0.txt", "0 0\n");
        for (const auto& name : {"frame_-1.txt", "frame_+1.txt", "frame_.txt", "frame_one.txt", "frame_1_extra.txt"}) {
            const auto path = temporary.path() / name;
            writeText(path, "");
            requireFailure([&] { TextDirectoryDetectionSource source(temporary.path().string()); },
                           "Invalid frame filename: " + std::string(name));
            fs::remove(path);
        }
        for (const auto& number : {std::to_string(static_cast<long long>(std::numeric_limits<int>::max()) + 1),
                                   std::string(100, '9')}) {
            const auto name = "frame_" + number + ".txt";
            const auto path = temporary.path() / name;
            writeText(path, "");
            requireFailure([&] { TextDirectoryDetectionSource source(temporary.path().string()); },
                           "Frame number is too large: " + name);
            fs::remove(path);
        }
    }

    void testMissingFrames() {
        TemporaryDirectory temporary;
        const auto first = temporary.path() / "frame_1.txt";
        const auto last = temporary.path() / "frame_3.txt";
        writeText(first, "malformed contents are read only after filename validation\n");
        writeText(last, "");
        requireFailure([&] { TextDirectoryDetectionSource source(temporary.path().string()); },
                       "Duplicate or missing numbered frame");
        fs::remove(last);
        const auto duplicate = temporary.path() / "frame_01.txt";
        writeText(duplicate, "");
        requireFailure([&] { TextDirectoryDetectionSource source(temporary.path().string()); },
                       "Duplicate or missing numbered frame");
        fs::remove(duplicate);
        writeText(first, "");
        writeText(temporary.path() / "frame_02.txt", "");
        TextDirectoryDetectionSource source(temporary.path().string());
        requireFrame(source, 1);
        requireFrame(source, 2);
    }

    void testMalformedContents() {
        TemporaryDirectory temporary;
        const auto bad = temporary.path() / "frame_1.txt";
        writeText(temporary.path() / "frame_0.txt", "0 0\n");
        writeText(temporary.path() / "frame_2.txt", "2 2\n");
        for (const auto& invalid : {"1\n", "1 2 3\n", "nan 0\n", "0 nan\n", "inf 0\n", "0 -inf\n",
                                    "1e309 0\n", "0 1e309\n", "abc 2\n", "1 2x\n", "1,2\n"}) {
            writeText(bad, std::string("1 1\n") + invalid);
            TextDirectoryDetectionSource source(temporary.path().string());
            requireFrame(source, 0);
            requireFailure([&] { source.next(); }, "frame_1.txt:2");
            writeText(bad, "1 1\n");
            requireFailedSource(source);
            TextDirectoryDetectionSource repaired(temporary.path().string());
            requireFrame(repaired, 0);
            requireFrame(repaired, 1);
            requireFrame(repaired, 2);
            require(!repaired.next(), "Reconstructed source must finish after repaired sequence");
        }
    }

    void testDirectoryErrors() {
        TemporaryDirectory temporary;
        requireFailure([&] { TextDirectoryDetectionSource source((temporary.path() / "missing").string()); },
                       "Frames folder not found");
        const auto file = temporary.path() / "ordinary.txt";
        writeText(file, "0 0\n");
        requireFailure([&] { TextDirectoryDetectionSource source(file.string()); }, "Frames folder not found");
        const auto empty = temporary.path() / "empty";
        fs::create_directory(empty);
        requireFailure([&] { TextDirectoryDetectionSource source(empty.string()); }, "No frame files found");
        writeText(empty / "notes.txt", "unrelated\n");
        fs::create_directory(empty / "frame_0.txt");
        requireFailure([&] { TextDirectoryDetectionSource source(empty.string()); }, "No frame files found");
    }

    void testReadFailure() {
        TemporaryDirectory temporary;
        writeText(temporary.path() / "frame_0.txt", "0 0\n");
        const auto removed = temporary.path() / "frame_1.txt";
        writeText(removed, "1 1\n");
        TextDirectoryDetectionSource source(temporary.path().string());
        requireFrame(source, 0);
        fs::remove(removed); // Portable unreadable-input case, including privileged users.
        requireFailure([&] { source.next(); }, "Could not open frame file:");
        writeText(removed, "1 1\n");
        requireFailedSource(source);
    }

    void testPathStability() {
        TemporaryDirectory temporary;
        const auto folder = temporary.path() / "frames";
        fs::create_directory(folder);
        writeText(folder / "frame_7.txt", "1.25 -2.5\n");
        TextDirectoryDetectionSource source(fs::relative(folder).string());
        writeText(folder / "frame_8.txt", "3 4\n"); // Snapshot must not expand after construction.
        struct RestoreDirectory {
            fs::path original = fs::current_path();
            ~RestoreDirectory() {
                std::error_code error;
                fs::current_path(original, error);
            }
        } restore;
        fs::current_path(temporary.path());
        const auto frame = source.next();
        require(frame && frame->frameNumber == 7 && frame->detections.size() == 1,
                "Changing working directory must not redirect an existing source");
        requireNear(frame->detections[0].x, 1.25, "Resolved source path");
        require(!source.next(), "Newly added frame must not extend the discovered sequence");
    }
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "Expected one text-directory source case name");
        const std::string name = argv[1];
        if (name == "ordering") testOrdering();
        else if (name == "empty_frames") testEmptyFrames();
        else if (name == "eof") testEof();
        else if (name == "invalid_filenames") testInvalidFilenames();
        else if (name == "missing_frames") testMissingFrames();
        else if (name == "malformed_contents") testMalformedContents();
        else if (name == "directory_errors") testDirectoryErrors();
        else if (name == "read_failure") testReadFailure();
        else if (name == "path_stability") testPathStability();
        else throw std::runtime_error("Unknown text-directory source case: " + name);
        std::cout << "PASSED: " << name << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}

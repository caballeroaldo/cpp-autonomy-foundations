#include "opencv_video_source.hpp"
#include "video_timestamp.hpp"
#include "test_support.hpp"

#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>

#include <opencv2/core.hpp>

static_assert(!std::is_copy_constructible_v<OpenCvVideoSource>);
static_assert(!std::is_move_constructible_v<OpenCvVideoSource>);
static_assert(!std::is_constructible_v<OpenCvVideoSource, int>);

namespace {
    const std::vector<cv::Scalar> colors{{0, 0, 0}, {10, 70, 210}, {200, 30, 60},
                                         {40, 180, 90}, {80, 100, 200}};

    template<class Error, class Action>
    void requireThrows(Action action, const std::string& message) {
        bool caught = false;
        try { action(); } catch (const Error&) { caught = true; }
        require(caught, message);
    }

    std::filesystem::path makeClip(const TemporaryDirectory& directory, int count = 5) {
        const auto path = directory.path() / "camera's frames.avi";
        cv::VideoWriter writer(path.string(), cv::CAP_OPENCV_MJPEG,
                               cv::VideoWriter::fourcc('M', 'J', 'P', 'G'), 25.0, {64, 48}, true);
        require(writer.isOpened(), "Fixture requires OpenCV's built-in MJPEG writer");
        for (int i = 0; i < count; ++i) writer.write(cv::Mat(48, 64, CV_8UC3, colors.at(i)));
        writer.release();
        require(std::filesystem::file_size(path) > 0, "Fixture writer produced no bytes");
        return path;
    }

    void requireImage(const cv::Mat& image, const cv::Scalar& expected) {
        require(image.rows == 48 && image.cols == 64 && image.type() == CV_8UC3,
                "Decoded image must preserve resolution and BGR8 format");
        const auto actual = cv::mean(image);
        for (int channel = 0; channel < 3; ++channel)
            require(std::abs(actual[channel] - expected[channel]) < 8.0,
                    "Decoded color/order differs beyond JPEG tolerance");
    }

    void testOrder() {
        TemporaryDirectory directory;
        const auto path = makeClip(directory);
        std::vector<cv::Mat> expectedFrames;
        {
            // MJPEG is lossy. The adapter must preserve the decoder's pixels;
            // comparing to uncompressed colors also tests the codec's color error.
            cv::VideoCapture reference(path.string(), cv::CAP_OPENCV_MJPEG);
            require(reference.isOpened(), "Reference decoder must open");
            cv::Mat decoded;
            while (reference.read(decoded)) expectedFrames.push_back(decoded.clone());
        }
        require(expectedFrames.size() == colors.size(), "Reference must decode every fixture frame");
        for (std::size_t i = 0; i < expectedFrames.size(); ++i) {
            require(expectedFrames[i].rows == 48 && expectedFrames[i].cols == 64 &&
                    expectedFrames[i].type() == CV_8UC3, "Reference fixture must be 64x48 BGR8");
            for (std::size_t j = 0; j < i; ++j) {
                require(cv::norm(expectedFrames[i], expectedFrames[j], cv::NORM_INF) > 0.0,
                        "Decoded fixture frames must be distinct to verify ordering");
            }
        }
        OpenCvVideoSource reader(path.string(), cv::CAP_OPENCV_MJPEG);
        VideoFrameSource& source = reader;
        for (int i = 0; i < 5; ++i) {
            const auto frame = source.next();
            require(frame && frame->frameNumber == i, "Frame indices must follow file order from zero");
            require(frame->image.rows == 48 && frame->image.cols == 64 && frame->image.type() == CV_8UC3,
                    "Decoded image must preserve resolution and BGR8 format");
            const double maximumDifference = cv::norm(frame->image, expectedFrames[i], cv::NORM_INF);
            require(maximumDifference == 0.0,
                    "Frame " + std::to_string(i) + " differs from reference decode; max channel difference: " +
                    std::to_string(maximumDifference));
            require(reader.decodedFrameCount() == static_cast<unsigned>(i + 1), "Successful-read count");
        }
        require(!source.next(), "No extra frames may be fabricated");
    }

    void testOwnership() {
        TemporaryDirectory directory;
        std::optional<VideoFrame> retained;
        {
            OpenCvVideoSource source(makeClip(directory).string(), cv::CAP_OPENCV_MJPEG);
            retained = source.next();
            require(retained.has_value(), "Retained frame exists");
            for (int i = 1; i < 5; ++i) {
                auto frame = source.next();
                require(frame.has_value(), "Later frame exists");
                require(frame->image.data != retained->image.data, "Returned frames must own detached pixels");
                frame->image.setTo(cv::Scalar(255, 255, 255));
                requireImage(retained->image, colors[0]);
            }
        }
        requireImage(retained->image, colors[0]);
    }

    void testTimestamps() {
        TemporaryDirectory directory;
        const auto path = makeClip(directory);
        OpenCvVideoSource source(path.string(), cv::CAP_OPENCV_MJPEG);
        cv::VideoCapture reference(path.string(), cv::CAP_OPENCV_MJPEG);
        require(reference.isOpened(), "Reference decoder must open");
        std::optional<double> previous;
        for (int i = 0; i < 5; ++i) {
            cv::Mat image;
            require(reference.read(image), "Reference frame exists");
            const double milliseconds = reference.get(cv::CAP_PROP_POS_MSEC);
            const double seconds = milliseconds / 1000.0;
            const bool accepted = std::isfinite(milliseconds) && milliseconds >= 0.0 &&
                                  (!previous || seconds > *previous);
            const auto frame = source.next();
            require(frame.has_value(), "Timestamp frame exists");
            require(frame->timestampSeconds.has_value() == accepted, "Use actual backend time availability");
            if (accepted) {
                requireNear(*frame->timestampSeconds, seconds, "Convert backend milliseconds to seconds");
                previous = seconds;
            }
        }
    }

    void testTimestampPolicy() {
        std::optional<double> last;
        const auto accept = [&](double value) { return video_input_detail::acceptVideoTimestamp(value, last); };
        require(!accept(-1) && !accept(std::numeric_limits<double>::quiet_NaN()) &&
                !accept(std::numeric_limits<double>::infinity()) &&
                !accept(-std::numeric_limits<double>::infinity()), "Invalid times stay unavailable");
        require(!last, "Invalid metadata must not create a time");
        require(accept(0) == std::optional<double>{0}, "First zero time is valid");
        require(!accept(0), "Repeated time is unavailable");
        require(accept(100) == std::optional<double>{0.1}, "Milliseconds converted to seconds");
        require(!accept(50) && !accept(100) && !accept(-1), "Non-progressing time must not reset history");
        require(accept(200) == std::optional<double>{0.2}, "Later valid time recovers");
    }

    void testTermination() {
        TemporaryDirectory directory;
        const auto path = makeClip(directory, 1);
        OpenCvVideoSource source(path.string(), cv::CAP_OPENCV_MJPEG);
        const auto black = source.next();
        require(black.has_value(), "Black image is a valid frame");
        requireImage(black->image, colors[0]);
        require(!source.next(), "Read stop returns nullopt");
        require(source.state() == VideoSourceState::DecoderStopped, "Stop is explicit, not certified clean EOF");
        std::filesystem::remove(path);
        for (int i = 0; i < 3; ++i) require(!source.next(), "Termination remains persistent");
        require(source.decodedFrameCount() == 1, "Termination does not increment count");
        require(!source.metadata().backendName.empty(), "Metadata survives capture release");
    }

    void testInvalidInputs() {
        TemporaryDirectory directory;
        requireThrows<std::invalid_argument>([] { OpenCvVideoSource source(""); }, "Reject empty filename");
        for (const auto& path : {directory.path(), directory.path() / "missing.avi",
                                 std::filesystem::path("https://example.invalid/video.avi")}) {
            requireThrows<std::runtime_error>([&] { OpenCvVideoSource source(path.string()); },
                                               "Reject directory, missing file, or URL");
        }
        const auto empty = directory.path() / "empty.avi";
        std::ofstream(empty).close();
        requireThrows<std::runtime_error>([&] { OpenCvVideoSource source(empty.string()); }, "Reject zero-byte file");
        const auto junk = directory.path() / "junk.avi";
        std::ofstream(junk) << "not a video";
        requireThrows<std::runtime_error>([&] { OpenCvVideoSource source(junk.string(), cv::CAP_OPENCV_MJPEG); },
                                           "Reject unsupported contents");
        const auto valid = makeClip(directory);
        requireThrows<std::invalid_argument>([&] { OpenCvVideoSource source(valid.string(), cv::CAP_IMAGES); },
                                            "Reject image-sequence backend");
    }

    // Preserve the AVI container/index and damage only a selected JPEG payload.
    void corruptFrame(const std::filesystem::path& path, int index) {
        std::ifstream input(path, std::ios::binary);
        std::string bytes{std::istreambuf_iterator<char>(input), {}};
        input.close();
        std::size_t offset = 0;
        for (int i = 0; i <= index; ++i) {
            offset = bytes.find("00dc", offset);
            require(offset != std::string::npos && offset + 8 <= bytes.size(), "Find AVI data chunk");
            std::size_t size = 0;
            for (int byte = 0; byte < 4; ++byte)
                size |= static_cast<std::size_t>(static_cast<unsigned char>(bytes[offset + 4 + byte])) << (8 * byte);
            require(size > 0 && size <= bytes.size() - offset - 8, "Valid AVI chunk bounds");
            if (i == index) bytes.replace(offset + 8, size, size, '\0');
            offset += 8 + size + (size % 2);
        }
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        require(output.good(), "Write corrupted AVI fixture");
    }

    void testNoDecodableFrames() {
        TemporaryDirectory directory;
        const auto path = makeClip(directory, 1);
        corruptFrame(path, 0);
        OpenCvVideoSource source(path.string(), cv::CAP_OPENCV_MJPEG);
        requireThrows<std::runtime_error>([&] { source.next(); }, "Zero decoded frames must fail");
        require(source.state() == VideoSourceState::Failed && source.decodedFrameCount() == 0, "Failed initial decode");
        requireThrows<std::logic_error>([&] { source.next(); }, "Failed source requires reconstruction");
        makeClip(directory, 1);
        requireThrows<std::logic_error>([&] { source.next(); }, "Repair must not revive failed source");
        OpenCvVideoSource repaired(path.string(), cv::CAP_OPENCV_MJPEG);
        const auto restarted = repaired.next();
        require(restarted && restarted->frameNumber == 0, "Reconstructed reader starts at zero");
    }

    void testPartialTermination() {
        TemporaryDirectory directory;
        const auto path = makeClip(directory, 3);
        corruptFrame(path, 1);
        OpenCvVideoSource source(path.string(), cv::CAP_OPENCV_MJPEG);
        require(source.next().has_value(), "Valid prefix is readable");
        try { require(!source.next(), "Damaged payload must not yield an image"); }
        catch (const std::runtime_error&) {
            require(source.state() == VideoSourceState::Failed, "Explicit decoder error must poison source");
        }
        require(source.decodedFrameCount() == 1, "Reported frame count must not substitute for decoded count");
        if (source.state() == VideoSourceState::Failed)
            requireThrows<std::logic_error>([&] { source.next(); }, "Explicit failure stays failed");
        else {
            require(source.state() == VideoSourceState::DecoderStopped, "Ambiguous false read is decoder_stopped");
            require(!source.next(), "Ambiguous stop remains terminated");
        }
    }

    void testPathsMetadata() {
        TemporaryDirectory directory;
        const auto path = makeClip(directory);
        // Opening a relative path must not make later reads depend on cwd.
        struct RestoreDirectory {
            std::filesystem::path saved = std::filesystem::current_path();
            ~RestoreDirectory() { std::error_code error; std::filesystem::current_path(saved, error); }
        } restore;
        std::filesystem::current_path(directory.path());
        OpenCvVideoSource source(path.filename().string(), cv::CAP_OPENCV_MJPEG);
        std::filesystem::current_path(restore.saved);
        require(source.state() == VideoSourceState::Reading && source.decodedFrameCount() == 0, "Initial reader state");
        require(!source.metadata().backendName.empty(), "Backend name available");
        require(source.metadata().framesPerSecond && source.metadata().reportedFrameCount, "MJPEG fixture hints available");
        requireNear(*source.metadata().framesPerSecond, 25.0, "Nominal FPS hint");
        requireNear(*source.metadata().reportedFrameCount, 5.0, "Container frame count hint");
        require(source.next().has_value(), "Relative path survives cwd change");
        OpenCvVideoSource automatic(path.string());
        const auto first = automatic.next();
        require(first && first->frameNumber == 0, "Default backend opens local file with spaces/apostrophe");
    }
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "Expected decoder case name");
        const std::string name = argv[1];
        if (name == "order") testOrder();
        else if (name == "ownership") testOwnership();
        else if (name == "timestamps") testTimestamps();
        else if (name == "timestamp_policy") testTimestampPolicy();
        else if (name == "termination") testTermination();
        else if (name == "invalid_inputs") testInvalidInputs();
        else if (name == "no_decodable_frames") testNoDecodableFrames();
        else if (name == "partial_termination") testPartialTermination();
        else if (name == "paths_metadata") testPathsMetadata();
        else throw std::runtime_error("Unknown decoder case: " + name);
        std::cout << "PASSED: " << name << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>

#include <opencv2/core.hpp>

#include "opencv_video_source.hpp"
#include "test_support.hpp"

int main(int argc, char** argv) {
    try {
        require(argc == 3, "Expected fixture path and mode");
        const std::filesystem::path path = argv[1];
        const std::string mode = argv[2];
        require(mode == "clean" || mode == "zero_frames" || mode == "partial_stop", "Unknown fixture mode");
        const int count = mode == "zero_frames" ? 1 : 5;
        cv::VideoWriter writer(path.string(), cv::CAP_OPENCV_MJPEG,
                               cv::VideoWriter::fourcc('M', 'J', 'P', 'G'), 25.0, {64, 48}, true);
        require(writer.isOpened(), "Fixture requires built-in OpenCV MJPEG writer");
        for (int i = 0; i < count; ++i) writer.write(cv::Mat(48, 64, CV_8UC3, cv::Scalar(i * 30, i * 20, i * 40)));
        writer.release();
        if (mode != "clean") {
            std::ifstream input(path, std::ios::binary);
            std::string bytes{std::istreambuf_iterator<char>(input), {}};
            input.close();
            // Leave a valid container/index. Damage all JPEG payloads after the
            // first frame (or all payloads for the no-decodable-frame fixture).
            std::size_t offset = 0;
            for (int i = 0; i < count; ++i) {
                offset = bytes.find("00dc", offset);
                require(offset != std::string::npos && offset + 8 <= bytes.size(), "Find AVI data chunk");
                std::size_t size = 0;
                for (int byte = 0; byte < 4; ++byte)
                    size |= static_cast<std::size_t>(static_cast<unsigned char>(bytes[offset + 4 + byte])) << (8 * byte);
                require(size > 0 && size <= bytes.size() - offset - 8, "Validate AVI chunk bounds");
                if (mode == "zero_frames" || i > 0) bytes.replace(offset + 8, size, size, '\0');
                offset += 8 + size + (size % 2);
            }
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            require(output.good(), "Write damaged fixture");
            return 0;
        }
        // Reference the same default backend in a separate process. Timestamp
        // expectations must not assume a backend-specific FPS/PTS relationship.
        OpenCvVideoSource source(path.string());
        std::cout << std::setprecision(std::numeric_limits<double>::max_digits10)
                  << "frame_number,width,height,timestamp_seconds\n";
        while (const auto frame = source.next()) {
            std::cout << frame->frameNumber << ',' << frame->image.cols << ',' << frame->image.rows << ',';
            if (frame->timestampSeconds) std::cout << *frame->timestampSeconds;
            std::cout << '\n';
        }
        require(source.decodedFrameCount() == 5, "Reference must decode all fixture frames");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}

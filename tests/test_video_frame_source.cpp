#include "video_frame_source.hpp"

#include <cstddef>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <opencv2/core.hpp>

#include "test_support.hpp"

static_assert(std::is_abstract_v<VideoFrameSource>, "VideoFrameSource must require an implementation");
static_assert(std::has_virtual_destructor_v<VideoFrameSource>, "Video sources must support polymorphic destruction");

namespace {
    // Test-only source using valid prepared frames. Reuses a buffer deliberately
    // so ownership checks model a decoder; no video files or codecs are involved.
    class InMemoryVideoFrameSource : public VideoFrameSource {
    public:
        explicit InMemoryVideoFrameSource(std::vector<VideoFrame> frames,
                                          std::optional<std::size_t> failureIndex = std::nullopt,
                                          bool* destroyed = nullptr)
            : frames_(std::move(frames)), failureIndex_(failureIndex), destroyed_(destroyed) {}

        ~InMemoryVideoFrameSource() override {
            if (destroyed_) *destroyed_ = true;
        }

        std::optional<VideoFrame> next() override {
            if (failed_) throw std::logic_error("Video source failed; reconstruct before reuse");
            try {
                if (failureIndex_ && nextIndex_ == *failureIndex_) {
                    throw std::runtime_error("Injected video read failure");
                }
                if (nextIndex_ == frames_.size()) return std::nullopt;
                const auto& frame = frames_[nextIndex_];
                frame.image.copyTo(buffer_);
                VideoFrame result{frame.frameNumber, buffer_.clone(), frame.timestampSeconds};
                ++nextIndex_;
                return result;
            } catch (...) {
                failed_ = true;
                throw;
            }
        }

    private:
        std::vector<VideoFrame> frames_;
        std::optional<std::size_t> failureIndex_;
        bool* destroyed_;
        cv::Mat buffer_;
        std::size_t nextIndex_ = 0;
        bool failed_ = false;
    };

    VideoFrame makeFrame(int number, const cv::Scalar& bgr, int rows = 2, int columns = 3,
                         std::optional<double> time = std::nullopt) {
        return {number, cv::Mat(rows, columns, CV_8UC3, bgr), time};
    }

    void requirePixel(const cv::Mat& image, const cv::Vec3b& expected, const std::string& message) {
        require(!image.empty() && image.type() == CV_8UC3, message + ": expected BGR8 image");
        for (int row = 0; row < image.rows; ++row) {
            for (int column = 0; column < image.cols; ++column) {
                const auto pixel = image.at<cv::Vec3b>(row, column);
                require(pixel == expected, message + ": incorrect BGR pixel/order");
            }
        }
    }

    void testSequence() {
        InMemoryVideoFrameSource memory({makeFrame(0, {10, 20, 30}),
                                        makeFrame(1, {40, 50, 60}, 3, 2), makeFrame(2, {70, 80, 90}, 1, 4)});
        VideoFrameSource& source = memory;
        const std::vector<cv::Vec3b> colors{{10, 20, 30}, {40, 50, 60}, {70, 80, 90}};
        const std::vector<std::pair<int, int>> sizes{{2, 3}, {3, 2}, {1, 4}};
        for (int number = 0; number < 3; ++number) {
            const auto frame = source.next();
            require(frame && frame->frameNumber == number, "Consecutive frame indices must start at zero");
            require(frame->image.rows == sizes[number].first && frame->image.cols == sizes[number].second,
                    "Source must preserve prepared image dimensions without resizing");
            requirePixel(frame->image, colors[number], "Frame pixels");
        }
        require(!source.next(), "Termination must follow final frame");
    }

    void testOwnership() {
        std::optional<VideoFrame> retained;
        {
            InMemoryVideoFrameSource memory({makeFrame(0, {10, 20, 30}), makeFrame(1, {40, 50, 60})});
            VideoFrameSource& source = memory;
            retained = source.next();
            require(retained.has_value(), "First frame exists");
            const auto second = source.next();
            require(second.has_value(), "Second frame exists");
            requirePixel(second->image, {40, 50, 60}, "Reusable buffer contents advanced");
            requirePixel(retained->image, {10, 20, 30}, "Retained pixels after buffer reuse");
            require(retained->image.data != second->image.data, "Different source results must not alias the decode buffer");
        }
        require(retained->frameNumber == 0, "Retained frame outlives source");
        requirePixel(retained->image, {10, 20, 30}, "Pixels after source destruction");
    }

    void testCopySemantics() {
        InMemoryVideoFrameSource memory({makeFrame(0, {10, 20, 30})});
        auto original = memory.next();
        require(original.has_value(), "Copy fixture frame");
        auto shared = *original;
        require(shared.image.data == original->image.data, "Mat copies share pixel storage");
        shared.image.setTo(cv::Scalar(40, 50, 60));
        requirePixel(original->image, {40, 50, 60}, "Documented shallow-copy behavior");
        auto independent = *original;
        independent.image = original->image.clone();
        independent.image.setTo(cv::Scalar(70, 80, 90));
        requirePixel(original->image, {40, 50, 60}, "clone preserves independent mutable copy");
        requirePixel(independent.image, {70, 80, 90}, "Cloned mutation");
    }

    void testMetadata() {
        InMemoryVideoFrameSource memory({makeFrame(0, {0, 0, 0}, 2, 3, 0.0),
                                        makeFrame(1, {0, 0, 0}), makeFrame(2, {0, 0, 0}, 2, 3, 0.125)});
        const auto first = memory.next();
        const auto missing = memory.next();
        const auto last = memory.next();
        require(first && first->timestampSeconds && *first->timestampSeconds == 0.0,
                "Zero source timestamp is distinct from unavailable metadata");
        require(missing && !missing->timestampSeconds, "Missing time stays unavailable, without FPS inference");
        require(last && last->timestampSeconds && last->frameNumber == 2, "Frame index and timestamp are separate metadata");
        requireNear(*last->timestampSeconds, 0.125, "Source timestamp remains in seconds");
    }

    void testTermination() {
        InMemoryVideoFrameSource empty({});
        VideoFrameSource& emptySource = empty;
        for (int attempt = 0; attempt < 3; ++attempt) require(!emptySource.next(), "Empty test source remains terminated");
        InMemoryVideoFrameSource single({makeFrame(0, {0, 0, 0})});
        VideoFrameSource& source = single;
        const auto black = source.next();
        require(black.has_value(), "A black image is a frame, not termination");
        requirePixel(black->image, {0, 0, 0}, "Valid black frame");
        for (int attempt = 0; attempt < 3; ++attempt) require(!source.next(), "Exhausted source remains terminated");
    }

    void testError() {
        InMemoryVideoFrameSource memory({makeFrame(0, {0, 0, 0})}, 1);
        VideoFrameSource& source = memory;
        require(source.next().has_value(), "Valid prefix precedes injected failure");
        bool failed = false;
        try { source.next(); }
        catch (const std::runtime_error& error) {
            failed = true;
            require(std::string(error.what()) == "Injected video read failure", "Preserve read diagnostic");
        }
        require(failed, "Read failure must propagate rather than return an empty frame or termination");
        failed = false;
        try { source.next(); }
        catch (const std::logic_error&) { failed = true; }
        require(failed, "Read failure requires reconstruction");
    }

    void testPolymorphism() {
        bool destroyed = false;
        {
            std::unique_ptr<VideoFrameSource> source = std::make_unique<InMemoryVideoFrameSource>(
                std::vector<VideoFrame>{makeFrame(0, {10, 20, 30})}, std::nullopt, &destroyed);
            const auto frame = source->next();
            require(frame && frame->frameNumber == 0, "Base-pointer calls reach concrete source");
            require(!destroyed, "Source remains alive during use");
        }
        require(destroyed, "Base-pointer destruction destroys concrete source");
    }
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "Expected video source case name");
        const std::string name = argv[1];
        if (name == "sequence") testSequence();
        else if (name == "ownership") testOwnership();
        else if (name == "copy_semantics") testCopySemantics();
        else if (name == "metadata") testMetadata();
        else if (name == "termination") testTermination();
        else if (name == "error") testError();
        else if (name == "polymorphism") testPolymorphism();
        else throw std::runtime_error("Unknown video source case: " + name);
        std::cout << "PASSED: " << name << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}

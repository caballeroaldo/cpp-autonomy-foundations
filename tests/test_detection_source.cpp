#include "../perception_pipeline/detection_source.hpp"

#include <cstddef>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "test_support.hpp"

static_assert(std::is_abstract_v<DetectionSource>, "DetectionSource must require an implementation");
static_assert(std::has_virtual_destructor_v<DetectionSource>, "Sources must support polymorphic destruction");

namespace {
    // Test-only source with valid prepared frames and an optional injected read
    // failure. Filesystem parsing and input validation belong to concrete adapters.
    class InMemoryDetectionSource : public DetectionSource {
    public:
        explicit InMemoryDetectionSource(std::vector<DetectionFrame> frames,
                                         std::optional<std::size_t> failureIndex = std::nullopt,
                                         bool* destroyed = nullptr)
            : frames_(std::move(frames)), failureIndex_(failureIndex), destroyed_(destroyed) {}

        ~InMemoryDetectionSource() override {
            if (destroyed_) *destroyed_ = true;
        }

        std::optional<DetectionFrame> next() override {
            if (failureIndex_ && nextIndex_ == *failureIndex_) {
                throw std::runtime_error("Injected detection read failure");
            }
            if (nextIndex_ == frames_.size()) return std::nullopt;
            return frames_[nextIndex_++];
        }

    private:
        std::vector<DetectionFrame> frames_;
        std::optional<std::size_t> failureIndex_;
        bool* destroyed_;
        std::size_t nextIndex_ = 0;
    };

    void testSequence() {
        InMemoryDetectionSource memory({{7, {}}, {8, {{9.5, -2.0}, {-4.0, 3.25}}}, {9, {}}});
        DetectionSource& source = memory;
        const auto leading = source.next();
        require(leading.has_value() && leading->frameNumber == 7 && leading->detections.empty(),
                "Leading empty frame must be a frame, not EOF");
        const auto populated = source.next();
        require(populated.has_value() && populated->frameNumber == 8 && populated->detections.size() == 2,
                "Source must preserve frame number and detection count");
        requireNear(populated->detections[0].x, 9.5, "First detection x");
        requireNear(populated->detections[0].y, -2.0, "First detection y");
        requireNear(populated->detections[1].x, -4.0, "Second detection x");
        requireNear(populated->detections[1].y, 3.25, "Second detection y");
        const auto trailing = source.next();
        require(trailing.has_value() && trailing->frameNumber == 9 && trailing->detections.empty(),
                "Trailing empty frame must not terminate the sequence early");
        require(!source.next().has_value(), "EOF must follow the last frame");
    }

    void testOwnership() {
        std::optional<DetectionFrame> retained;
        {
            InMemoryDetectionSource memory({{0, {{1.25, -2.5}}}, {1, {{3, 4}}}});
            DetectionSource& source = memory;
            retained = source.next();
            require(retained.has_value(), "First frame must exist");
            auto independent = *retained;
            independent.frameNumber = 99;
            independent.detections[0].x = 99.0;
            independent.detections.push_back({99, 99});
            const auto next = source.next();
            require(next.has_value() && next->frameNumber == 1, "Reading next frame must work with retained data");
            require(retained->frameNumber == 0 && retained->detections.size() == 1,
                    "Copied frames and later reads must not alter retained frame");
            requireNear(retained->detections[0].x, 1.25, "Retained x after copy mutation and next read");
        }
        require(retained->frameNumber == 0 && retained->detections.size() == 1,
                "Returned frame must outlive the source");
        requireNear(retained->detections[0].x, 1.25, "Owned x after source destruction");
        requireNear(retained->detections[0].y, -2.5, "Owned y after source destruction");
    }

    void testEof() {
        InMemoryDetectionSource empty({});
        DetectionSource& emptySource = empty;
        for (int attempt = 0; attempt < 3; ++attempt) {
            require(!emptySource.next().has_value(), "Empty source must remain at EOF");
        }
        InMemoryDetectionSource allEmpty({{0, {}}, {1, {}}});
        DetectionSource& source = allEmpty;
        for (int frame = 0; frame < 2; ++frame) {
            const auto result = source.next();
            require(result.has_value() && result->frameNumber == frame && result->detections.empty(),
                    "Completely empty sequence must still emit every frame");
        }
        for (int attempt = 0; attempt < 3; ++attempt) {
            require(!source.next().has_value(), "Exhausted source must remain at EOF");
        }
    }

    void testError() {
        InMemoryDetectionSource memory({{0, {{1, 2}}}}, 1);
        DetectionSource& source = memory;
        require(source.next().has_value(), "Valid prefix must be available before injected error");
        bool failed = false;
        try {
            source.next();
        } catch (const std::runtime_error& error) {
            failed = true;
            require(std::string(error.what()) == "Injected detection read failure", "Preserve error diagnostic");
        }
        require(failed, "Read error must propagate, not appear as EOF or an empty frame");
    }

    void testPolymorphism() {
        bool destroyed = false;
        {
            std::unique_ptr<DetectionSource> source = std::make_unique<InMemoryDetectionSource>(
                std::vector<DetectionFrame>{{0, {{5, 6}}}}, std::nullopt, &destroyed);
            const auto frame = source->next();
            require(frame.has_value() && frame->frameNumber == 0 && frame->detections.size() == 1,
                    "Calls through owning base pointer must reach implementation");
            require(!destroyed, "Source must remain alive during use");
        }
        require(destroyed, "Destroying base pointer must destroy concrete source");
    }
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "Expected one detection source case name");
        const std::string name = argv[1];
        if (name == "sequence") testSequence();
        else if (name == "ownership") testOwnership();
        else if (name == "eof") testEof();
        else if (name == "error") testError();
        else if (name == "polymorphism") testPolymorphism();
        else throw std::runtime_error("Unknown detection source case: " + name);
        std::cout << "PASSED: " << name << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}

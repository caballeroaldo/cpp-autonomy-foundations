#include <fstream>
#include <iostream>
#include <iterator>

#include "../perception_pipeline/frame_loader.hpp"
#include "../tracking/artifact_io.hpp"
#include "test_support.hpp"

std::string readText(const std::filesystem::path& path) {
    std::ifstream input(path);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

int main() {
    try {
        TemporaryDirectory temporary;
        const auto destination = temporary.path() / "artifact.csv";
        artifact_io::writeFile(destination, [](std::ostream& output) { output << "first complete result\n"; });
        bool failed = false;
        try {
            artifact_io::writeFile(destination, [](std::ostream& output) {
                output << "incomplete replacement";
                throw std::runtime_error("Injected writer failure");
            });
        } catch (const std::runtime_error&) { failed = true; }
        require(failed && readText(destination) == "first complete result\n",
                "An interrupted writer must preserve the previous complete artifact");
        artifact_io::writeFile(destination, [](std::ostream& output) { output << "second complete result\n"; });
        require(readText(destination) == "second complete result\n", "Successful replacement must publish new content");

        failed = false;
        try {
            artifact_io::writeFile(destination, [](std::ostream& output) {
                output.setstate(std::ios::badbit);
            });
        } catch (const std::runtime_error&) { failed = true; }
        require(failed && readText(destination) == "second complete result\n",
                "Stream failures must propagate without replacing the complete artifact");

        const auto blocker = temporary.path() / "directory.csv";
        std::filesystem::create_directory(blocker);
        std::ofstream(blocker / "keep.txt") << "keep directory contents";
        failed = false;
        try {
            artifact_io::writeFile(blocker, [](std::ostream& output) { output << "cannot replace directory"; });
        } catch (const std::runtime_error&) { failed = true; }
        require(failed && readText(blocker / "keep.txt") == "keep directory contents",
                "Publication failure must preserve unrelated directory contents");
        for (const auto& entry : std::filesystem::directory_iterator(temporary.path())) {
            require(entry.path().filename().string().rfind(".artifact-", 0) != 0,
                    "Writers must clean staging directories on success and failure");
        }
        failed = false;
        try { loadFrame((temporary.path() / "missing.txt").string()); }
        catch (const std::runtime_error&) { failed = true; }
        require(failed, "Unreadable frame must throw rather than look empty");
        const auto frame = temporary.path() / "frame.txt";
        std::ofstream(frame) << " \n\t\n";
        require(loadFrame(frame.string()).empty(), "Whitespace-only frame must be a valid empty observation");
        std::ofstream(frame) << "1.25 -2.5\n";
        const auto points = loadFrame(frame.string());
        require(points.size() == 1 && points[0].x == 1.25 && points[0].y == -2.5,
                "Frame loader must preserve fractional coordinates");
        for (const auto& text : {"1\n", "1 2 3\n", "nan 0\n", "1 inf\n", "1e309 0\n", "0 0\ninvalid\n"}) {
            std::ofstream(frame) << text;
            failed = false;
            try { loadFrame(frame.string()); }
            catch (const std::runtime_error&) { failed = true; }
            require(failed, "Malformed/nonfinite detection must be rejected in full");
        }
        std::cout << "Pipeline input and artifact publication checks passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}

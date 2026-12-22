#include "frame_loader.hpp"

#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>

std::vector<Point> loadFrame(const std::string& filename) {
    std::ifstream file(filename);
    if (!file) throw std::runtime_error("Could not open frame file: " + filename);
    std::vector<Point> points;
    std::string line;
    int lineNumber = 0;
    while (std::getline(file, line)) {
        ++lineNumber;
        std::istringstream input(line);
        input >> std::ws;
        if (input.eof()) continue; // Empty and whitespace-only frames are valid.
        double x, y;
        std::string extra;
        if (!(input >> x >> y) || (input >> extra) || !std::isfinite(x) || !std::isfinite(y)) {
            throw std::runtime_error("Malformed detection in " + filename + ":" + std::to_string(lineNumber));
        }
        points.push_back({x, y});
    }
    if (file.bad()) throw std::runtime_error("Could not read frame file: " + filename);
    return points;
}

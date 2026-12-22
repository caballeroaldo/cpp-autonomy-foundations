#ifndef FRAME_LOADER_HPP
#define FRAME_LOADER_HPP

#include <string>
#include <vector>
#include "../tracking/tracker.hpp"

// Empty/whitespace-only files are valid; unreadable or malformed files throw.
std::vector<Point> loadFrame(const std::string& filename);

#endif
#ifndef FRAME_EXPORT_HPP
#define FRAME_EXPORT_HPP

#include <string>
#include <vector>

#include "../tracking/frame_result.hpp"

void exportFrameData(
    const std::vector<FrameRecord>& frameRecords,
    const std::string& filename
);

#endif
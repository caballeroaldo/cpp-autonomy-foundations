#include "frame_export.hpp"

#include <fstream>
#include "../tracking/artifact_io.hpp"
#include <iostream>

void exportFrameData(
    const std::vector<FrameRecord>& frameRecords,
    const std::string& filename)
{
    artifact_io::writeFile(filename, [&](std::ostream& out) {
        out << "frame,"
            << "track_id,"
            << "pred_x,pred_y,"
            << "x,y,"
            << "vel_x,vel_y,"
            << "prediction_error,state,track_status\n";

        for (const FrameRecord& record : frameRecords)
        {
            out
                << record.frameNumber << ","
                << record.trackId << ","

                << record.predictedPosition.x << ","
                << record.predictedPosition.y << ","

                << record.position.x << ","
                << record.position.y << ","

                << record.velocity.x << ","
                << record.velocity.y << ","

                << record.predictionError << ","
                << (record.state == FrameState::Created ? "created" :
                    record.state == FrameState::Matched ? "matched" : "predicted") << ","
                << (record.trackStatus == TrackStatus::Confirmed ? "confirmed" : "tentative")
                << "\n";
        }

    });
    std::cout << "Exported "
              << filename
              << "\n";
}

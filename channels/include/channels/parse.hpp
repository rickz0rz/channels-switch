// Functions that read JSON responses into models.
//
// The server can send null for a list, or leave out a key. The parse functions use an empty
// value for each of these. They throw nlohmann::json::exception when the JSON is not valid.

#pragma once

#include <string_view>
#include <vector>

#include "channels/models.hpp"

namespace channels::parse {

ServerStatus server_status(std::string_view json);
DvrStatus dvr_status(std::string_view json);
std::vector<Channel> channels(std::string_view json);
std::vector<Show> shows(std::string_view json);
Show show(std::string_view json);
std::vector<Episode> episodes(std::string_view json);
Episode episode(std::string_view json);
std::vector<GuideChannel> guide(std::string_view json);
std::vector<RecordingJob> recording_jobs(std::string_view json);

}  // namespace channels::parse

// The configuration of the app: the server URL and the client that uses it.

#pragma once

#include <memory>
#include <string>

#include "channels/client.hpp"

namespace chanswitch {

struct AppConfig {
    // The server root, for example "http://192.0.2.10:8089". Empty when no configuration was found.
    std::string server_url;
    // The configuration file that the app read, or the file that it looked for.
    std::string config_path;
    // An optional file for the log, from the "log_file" value of the configuration file.
    // It is useful on the Switch without nxlink, and in an emulator.
    std::string log_file;
    // An optional stream that the player opens at start, from "-p <url>" or the "play_url" value.
    // It is for tests, for example in an emulator that cannot send input.
    std::string play_url;
    // The mpv log level, from the "mpv_log_level" value: for example "info" (the default), "v" or "debug".
    std::string mpv_log_level;
    // The mpv "hwdec" and "deinterlace" values. Empty values select the defaults of the platform.
    // Ryujinx needs "hwdec": "no", because it cannot decode MPEG-2 in its NVDEC emulation.
    std::string hwdec;
    std::string deinterlace;
    // The mpv "audio-channels" value. An empty value selects the default of the platform.
    std::string audio_channels;
};

// Reads the configuration. The first source that has a server URL wins:
//   1. The "-s <url>" argument.
//   2. The CHANSWITCH_SERVER environment variable (desktop only).
//   3. The "server_url" value of the configuration file.
// The configuration file is sdmc:/config/chanswitch/config.json on the Switch and
// ~/.config/chanswitch/config.json on the desktop.
AppConfig load_config(int argc, char* argv[]);

// The client for the configured server, or null when no server is configured.
std::shared_ptr<channels::Client> client();
void set_client(std::shared_ptr<channels::Client> client);

const AppConfig& config();
void set_config(AppConfig config);

}  // namespace chanswitch

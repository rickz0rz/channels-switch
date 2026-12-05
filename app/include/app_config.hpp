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

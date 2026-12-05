#include "app_config.hpp"

#include <borealis/core/logger.hpp>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>

namespace chanswitch {
namespace {

std::shared_ptr<channels::Client> g_client;
AppConfig g_config;

std::string config_file_path()
{
#ifdef __SWITCH__
    return "sdmc:/config/chanswitch/config.json";
#else
    const char* home = std::getenv("HOME");
    return std::string(home ? home : ".") + "/.config/chanswitch/config.json";
#endif
}

// Reads the configuration file into result. A missing file is not an error.
void read_config_file(AppConfig& result)
{
    std::ifstream file(result.config_path);
    if (!file) {
        return;
    }
    try {
        auto json = nlohmann::json::parse(file);
        result.server_url = json.value("server_url", "");
        result.log_file = json.value("log_file", "");
        result.play_url = json.value("play_url", "");
        result.mpv_log_level = json.value("mpv_log_level", "");
        result.hwdec = json.value("hwdec", "");
        result.deinterlace = json.value("deinterlace", "");
        result.audio_channels = json.value("audio_channels", "");
    } catch (const std::exception& error) {
        brls::Logger::error("Cannot read {}: {}", result.config_path, error.what());
    }
}

}  // namespace

AppConfig load_config(int argc, char* argv[])
{
    AppConfig result;
    result.config_path = config_file_path();
    read_config_file(result);

#ifndef __SWITCH__
    if (const char* env = std::getenv("CHANSWITCH_SERVER"); env && *env) {
        result.server_url = env;
    }
#endif

    for (int i = 1; i + 1 < argc; i++) {
        if (std::strcmp(argv[i], "-s") == 0) {
            result.server_url = argv[i + 1];
        } else if (std::strcmp(argv[i], "-p") == 0) {
            result.play_url = argv[i + 1];
        }
    }

    return result;
}

std::shared_ptr<channels::Client> client() { return g_client; }
void set_client(std::shared_ptr<channels::Client> client) { g_client = std::move(client); }

const AppConfig& config() { return g_config; }
void set_config(AppConfig config) { g_config = std::move(config); }

}  // namespace chanswitch

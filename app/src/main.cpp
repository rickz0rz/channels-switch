// chanswitch: a Channels DVR client.
//
// Arguments:
//   -s <url>  The server URL, for example http://192.0.2.10:8089.
//   -d        Debug log level.
//   -o <file> Write the log to a file.
//   -v        Show the Borealis debug view.
//   -p <url>  Open the player with this stream at start. For tests.

#include <borealis.hpp>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

#include "activity/main_activity.hpp"
#include "activity/player_activity.hpp"
#include "app_config.hpp"
#include "view/channels_view.hpp"

using namespace brls::literals;

namespace {

// Sends the log to a file. The Borealis logger does not flush, so a flush follows each line.
// fsync also tells the Switch file system (and Ryujinx) to write the data. Without it, the newest
// lines stay in a buffer and do not appear in the file.
void set_log_file(const char* path)
{
    std::FILE* log = std::fopen(path, "w+");
    if (!log) {
        return;
    }
    brls::Logger::setLogOutput(log);
    brls::Logger::getLogEvent()->subscribe([log](auto, auto, const auto&) {
        std::fflush(log);
        fsync(fileno(log));
    });
}

}  // namespace

int main(int argc, char* argv[])
{
    // Line buffering for stdout, so that nxlink and a terminal show each log line at once.
    std::setvbuf(stdout, nullptr, _IOLBF, 0);

    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "-d") == 0) {
            brls::Logger::setLogLevel(brls::LogLevel::LOG_DEBUG);
        } else if (std::strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            set_log_file(argv[++i]);
        } else if (std::strcmp(argv[i], "-v") == 0) {
            brls::Application::enableDebuggingView(true);
        }
    }

    auto config = chanswitch::load_config(argc, argv);
    if (!config.log_file.empty()) {
        set_log_file(config.log_file.c_str());
    }
    if (!config.server_url.empty()) {
        brls::Logger::info("Server: {}", config.server_url);
        chanswitch::set_client(std::make_shared<channels::Client>(config.server_url));
    } else {
        brls::Logger::warning("No server URL. Searched: {}", config.config_path);
    }
    chanswitch::MpvPlayer::setOptions({config.hwdec, config.deinterlace, config.mpv_log_level, config.audio_channels});
    chanswitch::set_config(std::move(config));

    if (!brls::Application::init()) {
        brls::Logger::error("Unable to init Borealis application");
        return EXIT_FAILURE;
    }

    brls::Application::createWindow("main/title"_i18n);
    brls::Application::getPlatform()->setThemeVariant(brls::ThemeVariant::DARK);
    brls::Application::setGlobalQuit(true);

    brls::Theme::getLightTheme().addColor("chanswitch/secondary_text", nvgRGB(110, 110, 110));
    brls::Theme::getDarkTheme().addColor("chanswitch/secondary_text", nvgRGB(165, 165, 165));

    brls::Application::registerXMLView("ChannelsView", ChannelsView::create);

    brls::Application::pushActivity(new MainActivity());
    if (const auto& url = chanswitch::config().play_url; !url.empty()) {
        chanswitch::PlayQueue queue;
        queue.items.push_back({url, "", url, false, 0});
        brls::Application::pushActivity(new chanswitch::PlayerActivity(std::move(queue)), brls::TransitionAnimation::NONE);
    }

    while (brls::Application::mainLoop()) {
    }

    return EXIT_SUCCESS;
}

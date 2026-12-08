#include "player/mpv_player.hpp"

#include <glad/glad.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <clocale>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#ifdef __SWITCH__
#include <switch.h>
#include <sys/stat.h>
#endif

#include "log_timing.hpp"

namespace channels_switch {
namespace {

PlayerOptions g_options;

void* getProcAddress(void*, const char* name) { return (void*)glfwGetProcAddress(name); }

void check(int status, const char* what)
{
    if (status < 0) {
        brls::Logger::error("mpv: {} failed: {}", what, mpv_error_string(status));
    }
}

#ifdef __SWITCH__
// Tegra decode with a copy back to memory. The stock devkitPro mpv has no zero-copy path for the
// Tegra decoder, but the copy-back path uses the FFmpeg decoder of devkitPro, which supports it.
// If the decoder fails, mpv uses software decode.
constexpr const char* kDefaultHwdec = "nvtegra-copy";
// Deinterlace runs on the CPU after a copy back. Start with it off and measure on a console.
constexpr const char* kDefaultDeinterlace = "no";
// SDL opens a 5.1 output, but the console plays only the front left and right channels.
// The center channel, which has the dialog, is then lost. A stereo mix keeps it.
constexpr const char* kDefaultAudioChannels = "stereo";
#else
constexpr const char* kDefaultHwdec = "auto-safe";
constexpr const char* kDefaultDeinterlace = "auto";
constexpr const char* kDefaultAudioChannels = "auto-safe";
#endif

void setOption(mpv_handle* mpv, const char* name, const std::string& value)
{
    int status = mpv_set_option_string(mpv, name, value.c_str());
    if (status < 0) {
        brls::Logger::warning("mpv: option {}={} failed: {}", name, value, mpv_error_string(status));
    }
}

void logMessage(const mpv_event_log_message* msg)
{
    std::string text = msg->text ? msg->text : "";
    while (!text.empty() && text.back() == '\n') {
        text.pop_back();
    }
    switch (msg->log_level) {
    case MPV_LOG_LEVEL_FATAL:
    case MPV_LOG_LEVEL_ERROR:
        brls::Logger::error("mpv/{}: {}", msg->prefix, text);
        break;
    case MPV_LOG_LEVEL_WARN:
        brls::Logger::warning("mpv/{}: {}", msg->prefix, text);
        break;
    default:
        brls::Logger::info("mpv/{}: {}", msg->prefix, text);
        break;
    }
}

#ifdef __SWITCH__
uint16_t readU16(const uint8_t* p) { return (uint16_t)(p[0] << 8 | p[1]); }
uint32_t readU32(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

// The family name (name ID 1) of a TrueType font, from its "name" table. Empty when not found.
std::string fontFamily(const uint8_t* data, size_t size)
{
    if (size < 12) return "";
    uint16_t tables = readU16(data + 4);
    for (uint16_t i = 0; i < tables && 12 + (size_t)(i + 1) * 16 <= size; i++) {
        const uint8_t* record = data + 12 + i * 16;
        if (std::memcmp(record, "name", 4) != 0) continue;
        size_t table = readU32(record + 8);
        if (table + 6 > size) return "";
        uint16_t count = readU16(data + table + 2);
        size_t strings = table + readU16(data + table + 4);
        for (uint16_t n = 0; n < count && table + 6 + (size_t)(n + 1) * 12 <= size; n++) {
            const uint8_t* name = data + table + 6 + n * 12;
            uint16_t platform = readU16(name), nameId = readU16(name + 6);
            size_t length = readU16(name + 8), offset = strings + readU16(name + 10);
            // Windows names are UTF-16BE. The family names of the system fonts are ASCII.
            if (platform != 3 || nameId != 1 || offset + length > size) continue;
            std::string family;
            for (size_t k = 0; k + 1 < length; k += 2) {
                if (data[offset + k] == 0) family += (char)data[offset + k + 1];
            }
            return family;
        }
        return "";
    }
    return "";
}

// libass on the Switch has no font provider, so captions have no font. Write the standard system
// font to the SD card once, and give its folder to mpv.
void setupCaptionFont(mpv_handle* mpv)
{
    PlFontData font;
    Result rc = plGetSharedFontByType(&font, PlSharedFontType_Standard);
    if (R_FAILED(rc)) {
        brls::Logger::warning("mpv: no system font for captions: {:#x}", rc);
        return;
    }
    const std::string dir = "sdmc:/config/channels-switch/fonts";
    const std::string path = dir + "/system.ttf";
    mkdir("sdmc:/config", 0777);
    mkdir("sdmc:/config/channels-switch", 0777);
    mkdir(dir.c_str(), 0777);
    struct stat info {};
    if (stat(path.c_str(), &info) != 0 || (size_t)info.st_size != font.size) {
        FILE* file = std::fopen(path.c_str(), "wb");
        bool written = file && std::fwrite(font.address, 1, font.size, file) == font.size;
        if (file) std::fclose(file);
        if (!written) {
            brls::Logger::warning("mpv: cannot write the caption font to {}", path);
            std::remove(path.c_str());
            return;
        }
        brls::Logger::info("mpv: wrote the caption font to {} ({} bytes)", path, font.size);
    }
    std::string family = fontFamily(static_cast<const uint8_t*>(font.address), font.size);
    brls::Logger::info("mpv: caption font \"{}\"", family);
    setOption(mpv, "sub-font-provider", "none");
    setOption(mpv, "sub-fonts-dir", dir);
    if (!family.empty()) {
        setOption(mpv, "sub-font", family);
    }
}
#endif

// Property identifiers for mpv_observe_property.
enum PropertyId : uint64_t { kPause = 1, kTimePos, kDuration, kPausedForCache, kIdleActive };

}  // namespace

void MpvPlayer::setOptions(PlayerOptions options) { g_options = std::move(options); }

MpvPlayer& MpvPlayer::instance()
{
    // The player stays until the app exits. The exit event frees mpv while the GL context still exists.
    static MpvPlayer* player = new MpvPlayer();
    return *player;
}

MpvPlayer::MpvPlayer()
{
    init();
    brls::Application::getExitEvent()->subscribe([this]() { shutdown(); });
}

void MpvPlayer::init()
{
    // mpv needs the C locale for numbers.
    std::setlocale(LC_NUMERIC, "C");

    brls::Time initStartUs = brls::getCPUTimeUsec();
    mpv = mpv_create();
    if (!mpv) {
        brls::fatal("mpv_create failed");
    }

    setOption(mpv, "vo", "libmpv");
    setOption(mpv, "idle", "yes");
    setOption(mpv, "terminal", "no");
    setOption(mpv, "config", "no");
    setOption(mpv, "osd-level", "0");
    setOption(mpv, "input-default-bindings", "no");
    setOption(mpv, "input-vo-keyboard", "no");
#ifndef __SWITCH__
    setOption(mpv, "ytdl", "no");
#endif
    setOption(mpv, "user-agent", "channels-switch");
    setOption(mpv, "network-timeout", "15");
    // Captions are off at start. The player view has a button to show them.
    setOption(mpv, "sub-visibility", "no");
    // Make the track of the closed captions (EIA-608 in the video) when the file opens. Without
    // it, the track comes later, when the first caption arrives, and mpv does not select it.
    setOption(mpv, "sub-create-cc-track", "yes");
    setOption(mpv, "hwdec", g_options.hwdec.empty() ? kDefaultHwdec : g_options.hwdec);
    setOption(mpv, "deinterlace", g_options.deinterlace.empty() ? kDefaultDeinterlace : g_options.deinterlace);
    setOption(mpv, "audio-channels",
              g_options.audioChannels.empty() ? kDefaultAudioChannels : g_options.audioChannels);
#ifdef __SWITCH__
    // The Switch has 3 cores for an app, and a small memory.
    setOption(mpv, "vd-lavc-threads", "3");
    // The default list of mpv does not include MPEG-2, which most cable channels use.
    setOption(mpv, "hwdec-codecs", "all");
    setOption(mpv, "vd-lavc-dr", "yes");
    setOption(mpv, "opengl-glfinish", "yes");
    setOption(mpv, "demuxer-max-bytes", "32MiB");
    setOption(mpv, "demuxer-max-back-bytes", "16MiB");
    setupCaptionFont(mpv);
#endif

    check(mpv_request_log_messages(mpv, g_options.logLevel.empty() ? "info" : g_options.logLevel.c_str()),
          "request log messages");

    if (mpv_initialize(mpv) < 0) {
        brls::fatal("mpv_initialize failed");
    }

    check(mpv_observe_property(mpv, kPause, "pause", MPV_FORMAT_FLAG), "observe pause");
    check(mpv_observe_property(mpv, kTimePos, "time-pos", MPV_FORMAT_DOUBLE), "observe time-pos");
    check(mpv_observe_property(mpv, kDuration, "duration", MPV_FORMAT_DOUBLE), "observe duration");
    check(mpv_observe_property(mpv, kPausedForCache, "paused-for-cache", MPV_FORMAT_FLAG), "observe paused-for-cache");
    check(mpv_observe_property(mpv, kIdleActive, "idle-active", MPV_FORMAT_FLAG), "observe idle-active");

    mpv_opengl_init_params glInit{getProcAddress, nullptr};
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_API_TYPE, const_cast<char*>(MPV_RENDER_API_TYPE_OPENGL)},
        {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glInit},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    };
    if (mpv_render_context_create(&renderContext, mpv, params) < 0) {
        brls::fatal("mpv_render_context_create failed");
    }

    // mpv calls onWakeup on its own thread. The events are read on the UI thread.
    mpv_set_wakeup_callback(mpv, onWakeup, this);

    char* version = mpv_get_property_string(mpv, "mpv-version");
    char* ffmpeg = mpv_get_property_string(mpv, "ffmpeg-version");
    brls::Logger::info("mpv: {} (FFmpeg {}), started in {} ms", version ? version : "?", ffmpeg ? ffmpeg : "?",
                       (brls::getCPUTimeUsec() - initStartUs) / 1000);
    mpv_free(version);
    mpv_free(ffmpeg);
}

void MpvPlayer::shutdown()
{
    if (renderContext) {
        mpv_render_context_free(renderContext);
        renderContext = nullptr;
    }
    if (mpv) {
        mpv_terminate_destroy(mpv);
        mpv = nullptr;
    }
}

void MpvPlayer::onWakeup(void* self)
{
    brls::sync([self]() { static_cast<MpvPlayer*>(self)->processEvents(); });
}

void MpvPlayer::processEvents()
{
    while (mpv) {
        mpv_event* e = mpv_wait_event(mpv, 0);
        if (e->event_id == MPV_EVENT_NONE) {
            break;
        }

        switch (e->event_id) {
        case MPV_EVENT_LOG_MESSAGE:
            logMessage(static_cast<mpv_event_log_message*>(e->data));
            break;

        case MPV_EVENT_PROPERTY_CHANGE: {
            auto* p = static_cast<mpv_event_property*>(e->data);
            bool known = p->data != nullptr;
            switch (e->reply_userdata) {
            case kPause:
                paused_ = known && *static_cast<int*>(p->data);
                break;
            case kTimePos:
                position_ = known ? *static_cast<double*>(p->data) : 0;
                break;
            case kDuration:
                duration_ = known ? *static_cast<double*>(p->data) : 0;
                break;
            case kPausedForCache:
                buffering_ = known && *static_cast<int*>(p->data);
                break;
            case kIdleActive:
                idle_ = !known || *static_cast<int*>(p->data);
                break;
            }
            break;
        }

        case MPV_EVENT_START_FILE:
            lastError_.clear();
            buffering_ = true;
            brls::Logger::info("mpv: opening, {} ms after the load", (brls::getCPUTimeUsec() - loadStartUs_) / 1000);
            break;

        case MPV_EVENT_FILE_LOADED:
            buffering_ = false;
            loading_ = false;
            brls::Logger::info("mpv: playing {}, {} ms after the load", videoInfo(),
                               (brls::getCPUTimeUsec() - loadStartUs_) / 1000);
            selectCaptionTrack();
            event.fire(PlayerEvent::FileLoaded);
            break;

        case MPV_EVENT_PLAYBACK_RESTART:
            // The first restart after a load is the first frame. Later restarts come from seeks.
            if (waitingFirstFrame_) {
                waitingFirstFrame_ = false;
                brls::Logger::info("mpv: first frame, {} ms after the load. Log writes since the load: {} lines, {} ms",
                                   (brls::getCPUTimeUsec() - loadStartUs_) / 1000, log_timing::lines - loadLogLines_,
                                   (log_timing::writeUs - loadLogWriteUs_) / 1000);
            }
            break;

        case MPV_EVENT_END_FILE: {
            auto* end = static_cast<mpv_event_end_file*>(e->data);
            buffering_ = false;
            static const char* reasons[] = {"end of stream", "", "stopped", "quit", "error", "redirect"};
            int reason = (int)end->reason;
            brls::Logger::info("mpv: stream closed: {}", reason >= 0 && reason < 6 ? reasons[reason] : "unknown");
            if (end->reason == MPV_END_FILE_REASON_ERROR || end->reason == MPV_END_FILE_REASON_EOF) {
                loading_ = false;
            }
            if (end->reason == MPV_END_FILE_REASON_EOF) {
                event.fire(PlayerEvent::Ended);
            } else if (end->reason == MPV_END_FILE_REASON_ERROR) {
                lastError_ = mpv_error_string(end->error);
                brls::Logger::error("mpv: playback failed: {}", lastError_);
                event.fire(PlayerEvent::Failed);
            }
            break;
        }

        default:
            break;
        }
    }
}

void MpvPlayer::command(std::initializer_list<const char*> args)
{
    if (!mpv) {
        return;
    }
    std::vector<const char*> cmd(args);
    cmd.push_back(nullptr);
    check(mpv_command_async(mpv, 0, cmd.data()), cmd[0]);
}

void MpvPlayer::load(const std::string& url, double startSeconds)
{
    brls::Logger::info("mpv: load {} at {:.0f} s", url, startSeconds);
    loading_ = true;
    loadStartUs_ = brls::getCPUTimeUsec();
    waitingFirstFrame_ = true;
    loadLogLines_ = log_timing::lines;
    loadLogWriteUs_ = log_timing::writeUs;
    nextLoadReportUs_ = loadStartUs_ + 5 * 1000 * 1000;
    position_ = 0;
    duration_ = 0;
    lastError_.clear();
    if (startSeconds > 0) {
        std::string options = "start=" + std::to_string(startSeconds);
        // The fourth argument of loadfile changed in mpv 0.38 (an index came before the options).
#if MPV_CLIENT_API_VERSION >= MPV_MAKE_VERSION(2, 3)
        command({"loadfile", url.c_str(), "replace", "-1", options.c_str()});
#else
        command({"loadfile", url.c_str(), "replace", options.c_str()});
#endif
    } else {
        command({"loadfile", url.c_str(), "replace"});
    }
    setPaused(false);
}

void MpvPlayer::stop()
{
    loading_ = false;
    command({"stop"});
}

void MpvPlayer::setPaused(bool paused)
{
    if (!mpv) {
        return;
    }
    int flag = paused ? 1 : 0;
    check(mpv_set_property_async(mpv, 0, "pause", MPV_FORMAT_FLAG, &flag), "set pause");
}

void MpvPlayer::toggleCaptions()
{
    if (!mpv) {
        return;
    }
    captions_ = !captions_;
    int flag = captions_ ? 1 : 0;
    check(mpv_set_property_async(mpv, 0, "sub-visibility", MPV_FORMAT_FLAG, &flag), "set sub-visibility");
    selectCaptionTrack();
}

void MpvPlayer::selectCaptionTrack()
{
    if (!mpv || !captions_) {
        return;
    }
    auto subs = tracks("sub");
    std::string names;
    for (const auto& track : subs) {
        names += (names.empty() ? "" : ", ") + std::to_string(track.id) + " " + track.codec +
                 (track.selected ? " (selected)" : "");
    }
    brls::Logger::info("mpv: caption tracks: {}", names.empty() ? "none" : names);
    if (subs.empty()) {
        return;
    }
    for (const auto& track : subs) {
        if (track.selected) {
            return;
        }
    }
    int64_t id = subs.front().id;
    check(mpv_set_property_async(mpv, 0, "sid", MPV_FORMAT_INT64, &id), "set sid");
}

std::vector<Track> MpvPlayer::tracks(const std::string& type)
{
    std::vector<Track> result;
    if (!mpv) {
        return result;
    }
    mpv_node list;
    if (mpv_get_property(mpv, "track-list", MPV_FORMAT_NODE, &list) < 0) {
        return result;
    }
    if (list.format == MPV_FORMAT_NODE_ARRAY) {
        for (int i = 0; i < list.u.list->num; i++) {
            const mpv_node& item = list.u.list->values[i];
            if (item.format != MPV_FORMAT_NODE_MAP) {
                continue;
            }
            Track track;
            std::string trackType;
            for (int k = 0; k < item.u.list->num; k++) {
                const char* key = item.u.list->keys[k];
                const mpv_node& value = item.u.list->values[k];
                if (value.format == MPV_FORMAT_STRING) {
                    if (std::strcmp(key, "type") == 0) trackType = value.u.string;
                    else if (std::strcmp(key, "title") == 0) track.title = value.u.string;
                    else if (std::strcmp(key, "lang") == 0) track.language = value.u.string;
                    else if (std::strcmp(key, "codec") == 0) track.codec = value.u.string;
                } else if (value.format == MPV_FORMAT_INT64) {
                    if (std::strcmp(key, "id") == 0) track.id = value.u.int64;
                    else if (std::strcmp(key, "demux-channel-count") == 0) track.channels = (int)value.u.int64;
                } else if (value.format == MPV_FORMAT_FLAG && std::strcmp(key, "selected") == 0) {
                    track.selected = value.u.flag != 0;
                }
            }
            if (trackType == type) {
                result.push_back(std::move(track));
            }
        }
    }
    mpv_free_node_contents(&list);
    return result;
}

void MpvPlayer::selectAudioTrack(int64_t id)
{
    if (!mpv) {
        return;
    }
    check(mpv_set_property_async(mpv, 0, "aid", MPV_FORMAT_INT64, &id), "set aid");
}

std::string MpvPlayer::displayProperty(const char* name)
{
    if (!mpv) {
        return "";
    }
    char* value = mpv_get_property_osd_string(mpv, name);
    std::string result = value ? value : "";
    mpv_free(value);
    return result;
}

void MpvPlayer::seekRelative(double seconds)
{
    std::string value = std::to_string(seconds);
    command({"seek", value.c_str(), "relative"});
}

void MpvPlayer::seekAbsolute(double seconds)
{
    std::string value = std::to_string(seconds);
    command({"seek", value.c_str(), "absolute"});
}

std::string MpvPlayer::videoInfo()
{
    if (!mpv) {
        return "";
    }
    char* codec = mpv_get_property_string(mpv, "video-codec");
    char* hwdec = mpv_get_property_string(mpv, "hwdec-current");
    std::string info = std::string(codec ? codec : "unknown codec") + " (hwdec: " + (hwdec ? hwdec : "no") + ")";
    mpv_free(codec);
    mpv_free(hwdec);
    return info;
}

void MpvPlayer::reportSlowLoad()
{
    if (!loading_ || brls::getCPUTimeUsec() < nextLoadReportUs_) {
        return;
    }
    nextLoadReportUs_ += 5 * 1000 * 1000;
    brls::Logger::warning("mpv: still opening after {} s. Idle: {}, cache: {}, network speed: {}",
                          (brls::getCPUTimeUsec() - loadStartUs_) / 1000000, displayProperty("idle-active"),
                          displayProperty("demuxer-cache-state/cache-end"), displayProperty("cache-speed"));
}

void MpvPlayer::render()
{
    reportSlowLoad();
    if (!renderContext) {
        return;
    }

    GLint framebuffer = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);
    int width = (int)brls::Application::windowWidth;
    int height = (int)brls::Application::windowHeight;

    mpv_opengl_fbo fbo{(int)framebuffer, width, height, 0};
    int flipY = 1;
    int blockForTargetTime = 0;  // Do not block the UI thread.
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_OPENGL_FBO, &fbo},
        {MPV_RENDER_PARAM_FLIP_Y, &flipY},
        {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &blockForTargetTime},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    };
    mpv_render_context_render(renderContext, params);
    mpv_render_context_report_swap(renderContext);

    // mpv changes the GL state. NanoVG expects the window framebuffer and the full viewport.
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glViewport(0, 0, width, height);
}

}  // namespace channels_switch

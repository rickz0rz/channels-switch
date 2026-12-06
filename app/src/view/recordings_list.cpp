#include "view/recordings_list.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>

#include "ui/image_cache.hpp"
#include "ui/style.hpp"

using namespace brls::literals;

namespace channels_switch {
namespace {

constexpr float kRowHeight = 62;
constexpr float kRowGap = 6;
constexpr float kShowWidth = 420;
constexpr float kColumnGap = 16;
constexpr float kRadius = 4;
constexpr float kImageWidth = 96;

void fillRow(NVGcontext* vg, float x, float y, float width, NVGcolor color)
{
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, width, kRowHeight, kRadius);
    nvgFillColor(vg, color);
    nvgFill(vg);
}

}  // namespace

double watchedFraction(const channels::Episode& episode)
{
    if (episode.watched || episode.playback_time <= 0 || episode.duration <= 0) {
        return 0;
    }
    return std::clamp(episode.playback_time / episode.duration, 0.0, 1.0);
}

std::string shortSeasonEpisode(const channels::Episode& episode)
{
    std::string text;
    if (episode.season_number) {
        text = "S" + std::to_string(*episode.season_number);
    }
    if (episode.episode_number) {
        text += (text.empty() ? "E" : " E") + std::to_string(*episode.episode_number);
    }
    return text;
}

std::string recordedDate(const channels::Episode& episode)
{
    std::time_t time = (std::time_t)(episode.created_at_ms / 1000);
    std::tm local{};
    localtime_r(&time, &local);
    char month[16];
    std::strftime(month, sizeof(month), "%b", &local);
    return std::string(month) + " " + std::to_string(local.tm_mday);
}

RecordingsList::RecordingsList()
{
    this->setFocusable(true);
    this->setHideHighlight(true);
    this->setHideClickAnimation(true);

    this->registerAction("", brls::BUTTON_NAV_UP, [this](brls::View*) { move(-1); return true; }, true, true);
    this->registerAction("", brls::BUTTON_NAV_DOWN, [this](brls::View*) { move(1); return true; }, true, true);
    this->registerAction("", brls::BUTTON_NAV_LEFT, [this](brls::View*) {
        if (episodeColumn) {
            setColumn(false);
        } else {
            this->shakeHighlight(brls::FocusDirection::LEFT);
        }
        return true;
    }, true, true);
    this->registerAction("", brls::BUTTON_NAV_RIGHT, [this](brls::View*) {
        if (!episodeColumn && !shows.empty()) {
            setColumn(true);
        } else {
            this->shakeHighlight(brls::FocusDirection::RIGHT);
        }
        return true;
    }, true, true);
    this->registerAction("main/guide/page_up"_i18n, brls::BUTTON_LB, [this](brls::View*) {
        move(-visibleRows());
        return true;
    }, true, true);
    this->registerAction("main/guide/page_down"_i18n, brls::BUTTON_RB, [this](brls::View*) {
        move(visibleRows());
        return true;
    }, true, true);
    this->registerAction("main/recordings/play"_i18n, brls::BUTTON_A, [this](brls::View*) {
        if (shows.empty()) {
            return true;
        }
        if (!episodeColumn) {
            setColumn(true);
        } else if (onPlay) {
            onPlay(showIndex, episodeIndex, false);
        }
        return true;
    });
    this->registerAction("main/recordings/from_start"_i18n, brls::BUTTON_X, [this](brls::View*) {
        if (episodeColumn && onPlay) {
            onPlay(showIndex, episodeIndex, true);
        }
        return true;
    });
}

void RecordingsList::setShows(std::vector<RecordedShow> newShows)
{
    // Keep the focus on the same show and episode when they are still in the list.
    std::string showId, episodeId;
    if (showIndex < shows.size()) {
        showId = shows[showIndex].show.id;
        if (episodeIndex < shows[showIndex].episodes.size()) {
            episodeId = shows[showIndex].episodes[episodeIndex].id;
        }
    }
    shows = std::move(newShows);

    size_t newShow = std::min(showIndex, shows.empty() ? 0 : shows.size() - 1);
    // When the episode is gone (for example after a delete), the focus goes to the episode that
    // is now at the same place.
    size_t newEpisode = episodeIndex;
    for (size_t i = 0; i < shows.size(); i++) {
        if (shows[i].show.id != showId) continue;
        newShow = i;
        for (size_t j = 0; j < shows[i].episodes.size(); j++) {
            if (shows[i].episodes[j].id == episodeId) newEpisode = j;
        }
    }
    if (newShow < shows.size()) {
        newEpisode = std::min(newEpisode, shows[newShow].episodes.empty() ? 0 : shows[newShow].episodes.size() - 1);
    }
    bool sameShow = newShow < shows.size() && shows[newShow].show.id == showId;
    showIndex = newShow;
    episodeIndex = sameShow ? newEpisode : 0;
    int visible = visibleRows();
    showTop = std::min(showTop, showIndex);
    if (showIndex >= showTop + visible) showTop = showIndex - visible + 1;
    episodeTop = sameShow ? std::min(episodeTop, episodeIndex) : 0;
    if (episodeIndex >= episodeTop + visible) episodeTop = episodeIndex - visible + 1;
    episodeColumn = episodeColumn && !shows.empty();
    focusChanged();
}

const channels::Episode* RecordingsList::focusedEpisode() const
{
    if (!episodeColumn || showIndex >= shows.size()) {
        return nullptr;
    }
    const auto& episodes = shows[showIndex].episodes;
    return episodeIndex < episodes.size() ? &episodes[episodeIndex] : nullptr;
}

int RecordingsList::visibleRows() { return std::max(1, (int)((getHeight() + kRowGap) / (kRowHeight + kRowGap))); }

void RecordingsList::setColumn(bool episodes)
{
    if (episodes == episodeColumn) {
        return;
    }
    episodeColumn = episodes;
    focusChanged();
}

void RecordingsList::move(int delta)
{
    if (shows.empty()) {
        return;
    }
    size_t& index = episodeColumn ? episodeIndex : showIndex;
    size_t& top = episodeColumn ? episodeTop : showTop;
    size_t count = episodeColumn ? shows[showIndex].episodes.size() : shows.size();
    if (count == 0) {
        return;
    }
    int target = std::clamp((int)index + delta, 0, (int)count - 1);
    if (target == (int)index) {
        this->shakeHighlight(delta < 0 ? brls::FocusDirection::UP : brls::FocusDirection::DOWN);
        return;
    }
    index = (size_t)target;
    int visible = visibleRows();
    if (index < top) {
        top = index;
    } else if (index >= top + visible) {
        top = index - visible + 1;
    }
    if (!episodeColumn) {
        // Another show: its episodes start at the top.
        episodeIndex = 0;
        episodeTop = 0;
    }
    focusChanged();
}

void RecordingsList::focusChanged()
{
    if (onFocusChange) {
        onFocusChange();
    }
}

void RecordingsList::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
                          brls::FrameContext* ctx)
{
    if (shows.empty()) {
        return;
    }
    nvgFontFaceId(vg, brls::Application::getFont(brls::FONT_REGULAR));
    int visible = visibleRows();

    for (size_t i = showTop; i < shows.size() && i < showTop + visible; i++) {
        drawShow(vg, i, x, y + (i - showTop) * (kRowHeight + kRowGap), kShowWidth);
    }

    float episodeX = x + kShowWidth + kColumnGap;
    float episodeWidth = width - kShowWidth - kColumnGap;
    const auto& episodes = shows[showIndex].episodes;
    for (size_t i = episodeTop; i < episodes.size() && i < episodeTop + visible; i++) {
        bool focused = episodeColumn && i == episodeIndex && this->isFocused();
        drawEpisode(vg, episodes[i], focused, episodeX, y + (i - episodeTop) * (kRowHeight + kRowGap), episodeWidth);
    }
}

void RecordingsList::drawShow(NVGcontext* vg, size_t index, float x, float y, float width)
{
    const auto& entry = shows[index];
    bool selected = index == showIndex;
    bool focused = selected && !episodeColumn && this->isFocused();
    // The selected show stays light purple while the episodes have the focus.
    NVGcolor background = focused ? style::programFocused() : selected ? style::channelCell() : style::programLater();
    fillRow(vg, x, y, width, background);

    int texture = ImageCache::instance().texture(ImageCache::sized(entry.show.image_url, 192, 144));
    if (texture) {
        drawImageCover(vg, texture, x + 4, y + 4, kImageWidth, kRowHeight - 8, kRadius);
    }

    NVGcolor textColor = focused ? style::textOnFocused() : style::text();
    float textX = x + kImageWidth + 16;
    float countWidth = 0;
    if (entry.show.number_unwatched > 0) {
        // The number of unwatched episodes, in a badge at the right.
        std::string count = std::to_string(entry.show.number_unwatched);
        nvgFontSize(vg, 17);
        float bounds[4];
        countWidth = nvgTextBounds(vg, 0, 0, count.c_str(), nullptr, bounds) + 16;
        float badgeX = x + width - 12 - countWidth;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, badgeX, y + kRowHeight / 2 - 13, countWidth, 26, 13);
        nvgFillColor(vg, style::progress());
        nvgFill(vg);
        nvgFillColor(vg, style::text());
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgText(vg, badgeX + countWidth / 2, y + kRowHeight / 2, count.c_str(), nullptr);
    }

    nvgFontSize(vg, 21);
    nvgFillColor(vg, textColor);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    style::drawFittedText(vg, textX, y + kRowHeight / 2, x + width - textX - countWidth - 24, entry.show.name);
}

void RecordingsList::drawEpisode(NVGcontext* vg, const channels::Episode& episode, bool focused, float x, float y,
                                 float width)
{
    fillRow(vg, x, y, width, focused ? style::programFocused() : style::programNow());

    // A dot marks an episode that is not watched.
    float textX = x + 16;
    if (!episode.watched && episode.playback_time <= 0) {
        nvgBeginPath(vg);
        nvgCircle(vg, x + 16, y + kRowHeight / 2, 5);
        nvgFillColor(vg, focused ? style::progress() : style::secondaryText());
        nvgFill(vg);
    }
    textX += 16;

    std::string numbers = shortSeasonEpisode(episode);
    std::string name = episode.episode_title.empty() ? episode.title : episode.episode_title;
    std::string line = numbers.empty() ? name : numbers + "   " + name;

    std::string details = recordedDate(episode);
    if (episode.duration > 0) {
        details += "   " + std::to_string((int)std::lround(episode.duration / 60)) + " " + "main/recordings/minutes"_i18n;
    }
    if (!episode.completed) {
        details += "   " + "main/recordings/recording"_i18n;
    } else if (watchedFraction(episode) > 0) {
        int left = (int)std::lround((episode.duration - episode.playback_time) / 60);
        details += "   " + std::to_string(std::max(left, 1)) + " " + "main/recordings/minutes_left"_i18n;
    }

    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFontSize(vg, 20);
    nvgFillColor(vg, focused ? style::textOnFocused() : style::text());
    style::drawFittedText(vg, textX, y + 22, width - (textX - x) - 16, line);
    nvgFontSize(vg, 16);
    nvgFillColor(vg, focused ? nvgRGB(90, 70, 130) : style::secondaryText());
    style::drawFittedText(vg, textX, y + 45, width - (textX - x) - 16, details);

    double fraction = watchedFraction(episode);
    if (fraction > 0) {
        nvgSave(vg);
        nvgIntersectScissor(vg, x, y, width, kRowHeight);
        nvgBeginPath(vg);
        nvgRect(vg, x, y + kRowHeight - 4, width * (float)fraction, 4);
        nvgFillColor(vg, style::progress());
        nvgFill(vg);
        nvgRestore(vg);
    }
}

}  // namespace channels_switch

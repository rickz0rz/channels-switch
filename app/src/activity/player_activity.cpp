#include "activity/player_activity.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace brls::literals;

namespace chanswitch {
namespace {

constexpr brls::Time kOsdShowTimeUs = 4 * 1000 * 1000;
constexpr double kSeekBackSeconds = 10;
constexpr double kSeekForwardSeconds = 30;

std::string formatTime(double seconds)
{
    if (!(seconds > 0)) {
        seconds = 0;
    }
    long total = std::lround(seconds);
    char text[16];
    if (total >= 3600) {
        std::snprintf(text, sizeof(text), "%ld:%02ld:%02ld", total / 3600, (total / 60) % 60, total % 60);
    } else {
        std::snprintf(text, sizeof(text), "%ld:%02ld", total / 60, total % 60);
    }
    return text;
}

}  // namespace

PlayerView::PlayerView(PlayQueue queue)
    : queue(std::move(queue))
{
    this->inflateFromXMLRes("xml/views/player.xml");
    this->setFocusable(true);
    this->setHideHighlight(true);
    this->setHideClickAnimation(true);

    this->registerAction("hints/back"_i18n, brls::BUTTON_B, [this](brls::View*) {
        this->close();
        return true;
    });
    this->registerAction("main/player/pause"_i18n, brls::BUTTON_A, [this](brls::View*) {
        MpvPlayer::instance().togglePause();
        this->showOsd();
        return true;
    });
    this->registerAction("main/player/captions"_i18n, brls::BUTTON_X, [this](brls::View*) {
        MpvPlayer::instance().toggleCaptions();
        this->showOsd();
        return true;
    });
    this->registerAction(
        "main/player/back"_i18n, brls::BUTTON_LEFT,
        [this](brls::View*) {
            if (MpvPlayer::instance().duration() > 0) {
                MpvPlayer::instance().seekRelative(-kSeekBackSeconds);
            }
            this->showOsd();
            return true;
        },
        true, true);
    this->registerAction(
        "main/player/forward"_i18n, brls::BUTTON_RIGHT,
        [this](brls::View*) {
            if (MpvPlayer::instance().duration() > 0) {
                MpvPlayer::instance().seekRelative(kSeekForwardSeconds);
            }
            this->showOsd();
            return true;
        },
        true, true);
    // Up selects the next channel in the list (a higher number), as on a TV remote.
    this->registerAction(
        "main/player/next"_i18n, brls::BUTTON_UP,
        [this](brls::View*) {
            this->changeItem(1);
            return true;
        },
        true);
    this->registerAction(
        "main/player/previous"_i18n, brls::BUTTON_DOWN,
        [this](brls::View*) {
            this->changeItem(-1);
            return true;
        },
        true);

    playerSubscription = MpvPlayer::instance().getEvent()->subscribe([this](PlayerEvent event) {
        if (event == PlayerEvent::Failed) {
            this->showOsd();
        } else if (event == PlayerEvent::Ended) {
            this->close();
        }
    });

    brls::Application::getPlatform()->disableScreenDimming(true, "Playing video", "chanswitch");
    play(this->queue.index);
}

PlayerView::~PlayerView()
{
    MpvPlayer::instance().getEvent()->unsubscribe(playerSubscription);
    MpvPlayer::instance().stop();
    brls::Application::getPlatform()->disableScreenDimming(false, "", "chanswitch");
}

void PlayerView::play(size_t index)
{
    if (index >= queue.items.size()) {
        return;
    }
    queue.index = index;
    const auto& item = queue.items[index];
    MpvPlayer::instance().load(item.url, item.startSeconds);
    updateLabels();
    showOsd();
}

void PlayerView::changeItem(int delta)
{
    // The list wraps around at each end.
    if (queue.items.size() < 2) {
        return;
    }
    int count = (int)queue.items.size();
    int next = (((int)queue.index + delta) % count + count) % count;
    play((size_t)next);
}

void PlayerView::showOsd() { osdHideTime = brls::getCPUTimeUsec() + kOsdShowTimeUs; }

void PlayerView::close()
{
    // Pop on the next frame. The view must not delete itself during its own action.
    brls::sync([]() { brls::Application::popActivity(brls::TransitionAnimation::NONE); });
}

void PlayerView::updateLabels()
{
    const auto& item = queue.items[queue.index];
    title->setText(item.title);
    subtitle->setText(item.subtitle);
    subtitle->setVisibility(item.subtitle.empty() ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
}

void PlayerView::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
                      brls::FrameContext* ctx)
{
    auto& player = MpvPlayer::instance();

    // The video goes first, directly into the framebuffer. NanoVG draws the OSD on top later in the frame.
    player.render();

    // The status shows at all times when there is something to report.
    std::string statusText;
    if (!player.lastError().empty()) {
        statusText = "main/player/error"_i18n + "\n" + player.lastError();
    } else if (player.buffering()) {
        statusText = "main/player/buffering"_i18n;
    } else if (player.paused()) {
        statusText = "main/player/paused"_i18n;
    }
    status->setText(statusText);
    status->setVisibility(statusText.empty() ? brls::Visibility::INVISIBLE : brls::Visibility::VISIBLE);

    bool osdVisible = brls::getCPUTimeUsec() < osdHideTime || player.paused() || !player.lastError().empty();
    auto osdVisibility = osdVisible ? brls::Visibility::VISIBLE : brls::Visibility::INVISIBLE;
    osdTop->setVisibility(osdVisibility);
    osdBottom->setVisibility(osdVisibility);

    if (osdVisible) {
        bool live = queue.items[queue.index].live;
        position->setText(live ? "main/player/live"_i18n : formatTime(player.position()));
        duration->setText(live || player.duration() <= 0 ? "" : formatTime(player.duration()));
    }

    brls::Box::draw(vg, x, y, width, height, style, ctx);

    if (osdVisible) {
        drawProgress(vg);
    }
}

void PlayerView::drawProgress(NVGcontext* vg)
{
    auto& player = MpvPlayer::instance();
    if (player.duration() <= 0 || queue.items[queue.index].live) {
        return;
    }

    float x = progress->getX();
    float y = progress->getY();
    float w = progress->getWidth();
    float h = progress->getHeight();
    float fraction = (float)std::min(1.0, std::max(0.0, player.position() / player.duration()));

    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, w, h, h / 2);
    nvgFillColor(vg, nvgRGBA(255, 255, 255, 70));
    nvgFill(vg);

    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, w * fraction, h, h / 2);
    nvgFillColor(vg, brls::Application::getTheme().getColor("brls/accent"));
    nvgFill(vg);
}

PlayerActivity::PlayerActivity(PlayQueue queue)
    : queue(std::move(queue))
{
}

brls::View* PlayerActivity::createContentView() { return new PlayerView(queue); }

}  // namespace chanswitch

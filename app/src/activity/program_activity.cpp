#include "activity/program_activity.hpp"

#include <ctime>

#include "ui/style.hpp"

using namespace brls::literals;

namespace channels_switch {
namespace {

std::string join(const std::vector<std::string>& items, const std::string& separator, size_t limit)
{
    std::string result;
    for (size_t i = 0; i < items.size() && i < limit; i++) {
        result += (i ? separator : "") + items[i];
    }
    return result;
}

}  // namespace

ProgramView::ProgramView(const channels::GuideChannelInfo& channel, const channels::Airing& airing,
                         std::function<void()> onWatchCallback)
    : onWatch(std::move(onWatchCallback))
{
    this->inflateFromXMLRes("xml/views/program.xml");

    image->setUrl(ImageCache::sized(airing.image, 720, 405));
    title->setText(style::displayTitle(airing));

    std::string line = airing.episode_title;
    std::string numbers = style::seasonEpisode(airing);
    if (!numbers.empty()) {
        line += (line.empty() ? "" : "   ") + numbers;
    }
    subtitle->setText(line);
    subtitle->setVisibility(line.empty() ? brls::Visibility::GONE : brls::Visibility::VISIBLE);

    std::time_t start = (std::time_t)airing.time;
    std::tm local{};
    localtime_r(&start, &local);
    char day[32];
    std::strftime(day, sizeof(day), "%A, %B", &local);
    when->setText(std::string(day) + " " + std::to_string(local.tm_mday) + "   " + style::clockTime(airing.time) + " - " +
                  style::clockTime(airing.ends_at()) + "   " + channel.number + " " + channel.name);

    summary->setText(airing.summary);

    std::vector<std::string> facts;
    if (!airing.genres.empty()) {
        facts.push_back(join(airing.genres, ", ", 4));
    }
    if (!airing.original_date.empty()) {
        facts.push_back("main/program/first_aired"_i18n + " " + style::longDate(airing.original_date));
    } else if (airing.release_year) {
        facts.push_back(std::to_string(*airing.release_year));
    }
    if (!airing.content_rating.empty()) {
        facts.push_back(airing.content_rating);
    }
    if (!airing.tags.empty()) {
        facts.push_back(join(airing.tags, ", ", 8));
    }
    std::string text = join(facts, "   |   ", facts.size());
    if (!airing.cast.empty()) {
        text += (text.empty() ? "" : "\n") + "main/program/cast"_i18n + " " + join(airing.cast, ", ", 6);
    }
    details->setText(text);

    bool onNow = airing.is_on_at((int64_t)std::time(nullptr));
    watch->setText(onNow ? "main/program/watch_now"_i18n : "main/program/watch_channel"_i18n);
    watch->registerClickAction([this](brls::View*) {
        auto callback = onWatch;
        // Close the details first, so that B in the player goes back to the guide. Do it on the
        // next frame: the view must not delete itself during its own action.
        brls::sync([callback]() {
            brls::Application::popActivity(brls::TransitionAnimation::NONE, [callback]() {
                if (callback) callback();
            });
        });
        return true;
    });
}

ProgramActivity::ProgramActivity(channels::GuideChannelInfo channel, channels::Airing airing,
                                 std::function<void()> onWatch)
    : channel(std::move(channel))
    , airing(std::move(airing))
    , onWatch(std::move(onWatch))
{
}

brls::View* ProgramActivity::createContentView()
{
    auto* frame = new brls::AppletFrame(new ProgramView(channel, airing, onWatch));
    frame->setHeaderVisibility(brls::Visibility::GONE);
    return frame;
}

}  // namespace channels_switch

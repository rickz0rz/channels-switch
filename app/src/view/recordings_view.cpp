#include "view/recordings_view.hpp"

#include <algorithm>
#include <unordered_map>

#include "activity/player_activity.hpp"
#include "app_config.hpp"
#include "ui/style.hpp"

using namespace brls::literals;

namespace channels_switch {
namespace {

constexpr size_t kMaxSummary = 260;
// Do not continue a recording that is this near to its end. Start it again.
constexpr double kResumeEndMarginSeconds = 60;

std::string shortSummary(const std::string& text)
{
    if (text.size() <= kMaxSummary) {
        return text;
    }
    size_t cut = text.rfind(' ', kMaxSummary);
    return text.substr(0, cut == std::string::npos ? kMaxSummary : cut) + "...";
}

std::vector<RecordedShow> makeShows(std::vector<channels::Show> shows, std::vector<channels::Episode> episodes)
{
    std::unordered_map<std::string, size_t> byId;
    std::vector<RecordedShow> result;
    for (auto& show : shows) {
        byId[show.id] = result.size();
        result.push_back({std::move(show), {}});
    }
    for (auto& episode : episodes) {
        if (episode.corrupted) {
            continue;
        }
        auto found = byId.find(episode.show_id);
        if (found != byId.end()) {
            result[found->second].episodes.push_back(std::move(episode));
        }
    }
    result.erase(std::remove_if(result.begin(), result.end(), [](const RecordedShow& s) { return s.episodes.empty(); }),
                 result.end());
    for (auto& show : result) {
        std::sort(show.episodes.begin(), show.episodes.end(), [](const channels::Episode& a, const channels::Episode& b) {
            return a.created_at_ms > b.created_at_ms;
        });
    }
    // The show with the newest recording comes first.
    std::stable_sort(result.begin(), result.end(), [](const RecordedShow& a, const RecordedShow& b) {
        return a.episodes.front().created_at_ms > b.episodes.front().created_at_ms;
    });
    return result;
}

PlayItem makeItem(const channels::Client& client, const channels::Episode& episode)
{
    PlayItem item;
    item.title = episode.title;
    std::string numbers = shortSeasonEpisode(episode);
    std::vector<std::string> parts;
    parts.push_back(episode.channel);
    if (!episode.episode_title.empty()) parts.push_back(episode.episode_title);
    if (!numbers.empty()) parts.push_back(numbers);
    parts.push_back(recordedDate(episode));
    for (size_t i = 0; i < parts.size(); i++) {
        if (!parts[i].empty()) item.subtitle += (item.subtitle.empty() ? "" : "      ") + parts[i];
    }
    item.url = client.recording_stream_url(episode.id);
    item.live = false;
    if (watchedFraction(episode) > 0 && episode.playback_time < episode.duration - kResumeEndMarginSeconds) {
        item.startSeconds = episode.playback_time;
    }
    item.image = episode.image_url.empty() ? episode.thumbnail_url : ImageCache::sized(episode.image_url, 480, 270);
    item.summary = episode.summary;
    item.commercials = episode.commercial_breaks();
    item.fileId = episode.id;
    return item;
}

}  // namespace

RecordingsView::RecordingsView()
{
    this->inflateFromXMLRes("xml/views/recordings.xml");

    list->onFocusChange = [this]() { updateHeader(); };
    list->onPlay = [this](size_t show, size_t episode, bool fromStart) { play(show, episode, fromStart); };

    this->registerAction("main/guide/refresh"_i18n, brls::BUTTON_Y, [this](brls::View*) {
        this->load();
        return true;
    });
    this->registerAction("main/guide/options"_i18n, brls::BUTTON_START, [this](brls::View*) {
        showOptions();
        return true;
    });

    load();
}

void RecordingsView::showMessage(const std::string& text)
{
    status->setText(text);
    status->setVisibility(brls::Visibility::VISIBLE);
}

void RecordingsView::load()
{
    auto client = channels_switch::client();
    if (!client) {
        showMessage("main/guide/no_server"_i18n);
        return;
    }
    if (list->getShows().empty()) {
        showMessage("main/recordings/loading"_i18n);
    }

    ASYNC_RETAIN
    brls::async([ASYNC_TOKEN, client]() {
        std::vector<RecordedShow> shows;
        std::string error;
        try {
            shows = makeShows(client->shows(), client->episodes());
        } catch (const std::exception& e) {
            error = e.what();
        }
        brls::sync([ASYNC_TOKEN, shows = std::move(shows), error]() mutable {
            ASYNC_RELEASE
            if (!error.empty()) {
                brls::Logger::error("Cannot get the recordings: {}", error);
                this->showMessage("main/recordings/error"_i18n + "\n" + error);
                return;
            }
            if (shows.empty()) {
                this->showMessage("main/recordings/empty"_i18n);
                return;
            }
            brls::Logger::info("Recordings: {} shows", shows.size());
            this->status->setVisibility(brls::Visibility::GONE);
            this->list->setShows(std::move(shows));

            auto stack = brls::Application::getActivitiesStack();
            if (!stack.empty() && stack.back() == this->getParentActivity()) {
                brls::Application::giveFocus(this->list);
            }
        });
    });
}

void RecordingsView::updateHeader()
{
    const auto& shows = list->getShows();
    if (shows.empty()) {
        return;
    }
    const auto& entry = shows[list->focusedShowIndex()];
    const channels::Episode* episode = list->focusedEpisode();
    chips->clearViews();

    if (episode == nullptr) {
        image->setUrl(ImageCache::sized(entry.show.image_url, 480, 360));
        title->setText(entry.show.name);
        std::string line = std::to_string(entry.episodes.size()) + " " + "main/recordings/episodes"_i18n;
        if (entry.show.number_unwatched > 0) {
            line += "   " + std::to_string(entry.show.number_unwatched) + " " + "main/recordings/unwatched"_i18n;
        }
        subtitle->setText(line);
        for (size_t i = 0; i < entry.show.genres.size() && i < 4; i++) {
            style::addChip(chips, entry.show.genres[i], style::chip(), style::text());
        }
        summary->setText(shortSummary(entry.show.summary));
        return;
    }

    image->setUrl(episode->image_url.empty() ? episode->thumbnail_url
                                             : ImageCache::sized(episode->image_url, 480, 270));
    title->setText(episode->episode_title.empty() ? episode->title : episode->episode_title);
    std::string line = episode->title;
    std::string numbers = shortSeasonEpisode(*episode);
    if (!numbers.empty()) line += "   " + numbers;
    line += "   " + "main/recordings/recorded"_i18n + " " + recordedDate(*episode) + "   " + episode->channel;
    subtitle->setText(line);

    for (const auto& tag : episode->tags) {
        bool isNew = tag == "New" || tag.find("Premiere") != std::string::npos;
        style::addChip(chips, tag, isNew ? style::chipNew() : style::chip(), style::text());
    }
    if (!episode->content_rating.empty()) {
        style::addChip(chips, episode->content_rating, style::chipRating(), style::textOnFocused());
    }
    summary->setText(shortSummary(episode->summary));
}

void RecordingsView::play(size_t showIndex, size_t episodeIndex, bool fromStart)
{
    auto client = channels_switch::client();
    const auto& shows = list->getShows();
    if (!client || showIndex >= shows.size()) {
        return;
    }
    // The queue has all episodes of the show, so up and down go to the next and previous episode.
    PlayQueue queue;
    queue.index = episodeIndex;
    for (const auto& episode : shows[showIndex].episodes) {
        queue.items.push_back(makeItem(*client, episode));
    }
    if (fromStart && episodeIndex < queue.items.size()) {
        queue.items[episodeIndex].startSeconds = 0;
    }
    // Show the new watch positions after the player closes. The save can end after this view
    // closes, so check that the view still exists.
    queue.onClose = [this, alive = std::weak_ptr<bool>(alive)]() {
        if (!alive.expired()) {
            this->load();
        }
    };
    brls::Application::pushActivity(new PlayerActivity(std::move(queue)), brls::TransitionAnimation::NONE);
}

void RecordingsView::showOptions()
{
    const channels::Episode* episode = list->focusedEpisode();
    if (!episode) {
        brls::Application::notify("main/recordings/select_episode"_i18n);
        return;
    }
    bool watched = episode->watched;
    std::string fileId = episode->id;
    std::vector<std::string> items = {watched ? "main/recordings/mark_unwatched"_i18n
                                              : "main/recordings/mark_watched"_i18n};
    auto* dropdown = new brls::Dropdown("main/guide/options"_i18n, items, [this, fileId, watched](int selected) {
        if (selected == 0) {
            setWatched(fileId, !watched);
        }
    });
    brls::Application::pushActivity(new brls::Activity(dropdown));
}

void RecordingsView::setWatched(const std::string& fileId, bool watched)
{
    auto client = channels_switch::client();
    if (!client) {
        return;
    }
    ASYNC_RETAIN
    brls::async([ASYNC_TOKEN, client, fileId, watched]() {
        std::string error;
        try {
            client->set_watched(fileId, watched);
            // "Not watched" also starts the recording again from the start.
            if (!watched) {
                client->set_playback_time(fileId, 0);
            }
        } catch (const std::exception& e) {
            error = e.what();
        }
        brls::sync([ASYNC_TOKEN, fileId, watched, error]() {
            ASYNC_RELEASE
            if (!error.empty()) {
                brls::Logger::error("Cannot change the watch state of recording {}: {}", fileId, error);
                brls::Application::notify("main/recordings/change_error"_i18n);
                return;
            }
            brls::Logger::info("Recording {}: {}", fileId, watched ? "watched" : "not watched");
            this->load();
        });
    });
}

brls::View* RecordingsActivity::createContentView()
{
    auto* frame = new brls::AppletFrame(new RecordingsView());
    frame->setHeaderVisibility(brls::Visibility::GONE);
    return frame;
}

}  // namespace channels_switch

#include "view/guide_view.hpp"

#include <algorithm>
#include <ctime>

#include "activity/player_activity.hpp"
#include "activity/program_activity.hpp"
#include "app_config.hpp"
#include "ui/style.hpp"
#include "view/recordings_view.hpp"
#include "view/about_view.hpp"
#include "view/server_view.hpp"

using namespace brls::literals;

namespace channels_switch {
namespace {

constexpr int64_t kStepSeconds = 30 * 60;
// The first request gets 4 hours. A request for later hours gets 4 more.
constexpr int kChunkSeconds = 4 * 60 * 60;
constexpr size_t kMaxSummary = 260;

std::string shortSummary(const std::string& text)
{
    if (text.size() <= kMaxSummary) {
        return text;
    }
    size_t cut = text.rfind(' ', kMaxSummary);
    return text.substr(0, cut == std::string::npos ? kMaxSummary : cut) + "...";
}

std::vector<GuideRow> makeRows(std::vector<channels::GuideChannel> guide)
{
    std::vector<GuideRow> rows;
    rows.reserve(guide.size());
    for (auto& entry : guide) {
        if (entry.channel.hidden) {
            continue;
        }
        std::sort(entry.airings.begin(), entry.airings.end(),
                  [](const channels::Airing& a, const channels::Airing& b) { return a.time < b.time; });
        rows.push_back({std::move(entry.channel), std::move(entry.airings)});
    }
    std::stable_sort(rows.begin(), rows.end(), [](const GuideRow& a, const GuideRow& b) {
        return channelNumberLess(a.channel.number, b.channel.number);
    });
    return rows;
}

// Makes the guide screen again with the new theme. Wait until the menus have closed: Borealis
// gives the focus back to the old screen when a menu closes.
void rebuildWithTheme(style::ThemeChoice choice, int tries = 0)
{
    auto stack = brls::Application::getActivitiesStack();
    if (stack.size() > 1 && tries < 600) {
        brls::sync([choice, tries]() { rebuildWithTheme(choice, tries + 1); });
        return;
    }
    if (stack.empty()) {
        return;
    }
    style::applyTheme(choice);
    brls::Activity* root = stack.front();
    brls::View* content = root->createContentView();
    // Move the focus to the new screen before the old screen is deleted. giveFocus() calls the
    // view that has the focus.
    brls::Application::giveFocus(content);
    root->setContentView(content);
    content->willAppear(true);
}

const std::vector<style::ThemeChoice> kThemes = {style::ThemeChoice::Purple, style::ThemeChoice::Dark,
                                                 style::ThemeChoice::Light, style::ThemeChoice::System};

// The theme menu. A new theme rebuilds the screens, because Borealis views keep the colors that
// they got when they were made.
void showThemes()
{
    std::vector<std::string> items;
    size_t current = 0;
    for (size_t i = 0; i < kThemes.size(); i++) {
        items.push_back(style::themeLabel(kThemes[i]));
        if (style::themeName(kThemes[i]) == style::themeName(style::themeFromName(channels_switch::config().theme))) {
            current = i;
        }
    }
    auto* dropdown = new brls::Dropdown(
        "main/theme/title"_i18n, items,
        [](int selected) {
            if (selected < 0 || selected >= (int)kThemes.size()) return;
            auto choice = kThemes[selected];
            if (style::themeName(choice) == channels_switch::config().theme) return;
            channels_switch::save_theme(style::themeName(choice));
            brls::Logger::info("Theme: {}", style::themeName(choice));
            brls::sync([choice]() { rebuildWithTheme(choice); });
        },
        (int)current);
    brls::Application::pushActivity(new brls::Activity(dropdown));
}

}  // namespace

PlayQueue makeLiveQueue(const std::vector<GuideRow>& rows, size_t index)
{
    PlayQueue queue;
    queue.index = index;
    auto client = channels_switch::client();
    for (const auto& row : rows) {
        PlayItem item;
        item.title = row.channel.number + "  " + row.channel.name;
        item.channelLabel = item.title;
        item.url = client ? client->channel_stream_url(row.channel.number) : "";
        item.live = true;
        item.logo = row.channel.image;
        item.airings = row.airings;
        queue.items.push_back(std::move(item));
    }
    return queue;
}

GuideView::GuideView()
{
    this->inflateFromXMLRes("xml/views/guide.xml");

    grid->onFocusChange = [this]() { updateHeader(); };
    grid->onWatch = [this](size_t row) { watch(row); };
    grid->onDetails = [this](size_t row, const channels::Airing& airing) { showDetails(row, airing); };
    grid->onNeedMore = [this](int64_t from) { loadMore(from); };

    this->registerAction("main/guide/refresh"_i18n, brls::BUTTON_Y, [this](brls::View*) {
        this->load();
        return true;
    });
    this->registerAction("main/recordings/title"_i18n, brls::BUTTON_BACK, [](brls::View*) {
        brls::Application::pushActivity(new RecordingsActivity(), brls::TransitionAnimation::NONE);
        return true;
    });
    this->registerAction("main/guide/options"_i18n, brls::BUTTON_START, [this](brls::View*) {
        showOptions();
        return true;
    });
    // B on the guide exits the app. The app asks first. This replaces the dialog of Borealis, which
    // has an "OK" button.
    this->registerAction("hints/exit"_i18n, brls::BUTTON_B, [](brls::View*) {
        auto* dialog = new brls::Dialog("hints/exit_hint"_i18n);
        dialog->addButton("hints/cancel"_i18n, []() {});
        dialog->addButton("hints/exit"_i18n, []() { brls::Application::quit(); });
        dialog->open();
        return true;
    });

    // A new server has other channels: load the guide again.
    serverChanged = channels_switch::server_changed()->subscribe([this]() {
        grid->setRows({}, 0, 0);
        this->load();
    });

    load();
}

GuideView::~GuideView() { channels_switch::server_changed()->unsubscribe(serverChanged); }

void GuideView::showOptions()
{
    const auto& config = channels_switch::config();
    std::string server = "main/guide/change_server"_i18n;
    if (!config.server_url.empty()) {
        server += ": " + (config.server_name.empty() ? config.server_url : config.server_name);
    }
    std::string theme = "main/theme/title"_i18n + ": " + style::themeLabel(style::themeFromName(config.theme));
    std::vector<std::string> items = {server, theme, "main/guide/about"_i18n, "main/guide/exit"_i18n};
    auto* dropdown = new brls::Dropdown("main/guide/options"_i18n, items, [](int selected) {
        // Open the next screen after this menu closes.
        if (selected == 0) {
            brls::sync([]() { brls::Application::pushActivity(new ServerActivity(false)); });
        } else if (selected == 1) {
            brls::sync([]() { showThemes(); });
        } else if (selected == 2) {
            brls::sync([]() { brls::Application::pushActivity(new AboutActivity()); });
        } else if (selected == 3) {
            brls::Application::quit();
        }
    });
    brls::Application::pushActivity(new brls::Activity(dropdown));
}

void GuideView::showMessage(const std::string& text)
{
    status->setText(text);
    status->setVisibility(brls::Visibility::VISIBLE);
}

void GuideView::load()
{
    auto client = channels_switch::client();
    if (!client) {
        showMessage("main/guide/no_server"_i18n);
        return;
    }
    if (grid->getRows().empty()) {
        showMessage("main/guide/loading"_i18n);
    }

    int64_t start = (int64_t)std::time(nullptr);
    start -= start % kStepSeconds;

    ASYNC_RETAIN
    brls::async([ASYNC_TOKEN, client, start]() {
        std::vector<GuideRow> rows;
        std::string error;
        try {
            rows = makeRows(client->guide(start, kChunkSeconds));
        } catch (const std::exception& e) {
            error = e.what();
        }
        brls::sync([ASYNC_TOKEN, rows = std::move(rows), error, start]() mutable {
            ASYNC_RELEASE
            if (!error.empty()) {
                brls::Logger::error("Cannot get the guide: {}", error);
                this->showMessage("main/guide/error"_i18n + "\n" + error);
                return;
            }
            if (rows.empty()) {
                this->showMessage("main/guide/empty"_i18n);
                return;
            }
            brls::Logger::info("Guide: {} channels", rows.size());
            this->loadJobs();
            this->status->setVisibility(brls::Visibility::GONE);
            this->loadingMore = false;
            this->grid->setRows(std::move(rows), start, start + kChunkSeconds);

            // Give the focus to the grid only when this screen is on top. The player can be open.
            auto stack = brls::Application::getActivitiesStack();
            if (!stack.empty() && stack.back() == this->getParentActivity()) {
                brls::Application::giveFocus(this->grid);
            }
        });
    });
}

void GuideView::loadMore(int64_t from)
{
    auto client = channels_switch::client();
    if (!client || loadingMore) {
        return;
    }
    loadingMore = true;
    ASYNC_RETAIN
    brls::async([ASYNC_TOKEN, client, from]() {
        std::vector<channels::GuideChannel> more;
        try {
            more = client->guide(from, kChunkSeconds);
        } catch (const std::exception& e) {
            brls::Logger::warning("Cannot get more of the guide: {}", e.what());
        }
        brls::sync([ASYNC_TOKEN, more = std::move(more), from]() {
            ASYNC_RELEASE
            this->loadingMore = false;
            if (!more.empty()) {
                this->grid->addAirings(more, from + kChunkSeconds);
            }
        });
    });
}

void GuideView::loadJobs()
{
    auto client = channels_switch::client();
    if (!client) {
        return;
    }
    ASYNC_RETAIN
    brls::async([ASYNC_TOKEN, client]() {
        std::vector<channels::RecordingJob> result;
        std::string error;
        try {
            result = client->recording_jobs();
        } catch (const std::exception& e) {
            error = e.what();
        }
        brls::sync([ASYNC_TOKEN, result = std::move(result), error]() mutable {
            ASYNC_RELEASE
            if (!error.empty()) {
                // The guide works without the marks.
                brls::Logger::warning("Cannot get the recording jobs: {}", error);
                return;
            }
            brls::Logger::info("Recording jobs: {}", result.size());
            this->jobs = std::move(result);
            this->grid->setJobs(this->jobs);
            this->updateHeader();
        });
    });
}

const channels::RecordingJob* GuideView::jobFor(const channels::Airing& airing) const
{
    for (const auto& job : jobs) {
        if (job.records(airing)) {
            return &job;
        }
    }
    return nullptr;
}

void GuideView::updateHeader()
{
    const auto& rows = grid->getRows();
    if (rows.empty()) {
        return;
    }
    size_t row = grid->focusedRowIndex();
    const auto& channel = rows[row].channel;
    const channels::Airing* airing = grid->focusedAiring();
    if (airing == nullptr) {
        airing = grid->airingOnNow(row);
    }

    chips->clearViews();
    if (airing == nullptr) {
        image->setUrl("");
        title->setText(channel.name);
        subtitle->setText(channel.number);
        summary->setText("");
        return;
    }

    image->setUrl(ImageCache::sized(airing->image, 480, 270));
    title->setText(style::displayTitle(*airing));

    std::string line = airing->episode_title;
    std::string numbers = style::seasonEpisode(*airing);
    if (!numbers.empty()) {
        line += (line.empty() ? "" : "   ") + numbers;
    }
    if (line.empty() && airing->release_year &&
        airing->title.find(std::to_string(*airing->release_year)) == std::string::npos) {
        line = std::to_string(*airing->release_year);
    }
    std::string when = style::clockTime(airing->time) + " - " + style::clockTime(airing->ends_at()) + "   " +
                       channel.number + " " + channel.name;
    subtitle->setText(line.empty() ? when : line + "      " + when);

    if (const auto* job = jobFor(*airing)) {
        style::addChip(chips, job->skipped ? "main/program/chip_skipped"_i18n : "main/program/chip_record"_i18n,
                       style::recording(), style::textOnAccent());
    }
    for (const auto& tag : airing->tags) {
        bool isNew = tag == "New" || tag.find("Premiere") != std::string::npos;
        style::addChip(chips, tag, isNew ? style::chipNew() : style::chip(), style::text());
    }
    if (!airing->content_rating.empty()) {
        style::addChip(chips, airing->content_rating, style::chipRating(), style::textOnFocused());
    }
    summary->setText(shortSummary(airing->summary));
}

void GuideView::watch(size_t row)
{
    const auto& rows = grid->getRows();
    if (row >= rows.size() || !channels_switch::client()) {
        return;
    }
    brls::Application::pushActivity(new PlayerActivity(makeLiveQueue(rows, row)), brls::TransitionAnimation::NONE);
}

void GuideView::showDetails(size_t row, const channels::Airing& airing)
{
    const auto& rows = grid->getRows();
    if (row >= rows.size()) {
        return;
    }
    auto onWatch = [this, row]() { this->watch(row); };
    const channels::RecordingJob* job = jobFor(airing);
    std::optional<channels::RecordingJob> current = job ? std::optional<channels::RecordingJob>(*job) : std::nullopt;
    auto onJobsChanged = [this]() { this->loadJobs(); };
    brls::Application::pushActivity(new ProgramActivity(rows[row].channel, airing, current, onWatch, onJobsChanged));
}

}  // namespace channels_switch

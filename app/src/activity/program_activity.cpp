#include "activity/program_activity.hpp"

#include <ctime>

#include "app_config.hpp"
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

ProgramView::ProgramView(const channels::GuideChannelInfo& channel, const channels::Airing& airingValue,
                         std::optional<channels::RecordingJob> jobValue, std::function<void()> onWatchCallback,
                         std::function<void()> onJobsChangedCallback)
    : airing(airingValue)
    , job(std::move(jobValue))
    , onWatch(std::move(onWatchCallback))
    , onJobsChanged(std::move(onJobsChangedCallback))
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

    record->registerClickAction([this](brls::View*) {
        onRecordPressed();
        return true;
    });
    updateRecordState();
}

void ProgramView::updateRecordState()
{
    int64_t t = (int64_t)std::time(nullptr);
    bool ended = airing.ends_at() <= t;
    bool started = airing.time <= t;

    std::string state;
    if (job) {
        if (job->skipped) {
            state = "main/program/state_skipped"_i18n;
        } else if (started) {
            state = "main/program/state_recording"_i18n;
        } else if (!job->rule_id.empty()) {
            state = "main/program/state_pass"_i18n;
        } else {
            state = "main/program/state_scheduled"_i18n;
        }
    }
    recordState->setText(state);
    recordState->setVisibility(state.empty() ? brls::Visibility::GONE : brls::Visibility::VISIBLE);

    std::string label;
    if (busy) {
        label = "main/program/wait"_i18n;
    } else if (!job) {
        label = "main/program/record"_i18n;
    } else if (!job->rule_id.empty()) {
        // For a job of a pass, skip the airing. The web UI also does this. A delete can affect the pass.
        label = job->skipped ? "main/program/record"_i18n : "main/program/skip"_i18n;
    } else {
        label = started ? "main/program/stop"_i18n : "main/program/cancel"_i18n;
    }
    record->setText(label);
    // A program that has ended cannot be recorded or changed.
    record->setVisibility(ended ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
}

void ProgramView::onRecordPressed()
{
    auto client = channels_switch::client();
    if (busy || !client) {
        return;
    }
    if (!job) {
        channels::Airing value = airing;
        changeJob([client, value]() { return std::optional<channels::RecordingJob>(client->schedule_recording(value)); },
                  "main/program/scheduled"_i18n);
        return;
    }
    std::string id = job->id;
    if (!job->rule_id.empty()) {
        bool skip = !job->skipped;
        changeJob([client, id, skip]() { return std::optional<channels::RecordingJob>(client->set_job_skipped(id, skip)); },
                  skip ? "main/program/skipped"_i18n : "main/program/scheduled"_i18n);
        return;
    }
    auto cancel = [this, client, id]() {
        changeJob(
            [client, id]() {
                client->cancel_recording(id);
                return std::optional<channels::RecordingJob>();
            },
            "main/program/cancelled"_i18n);
    };
    if (airing.time > (int64_t)std::time(nullptr)) {
        cancel();
        return;
    }
    // The recording has started. Ask first.
    auto* dialog = new brls::Dialog(brls::getStr("main/program/confirm_stop", style::displayTitle(airing)));
    dialog->addButton("main/recordings/cancel"_i18n, []() {});
    dialog->addButton("main/program/stop"_i18n, cancel);
    dialog->open();
}

void ProgramView::changeJob(std::function<std::optional<channels::RecordingJob>()> change, std::string doneText)
{
    busy = true;
    updateRecordState();
    ASYNC_RETAIN
    brls::async([ASYNC_TOKEN, change, doneText]() {
        std::optional<channels::RecordingJob> result;
        std::string error;
        try {
            result = change();
        } catch (const std::exception& e) {
            error = e.what();
        }
        brls::sync([ASYNC_TOKEN, result, error, doneText]() mutable {
            ASYNC_RELEASE
            this->busy = false;
            if (!error.empty()) {
                brls::Logger::error("Cannot change the recording of \"{}\": {}", this->airing.title, error);
                brls::Application::notify("main/recordings/change_error"_i18n);
            } else {
                // The response to a new job can have an empty Airing. Keep the airing of the guide.
                if (result && !result->airing) {
                    result->airing = this->airing;
                }
                this->job = result;
                brls::Logger::info("Recording of \"{}\": {}", this->airing.title,
                                   result ? (result->skipped ? "skipped" : "job " + result->id) : "cancelled");
                brls::Application::notify(doneText);
                if (this->onJobsChanged) {
                    this->onJobsChanged();
                }
            }
            this->updateRecordState();
        });
    });
}

ProgramActivity::ProgramActivity(channels::GuideChannelInfo channel, channels::Airing airing,
                                 std::optional<channels::RecordingJob> job, std::function<void()> onWatch,
                                 std::function<void()> onJobsChanged)
    : channel(std::move(channel))
    , airing(std::move(airing))
    , job(std::move(job))
    , onWatch(std::move(onWatch))
    , onJobsChanged(std::move(onJobsChanged))
{
}

brls::View* ProgramActivity::createContentView()
{
    auto* frame = new brls::AppletFrame(new ProgramView(channel, airing, job, onWatch, onJobsChanged));
    frame->setHeaderVisibility(brls::Visibility::GONE);
    return frame;
}

}  // namespace channels_switch

#include "view/channels_view.hpp"

#include <algorithm>
#include <ctime>
#include <unordered_map>

#include "activity/player_activity.hpp"
#include "app_config.hpp"

using namespace brls::literals;

bool channelNumberLess(const std::string& a, const std::string& b)
{
    // Read each part as a number: "4.10" comes after "4.9". A part that is not a number counts as 0.
    size_t i = 0, j = 0;
    while (i < a.size() || j < b.size()) {
        long x = std::strtol(a.c_str() + i, nullptr, 10);
        long y = std::strtol(b.c_str() + j, nullptr, 10);
        if (x != y) {
            return x < y;
        }
        i = a.find('.', i);
        j = b.find('.', j);
        if (i == std::string::npos || j == std::string::npos) {
            return i == std::string::npos && j != std::string::npos;
        }
        i++;
        j++;
    }
    return false;
}

// CELL

ChannelCell::ChannelCell() { this->inflateFromXMLRes("xml/cells/channel_cell.xml"); }

ChannelCell* ChannelCell::create() { return new ChannelCell(); }

// DATA SOURCE

ChannelDataSource::ChannelDataSource(std::vector<ChannelRow> rows)
    : rows(std::move(rows))
{
}

int ChannelDataSource::numberOfRows(brls::RecyclerFrame* recycler, int section) { return (int)rows.size(); }

brls::RecyclerCell* ChannelDataSource::cellForRow(brls::RecyclerFrame* recycler, brls::IndexPath index)
{
    auto* cell = (ChannelCell*)recycler->dequeueReusableCell("Channel");
    const auto& row = rows[index.row];
    cell->number->setText(row.number);
    cell->name->setText(row.name);
    cell->nowPlaying->setText(row.now_playing);
    return cell;
}

void ChannelDataSource::didSelectRowAt(brls::RecyclerFrame* recycler, brls::IndexPath index)
{
    auto client = chanswitch::client();
    if (!client) {
        return;
    }
    // All channels go into the queue, so that up and down in the player change the channel.
    chanswitch::PlayQueue queue;
    queue.index = (size_t)index.row;
    for (const auto& row : rows) {
        chanswitch::PlayItem item;
        item.title = row.number + "  " + row.name;
        item.subtitle = row.now_playing;
        item.url = client->channel_stream_url(row.number);
        item.live = true;
        queue.items.push_back(std::move(item));
    }
    brls::Application::pushActivity(new chanswitch::PlayerActivity(std::move(queue)), brls::TransitionAnimation::NONE);
}

// VIEW

ChannelsView::ChannelsView()
{
    this->inflateFromXMLRes("xml/views/channels.xml");
    recycler->estimatedRowHeight = 70;
    recycler->registerCell("Channel", []() { return ChannelCell::create(); });

    this->registerAction("main/channels/refresh"_i18n, brls::BUTTON_Y, [this](brls::View*) {
        this->load();
        return true;
    });

    load();
}

brls::View* ChannelsView::create() { return new ChannelsView(); }

void ChannelsView::load()
{
    auto client = chanswitch::client();
    if (!client) {
        showMessage("main/channels/no_server"_i18n + "\n" + chanswitch::config().config_path);
        return;
    }

    showMessage("main/channels/loading"_i18n);

    ASYNC_RETAIN
    brls::async([ASYNC_TOKEN, client]() {
        std::vector<ChannelRow> rows;
        std::string error;

        try {
            auto list = client->channels();
            brls::Logger::debug("Got {} channels", list.size());

            // The guide is optional. Without it, the list shows no program names.
            std::unordered_map<std::string, std::string> nowPlaying;
            try {
                auto now = (int64_t)std::time(nullptr);
                for (const auto& entry : client->guide_now()) {
                    for (const auto& airing : entry.airings) {
                        if (airing.is_on_at(now)) {
                            nowPlaying[entry.channel.number] = airing.title;
                            break;
                        }
                    }
                }
                brls::Logger::debug("Got the guide: {} airings on now", nowPlaying.size());
            } catch (const std::exception& guideError) {
                brls::Logger::warning("Cannot get the guide: {}", guideError.what());
            }

            for (const auto& channel : list) {
                if (channel.hidden) {
                    continue;
                }
                auto it = nowPlaying.find(channel.number);
                rows.push_back({channel.number, channel.name, it == nowPlaying.end() ? "" : it->second});
            }
            std::sort(rows.begin(), rows.end(),
                      [](const ChannelRow& a, const ChannelRow& b) { return channelNumberLess(a.number, b.number); });
        } catch (const std::exception& e) {
            error = e.what();
        }

        brls::Logger::debug("Channel load done: {} rows, error: {}", rows.size(), error.empty() ? "none" : error);
        brls::sync([ASYNC_TOKEN, rows = std::move(rows), error]() mutable {
            ASYNC_RELEASE
            if (!error.empty()) {
                brls::Logger::error("Cannot get the channels: {}", error);
                this->showMessage("main/channels/error"_i18n + "\n" + error);
            } else if (rows.empty()) {
                this->showMessage("main/channels/empty"_i18n);
            } else {
                this->showRows(std::move(rows));
            }
        });
    });
}

void ChannelsView::showRows(std::vector<ChannelRow> rows)
{
    brls::Logger::info("Showing {} channels", rows.size());
    status->setVisibility(brls::Visibility::GONE);
    recycler->setVisibility(brls::Visibility::VISIBLE);
    recycler->setDataSource(new ChannelDataSource(std::move(rows)));
    // Move the focus only when this screen is on top. A refresh can end while the player is open.
    auto stack = brls::Application::getActivitiesStack();
    if (!stack.empty() && stack.back() == this->getParentActivity()) {
        brls::Application::giveFocus(recycler);
    }
}

void ChannelsView::showMessage(const std::string& text)
{
    status->setText(text);
    status->setVisibility(brls::Visibility::VISIBLE);
    recycler->setVisibility(brls::Visibility::GONE);
}

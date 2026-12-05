// The list of live TV channels, with the program that is on now.

#pragma once

#include <borealis.hpp>
#include <string>
#include <vector>

struct ChannelRow {
    std::string number;
    std::string name;
    std::string now_playing;
};

class ChannelCell : public brls::RecyclerCell {
public:
    ChannelCell();
    static ChannelCell* create();

    BRLS_BIND(brls::Label, number, "channel/number");
    BRLS_BIND(brls::Label, name, "channel/name");
    BRLS_BIND(brls::Label, nowPlaying, "channel/now_playing");
};

class ChannelDataSource : public brls::RecyclerDataSource {
public:
    explicit ChannelDataSource(std::vector<ChannelRow> rows);

    int numberOfSections(brls::RecyclerFrame* recycler) override { return 1; }
    int numberOfRows(brls::RecyclerFrame* recycler, int section) override;
    brls::RecyclerCell* cellForRow(brls::RecyclerFrame* recycler, brls::IndexPath index) override;
    void didSelectRowAt(brls::RecyclerFrame* recycler, brls::IndexPath index) override;

private:
    std::vector<ChannelRow> rows;
};

class ChannelsView : public brls::Box {
public:
    ChannelsView();
    static brls::View* create();

private:
    // Gets the channels and the guide on a background thread, then shows them.
    void load();
    void showRows(std::vector<ChannelRow> rows);
    void showMessage(const std::string& text);

    BRLS_BIND(brls::RecyclerFrame, recycler, "channels/recycler");
    BRLS_BIND(brls::Label, status, "channels/status");
};

// Compares guide numbers such as "4.1" and "4.10" by their numeric parts.
bool channelNumberLess(const std::string& a, const std::string& b);

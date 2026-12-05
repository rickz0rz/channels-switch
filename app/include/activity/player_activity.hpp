// The full-screen player, with an on-screen display (OSD) for the title and the progress.

#pragma once

#include <borealis.hpp>
#include <string>
#include <vector>

#include "player/mpv_player.hpp"

namespace chanswitch {

struct PlayItem {
    std::string title;     // For example "2.1 WAAA".
    std::string subtitle;  // For example the program that is on now.
    std::string url;
    bool live = false;
    double startSeconds = 0;  // The resume position of a recording.
};

// The items that the player can change between. For live TV, these are the channels, and the
// up and down buttons select the previous and next channel.
struct PlayQueue {
    std::vector<PlayItem> items;
    size_t index = 0;
};

class PlayerView : public brls::Box {
public:
    explicit PlayerView(PlayQueue queue);
    ~PlayerView() override;

    void draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
              brls::FrameContext* ctx) override;

private:
    void play(size_t index);
    void changeItem(int delta);
    void showOsd();
    void close();
    void updateLabels();
    void drawProgress(NVGcontext* vg);

    PlayQueue queue;
    brls::Time osdHideTime = 0;
    brls::Event<PlayerEvent>::Subscription playerSubscription;

    BRLS_BIND(brls::Box, osdTop, "player/osd_top");
    BRLS_BIND(brls::Box, osdBottom, "player/osd_bottom");
    BRLS_BIND(brls::Box, progress, "player/progress");
    BRLS_BIND(brls::Label, title, "player/title");
    BRLS_BIND(brls::Label, subtitle, "player/subtitle");
    BRLS_BIND(brls::Label, status, "player/status");
    BRLS_BIND(brls::Label, position, "player/position");
    BRLS_BIND(brls::Label, duration, "player/duration");
};

class PlayerActivity : public brls::Activity {
public:
    explicit PlayerActivity(PlayQueue queue);
    brls::View* createContentView() override;

private:
    PlayQueue queue;
};

}  // namespace chanswitch

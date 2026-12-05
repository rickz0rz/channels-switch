// The guide screen: details of the focused program at the top, and the guide grid below.

#pragma once

#include <borealis.hpp>

#include "ui/image_cache.hpp"
#include "view/guide_grid.hpp"

namespace chanswitch {

class GuideView : public brls::Box {
public:
    GuideView();
    static brls::View* create() { return new GuideView(); }

private:
    // Gets the guide on a background thread, then shows it.
    void load();
    void loadMore(int64_t from);
    void showMessage(const std::string& text);
    void updateHeader();
    void watch(size_t row);
    void showDetails(size_t row, const channels::Airing& airing);
    void addChip(const std::string& text, NVGcolor background, NVGcolor textColor);

    bool loadingMore = false;

    BRLS_BIND(RemoteImage, image, "guide/image");
    BRLS_BIND(brls::Label, title, "guide/title");
    BRLS_BIND(brls::Label, subtitle, "guide/subtitle");
    BRLS_BIND(brls::Box, chips, "guide/chips");
    BRLS_BIND(brls::Label, summary, "guide/summary");
    BRLS_BIND(brls::Label, status, "guide/status");
    BRLS_BIND(GuideGrid, grid, "guide/grid");
};

// Makes the play queue for live TV: all channels of the guide, so up and down change the channel.
struct PlayQueue;
PlayQueue makeLiveQueue(const std::vector<GuideRow>& rows, size_t index);

}  // namespace chanswitch

// The details of one program of the guide, with a button to watch its channel.

#pragma once

#include <borealis.hpp>
#include <functional>

#include "channels/models.hpp"
#include "ui/image_cache.hpp"

namespace channels_switch {

class ProgramView : public brls::Box {
public:
    ProgramView(const channels::GuideChannelInfo& channel, const channels::Airing& airing,
                std::function<void()> onWatch);

private:
    std::function<void()> onWatch;

    BRLS_BIND(RemoteImage, image, "program/image");
    BRLS_BIND(brls::Label, title, "program/title");
    BRLS_BIND(brls::Label, subtitle, "program/subtitle");
    BRLS_BIND(brls::Label, when, "program/when");
    BRLS_BIND(brls::Label, summary, "program/summary");
    BRLS_BIND(brls::Label, details, "program/details");
    BRLS_BIND(brls::Button, watch, "program/watch");
};

class ProgramActivity : public brls::Activity {
public:
    ProgramActivity(channels::GuideChannelInfo channel, channels::Airing airing, std::function<void()> onWatch);
    brls::View* createContentView() override;

private:
    channels::GuideChannelInfo channel;
    channels::Airing airing;
    std::function<void()> onWatch;
};

}  // namespace channels_switch

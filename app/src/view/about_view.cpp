#include "view/about_view.hpp"

#include "app_config.hpp"
#include "ui/style.hpp"

using namespace brls::literals;

namespace channels_switch {
namespace {

constexpr const char* kProjectUrl = "github.com/rickz0rz/channels-switch";

brls::Label* addLabel(brls::Box* box, const std::string& text, float size, NVGcolor color, float marginTop)
{
    auto* label = new brls::Label();
    label->setText(text);
    label->setFontSize(size);
    label->setTextColor(color);
    label->setMarginTop(marginTop);
    box->addView(label);
    return label;
}

}  // namespace

brls::View* AboutActivity::createContentView()
{
    auto* box = new brls::Box(brls::Axis::COLUMN);
    box->setPadding(40, 80, 30, 80);
    box->setGrow(1);
    // The frame needs a focusable view for its Back action.
    box->setFocusable(true);
    box->setHideHighlight(true);

    addLabel(box, "main/title"_i18n, 32, style::text(), 0);
    addLabel(box, brls::getStr("main/about/version", APP_VERSION), 20, style::secondaryText(), 8);

    addLabel(box, "main/about/unofficial"_i18n, 20, style::text(), 32);

    addLabel(box, "main/about/project"_i18n, 20, style::secondaryText(), 32);
    addLabel(box, kProjectUrl, 24, style::text(), 6);

    const auto& config = channels_switch::config();
    std::string server = config.server_url.empty() ? "main/about/no_server"_i18n
                         : config.server_name.empty() ? config.server_url
                                                      : config.server_name + "   " + config.server_url;
    addLabel(box, "main/about/server"_i18n, 20, style::secondaryText(), 32);
    addLabel(box, server, 24, style::text(), 6);

    addLabel(box, "main/about/libraries"_i18n, 18, style::secondaryText(), 40);

    auto* frame = new brls::AppletFrame(box);
    frame->setHeaderVisibility(brls::Visibility::GONE);
    return frame;
}

}  // namespace channels_switch

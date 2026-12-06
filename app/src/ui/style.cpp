#include "ui/style.hpp"

#include <cstdio>
#include <ctime>

namespace channels_switch::style {

void applyTheme()
{
    auto& theme = brls::Theme::getDarkTheme();
    theme.addColor("brls/background", background());
    theme.addColor("brls/clear", background());
    theme.addColor("brls/accent", progress());
    theme.addColor("brls/highlight/color1", nvgRGB(160, 100, 255));
    theme.addColor("brls/highlight/color2", nvgRGB(222, 208, 250));
    theme.addColor("brls/click_pulse", nvgRGBA(160, 100, 255, 38));
    theme.addColor("brls/button/primary_enabled_background", channelCell());
    theme.addColor("brls/button/primary_enabled_text", text());
    theme.addColor("brls/button/highlight_enabled_text", channelCellFocused());
    theme.addColor("brls/applet_frame/separator", nvgRGB(70, 55, 100));
    theme.addColor("brls/list/listItem_value_color", channelCellFocused());
    theme.addColor("channels-switch/secondary_text", secondaryText());
    theme.addColor("channels-switch/recording", recording());
}

static std::string formatLocal(int64_t unixSeconds, const char* format)
{
    std::time_t t = (std::time_t)unixSeconds;
    std::tm local{};
    localtime_r(&t, &local);
    char text[32];
    std::strftime(text, sizeof(text), format, &local);
    std::string result = text;
    // strftime has no portable flag for an hour without a leading zero.
    if (result.size() > 1 && result[0] == '0') {
        result.erase(0, 1);
    }
    return result;
}

std::string clockTime(int64_t unixSeconds) { return formatLocal(unixSeconds, "%I:%M %p"); }

std::string shortClockTime(int64_t unixSeconds) { return formatLocal(unixSeconds, "%I:%M"); }

std::string seasonEpisode(const channels::Airing& airing)
{
    if (airing.season_number && airing.episode_number) {
        return "Season " + std::to_string(*airing.season_number) + ", Episode " +
               std::to_string(*airing.episode_number);
    }
    if (airing.episode_number) {
        return "Episode " + std::to_string(*airing.episode_number);
    }
    return "";
}

std::string longDate(const std::string& isoDate)
{
    static const char* months[] = {"January", "February", "March",     "April",   "May",      "June",
                                   "July",    "August",   "September", "October", "November", "December"};
    int year = 0, month = 0, day = 0;
    if (std::sscanf(isoDate.c_str(), "%d-%d-%d", &year, &month, &day) != 3 || month < 1 || month > 12) {
        return isoDate;
    }
    return std::string(months[month - 1]) + " " + std::to_string(day) + ", " + std::to_string(year);
}

std::string displayTitle(const channels::Airing& airing)
{
    if (!airing.title.empty()) {
        return airing.title;
    }
    return airing.event_title;
}

void drawFittedText(NVGcontext* vg, float x, float y, float maxWidth, const std::string& text)
{
    if (text.empty() || maxWidth <= 0) {
        return;
    }
    float bounds[4];
    if (nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, bounds) <= maxWidth) {
        nvgText(vg, x, y, text.c_str(), nullptr);
        return;
    }

    const std::string ellipsis = "...";
    float ellipsisWidth = nvgTextBounds(vg, 0, 0, ellipsis.c_str(), nullptr, bounds);
    float room = maxWidth - ellipsisWidth;
    if (room <= 0) {
        return;
    }

    // Find the last glyph that fits. The glyph positions keep UTF-8 sequences whole.
    static NVGglyphPosition glyphs[256];
    int count = nvgTextGlyphPositions(vg, 0, 0, text.c_str(), nullptr, glyphs, 256);
    size_t cut = 0;
    for (int i = 0; i < count; i++) {
        if (glyphs[i].maxx > room) {
            break;
        }
        cut = (size_t)(glyphs[i].str - text.c_str()) + 1;
        // Include the rest of a multi-byte character.
        while (cut < text.size() && ((unsigned char)text[cut] & 0xC0) == 0x80) {
            cut++;
        }
    }
    std::string shown = text.substr(0, cut);
    while (!shown.empty() && shown.back() == ' ') {
        shown.pop_back();
    }
    shown += ellipsis;
    nvgText(vg, x, y, shown.c_str(), nullptr);
}

void addChip(brls::Box* box, const std::string& text, NVGcolor background, NVGcolor textColor)
{
    auto* chip = new brls::Box(brls::Axis::ROW);
    chip->setBackgroundColor(background);
    chip->setCornerRadius(4);
    chip->setPadding(3, 10, 3, 10);
    chip->setMarginRight(10);
    auto* label = new brls::Label();
    label->setFontSize(16);
    label->setTextColor(textColor);
    label->setText(text);
    label->setSingleLine(true);
    chip->addView(label);
    box->addView(chip);
}

}  // namespace channels_switch::style

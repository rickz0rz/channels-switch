// Colors, sizes and text helpers that the guide and the player share.

#pragma once

#include <borealis.hpp>
#include <cstdint>
#include <string>

#include "channels/models.hpp"

namespace channels_switch::style {

// The colors of one theme.
struct Palette {
    NVGcolor background;
    NVGcolor channelCell;
    NVGcolor channelCellFocused;
    NVGcolor programNow;
    NVGcolor programLater;
    NVGcolor programFocused;
    NVGcolor accent;          // Progress bars, badges and the focus highlight.
    NVGcolor recording;       // The mark of an airing that the server records.
    NVGcolor text;
    NVGcolor textOnFocused;   // Text on a focused cell.
    NVGcolor secondaryText;
    NVGcolor secondaryTextOnFocused;
    NVGcolor textOnAccent;    // Text on the accent and recording colors.
    NVGcolor chip;
    NVGcolor chipNew;
    NVGcolor chipRating;
    NVGcolor separator;
    NVGcolor primaryButton;
    NVGcolor primaryButtonText;
    bool light;               // Borealis uses its light theme for dialogs and menus.
};

enum class ThemeChoice { Purple, Dark, Light, System };

// The palette in use.
const Palette& palette();

inline NVGcolor background() { return palette().background; }
inline NVGcolor channelCell() { return palette().channelCell; }
inline NVGcolor channelCellFocused() { return palette().channelCellFocused; }
inline NVGcolor programNow() { return palette().programNow; }
inline NVGcolor programLater() { return palette().programLater; }
inline NVGcolor programFocused() { return palette().programFocused; }
inline NVGcolor progress() { return palette().accent; }
inline NVGcolor recording() { return palette().recording; }
inline NVGcolor text() { return palette().text; }
inline NVGcolor textOnFocused() { return palette().textOnFocused; }
inline NVGcolor secondaryText() { return palette().secondaryText; }
inline NVGcolor secondaryTextOnFocused() { return palette().secondaryTextOnFocused; }
inline NVGcolor textOnAccent() { return palette().textOnAccent; }
inline NVGcolor chip() { return palette().chip; }
inline NVGcolor chipNew() { return palette().chipNew; }
inline NVGcolor chipRating() { return palette().chipRating; }
// The player draws on the video, so its colors do not change with the theme.
inline NVGcolor osdText() { return nvgRGB(255, 255, 255); }

// "purple", "dark", "light" or "system". An unknown name gives Purple.
ThemeChoice themeFromName(const std::string& name);
std::string themeName(ThemeChoice choice);
// The text for the menu, for example "Purple".
std::string themeLabel(ThemeChoice choice);

// Uses the palette of the theme, and sets the Borealis theme to match. For System, the palette
// is Dark or Light from the system setting that Borealis read at start.
void applyTheme(ThemeChoice choice);

// "8:30 PM". Local time.
std::string clockTime(int64_t unixSeconds);
// "8:30". Local time, without AM or PM.
std::string shortClockTime(int64_t unixSeconds);
// "Season 5, Episode 1", "Episode 4" or "".
std::string seasonEpisode(const channels::Airing& airing);
// "May 13, 2024" from "2024-05-13". Returns the text unchanged when it has another format.
std::string longDate(const std::string& isoDate);
// The title, or the event title for sports when the title is empty.
std::string displayTitle(const channels::Airing& airing);

// Selects the form of a text for a count. For a count of 1, the key is "<key>_one".
// For other counts, the key is unchanged. Give the result to brls::getStr with the count.
inline std::string countKey(const std::string& key, size_t count) { return count == 1 ? key + "_one" : key; }

// Makes the frame of a full screen: no header, and the background of the theme. Borealis draws the
// screen below while a new screen fades in. Without a background, the text of the new screen shows
// on top of the old screen until the fade ends.
brls::AppletFrame* screenFrame(brls::View* content);

// Adds a small rounded label ("chip") with the text to the box.
void addChip(brls::Box* box, const std::string& text, NVGcolor background, NVGcolor textColor);

// Draws text in one line, and cuts it with "..." when it is wider than maxWidth.
// Set the font, the size and the alignment before the call.
void drawFittedText(NVGcontext* vg, float x, float y, float maxWidth, const std::string& text);

}  // namespace channels_switch::style

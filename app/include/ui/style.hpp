// Colors, sizes and text helpers that the guide and the player share.

#pragma once

#include <borealis.hpp>
#include <cstdint>
#include <string>

#include "channels/models.hpp"

namespace channels_switch::style {

inline NVGcolor background() { return nvgRGB(24, 17, 36); }
inline NVGcolor channelCell() { return nvgRGB(118, 94, 166); }
inline NVGcolor channelCellFocused() { return nvgRGB(222, 208, 250); }
inline NVGcolor programNow() { return nvgRGB(68, 39, 116); }
inline NVGcolor programLater() { return nvgRGB(44, 30, 72); }
inline NVGcolor programFocused() { return nvgRGB(222, 208, 250); }
inline NVGcolor progress() { return nvgRGB(160, 100, 255); }
// The mark of an airing that the server records.
inline NVGcolor recording() { return nvgRGB(232, 64, 76); }
inline NVGcolor text() { return nvgRGB(255, 255, 255); }
inline NVGcolor textOnFocused() { return nvgRGB(32, 20, 50); }
inline NVGcolor secondaryText() { return nvgRGB(185, 170, 212); }
inline NVGcolor chip() { return nvgRGB(76, 48, 128); }
inline NVGcolor chipNew() { return nvgRGB(128, 128, 30); }
inline NVGcolor chipRating() { return nvgRGB(255, 255, 255); }
inline NVGcolor panel() { return nvgRGBA(12, 8, 20, 215); }

// Changes the Borealis dark theme to the colors of the app.
void applyTheme();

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

// Adds a small rounded label ("chip") with the text to the box.
void addChip(brls::Box* box, const std::string& text, NVGcolor background, NVGcolor textColor);

// Draws text in one line, and cuts it with "..." when it is wider than maxWidth.
// Set the font, the size and the alignment before the call.
void drawFittedText(NVGcontext* vg, float x, float y, float maxWidth, const std::string& text);

}  // namespace channels_switch::style

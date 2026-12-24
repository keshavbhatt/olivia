#pragma once

#include <QStringView>

/// Every settings key, once.
namespace olivia::core::keys {

inline constexpr QStringView kTheme = u"appearance/theme";
inline constexpr QStringView kTextSize = u"appearance/textSize";
inline constexpr QStringView kCoverColours = u"appearance/coverColours";
inline constexpr QStringView kVolume = u"player/volume";
inline constexpr QStringView kVisualizer = u"player/visualizer";
inline constexpr QStringView kLyrics = u"player/lyrics";
inline constexpr QStringView kEqualizer = u"player/equalizer";
inline constexpr QStringView kSameLoudness = u"player/sameLoudness";
inline constexpr QStringView kFades = u"player/fades";
inline constexpr QStringView kOutput = u"player/output";
inline constexpr QStringView kShare = u"picks/share";
inline constexpr QStringView kGoesOn = u"picks/goesOn";
inline constexpr QStringView kLeavesOutToday = u"picks/leavesOutToday";
inline constexpr QStringView kWorksOffline = u"offline/works";
inline constexpr QStringView kLooksForFiles = u"files/look";
inline constexpr QStringView kChartCountry = u"browse/country";
inline constexpr QStringView kPastSearches = u"search/past";
inline constexpr QStringView kWindowGeometry = u"window/geometry";

} // namespace olivia::core::keys

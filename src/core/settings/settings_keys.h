#pragma once

#include <QStringView>

/// Every settings key, once.
namespace olivia::core::keys {

inline constexpr QStringView kTheme = u"appearance/theme";
inline constexpr QStringView kTextSize = u"appearance/textSize";
inline constexpr QStringView kCoverColours = u"appearance/coverColours";
inline constexpr QStringView kVolume = u"player/volume";
inline constexpr QStringView kChartCountry = u"browse/country";
inline constexpr QStringView kPastSearches = u"search/past";
inline constexpr QStringView kWindowGeometry = u"window/geometry";

} // namespace olivia::core::keys

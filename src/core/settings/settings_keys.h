#pragma once

#include <QStringView>

/// Every settings key, once.
namespace olivia::core::keys {

inline constexpr QStringView kTheme = u"appearance/theme";
inline constexpr QStringView kTextSize = u"appearance/textSize";
inline constexpr QStringView kCoverColours = u"appearance/coverColours";
inline constexpr QStringView kVolume = u"player/volume";
inline constexpr QStringView kFirstDay = u"app/firstDay";
inline constexpr QStringView kStarts = u"app/starts";
inline constexpr QStringView kReminded = u"app/reminded";
inline constexpr QStringView kSkipsOther = u"player/skipsOther";
inline constexpr QStringView kLikedOrder = u"library/likedOrder";
inline constexpr QStringView kVisualizer = u"player/visualizer";
inline constexpr QStringView kLyrics = u"player/lyrics";
inline constexpr QStringView kEqualizer = u"player/equalizer";
inline constexpr QStringView kSameLoudness = u"player/sameLoudness";
inline constexpr QStringView kFades = u"player/fades";
inline constexpr QStringView kOutput = u"player/output";
inline constexpr QStringView kQuality = u"player/quality";
inline constexpr QStringView kStartsPlaying = u"player/startsPlaying";
inline constexpr QStringView kHeardSpace = u"player/heardSpace";
inline constexpr QStringView kLearns = u"picks/learns";
inline constexpr QStringView kKeepsLiked = u"offline/keepsLiked";
inline constexpr QStringView kMoves = u"appearance/moves";
inline constexpr QStringView kCountry = u"internet/country";
inline constexpr QStringView kProxy = u"internet/proxy";
inline constexpr QStringView kProxyAddress = u"internet/proxyAddress";
inline constexpr QStringView kShare = u"picks/share";
inline constexpr QStringView kGoesOn = u"picks/goesOn";
inline constexpr QStringView kLeavesOutToday = u"picks/leavesOutToday";
inline constexpr QStringView kWorksOffline = u"offline/works";
inline constexpr QStringView kLooksForFiles = u"files/look";
inline constexpr QStringView kChartCountry = u"browse/country";
inline constexpr QStringView kPastSearches = u"search/past";
inline constexpr QStringView kKeepsPlaying = u"desktop/keepsPlaying";
inline constexpr QStringView kTellsSongs = u"desktop/tellsSongs";
inline constexpr QStringView kToldOfTray = u"desktop/toldOfTray";
inline constexpr QStringView kSmallLook = u"small/look";
inline constexpr QStringView kSmallSlim = u"small/slim";
inline constexpr QStringView kSmallUpNext = u"small/upNext";
inline constexpr QStringView kSmallLyrics = u"small/lyrics";
inline constexpr QStringView kSmallOnTop = u"small/onTop";
inline constexpr QStringView kSmallRests = u"small/rests";
inline constexpr QStringView kSmallClear = u"small/clear";
inline constexpr QStringView kSmallPlace = u"small/place";
inline constexpr QStringView kWindowGeometry = u"window/geometry";

} // namespace olivia::core::keys

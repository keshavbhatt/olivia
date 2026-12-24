#pragma once

#include "core/music/song.h"

#include <QList>

#include <functional>

namespace olivia::core {

/// The same for every version of a song: "Get Lucky (Radio Edit) [feat. X]" by an artist is
/// "Get Lucky" by that artist.
[[nodiscard]] QString songKey(const Song& song);

/// The candidates worth hearing after the songs in `heard`, in their order: each song once
/// whatever its version, none that was heard, and no artist right after itself when there is
/// another to go between.
[[nodiscard]] QList<Song> picksFrom(const QList<Song>& candidates, const QList<Song>& heard);

/// Brings the songs `isFavoured` names some places forward: they come early and push none out.
[[nodiscard]] QList<Song> favouredFirst(const QList<Song>& songs,
                                        const std::function<bool(const Song&)>& isFavoured);

/// How many of the songs that follow the listener knows already.
enum class Share
{
    Familiar, ///< the known ones first, new ones when they run out
    Mix,      ///< by turns
    New,      ///< none, as long as there are others
};

/// The candidates in the order `share` asks for. Of the songs in `known`, those by the artists of
/// the candidates join them.
[[nodiscard]] QList<Song> sharedOut(const QList<Song>& candidates, const QList<Song>& known, Share share);

} // namespace olivia::core

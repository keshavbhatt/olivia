#pragma once

#include <QIcon>

namespace olivia::ui {

/// Olivia's mark as the rail shows it: the glyph alone in the accent, with the room of a tile
/// around it. It is drawn in the colours of the moment, so it follows the record.
/// `star` puts a supporter's gold star at its corner.
[[nodiscard]] QIcon appMark(bool star = false);
/// Olivia's own icon, for a tile.
[[nodiscard]] QIcon appPicture(bool star = false);

/// For the title bars and the task bar.
[[nodiscard]] QIcon windowPicture();

} // namespace olivia::ui

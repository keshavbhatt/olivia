#pragma once

#include "ui/dye.h"

class QImage;

namespace olivia::ui {

/// What to dye the window with for this cover: the hue it has most of, and another one that
/// stands out from it. A cover without colours gives a grey window with Olivia's gold.
[[nodiscard]] Dyestuff coloursOf(const QImage& cover);

} // namespace olivia::ui

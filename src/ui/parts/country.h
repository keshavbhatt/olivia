#pragma once

#include <QString>

namespace olivia::ui {

/// The whole world, where a chart has no country.
[[nodiscard]] bool isEverywhere(const QString& country);
/// "India" for "IN", "Everywhere" for the whole world.
[[nodiscard]] QString countryName(const QString& country);

} // namespace olivia::ui

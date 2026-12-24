#pragma once

#include <QString>
#include <QStringList>

namespace olivia::ui {

/// The whole world, where a chart has no country.
[[nodiscard]] bool isEverywhere(const QString& country);
/// "India" for "IN", "Everywhere" for the whole world.
[[nodiscard]] QString countryName(const QString& country);

/// Two letters each: where the music service is, by their names.
[[nodiscard]] QStringList musicCountries();

} // namespace olivia::ui

#pragma once

#include <QList>
#include <QString>
#include <QVariant>

namespace olivia::services {

/// Where sound can come out.
struct Output
{
    QString id{};
    QString name{};
    friend bool operator==(const Output&, const Output&) = default;
};

/// The outputs in the player library's list of devices, each once.
[[nodiscard]] QList<Output> outputsFrom(const QVariant& devices);

} // namespace olivia::services

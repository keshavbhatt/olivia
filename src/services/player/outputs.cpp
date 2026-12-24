#include "services/player/outputs.h"

#include <QVariantMap>

#include <array>

using namespace Qt::StringLiterals;

namespace olivia::services {

QList<Output> outputsFrom(const QVariant& devices)
{
    QList<Output> all;
    const QVariantList list = devices.toList();
    for (const QVariant& device : list) {
        const QVariantMap map = device.toMap();
        const Output output{.id = map.value(u"name"_s).toString(),
                            .name = map.value(u"description"_s).toString()};
        // One without a slash is a way to choose a device, not a device.
        if (output.id.contains(u'/')) {
            all.append(output);
        }
    }
    // The list has the same speakers once for every sound system: the first one here has them all.
    constexpr std::array<QStringView, 3> kSystems{u"pipewire/", u"pulse/", u"wasapi/"};
    for (const QStringView system : kSystems) {
        QList<Output> ofSystem = all;
        ofSystem.removeIf([system](const Output& output) { return !output.id.startsWith(system); });
        if (!ofSystem.isEmpty()) {
            return ofSystem;
        }
    }
    return all;
}

} // namespace olivia::services

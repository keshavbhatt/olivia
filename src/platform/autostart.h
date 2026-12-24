#pragma once

#include <QObject>
#include <QString>

#include <functional>

namespace olivia::platform {

/// Whether Olivia starts with the computer. The desktop keeps the answer, not the settings.
namespace autostart {

/// What it is started with then: by the clock, without a window.
inline constexpr QStringView kArgument = u"--hidden";

[[nodiscard]] bool isOn();
/// `done` is told whether it is on afterwards, at once or when the desktop has answered; not once
/// `asker` is gone.
void set(bool on, QObject* asker, const std::function<void(bool on)>& done);

/// The file that a desktop reads when it starts.
[[nodiscard]] QString entryFile();

} // namespace autostart

} // namespace olivia::platform

#pragma once

#include "ui/music.h"

class QWidget;

namespace olivia::ui {

/// How to support Olivia; the thanks for one who does.
void openSupport(const Music& music, QWidget* window);
/// "Enjoying Olivia?"
void openReminder(const Music& music, QWidget* window);
/// Opens the reminder when its time has come. For a start that asked for nothing else.
void remindOfSupport(const Music& music, QWidget* window);

} // namespace olivia::ui

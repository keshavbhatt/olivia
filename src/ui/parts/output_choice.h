#pragma once

class QComboBox;

namespace olivia::core {
class Settings;
}

namespace olivia::services {
class Player;
}

namespace olivia::ui {

/// Has `list` offer where the sound can come out, and follow what is plugged in.
void offerOutputs(QComboBox* list, const services::Player& player, core::Settings& settings);

} // namespace olivia::ui

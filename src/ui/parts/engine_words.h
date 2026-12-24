#pragma once

#include "services/engine/engine.h"

#include <QCoreApplication>
#include <QString>

namespace olivia::ui {

/// What the playback engine is said to do, in the listener's words.
class EngineWords
{
    Q_DECLARE_TR_FUNCTIONS(olivia::ui::EngineWords)

public:
    /// Why there is none.
    [[nodiscard]] static QString trouble(services::Engine::Problem problem);
    /// How it is now, in one line: "Up to date, checked today".
    [[nodiscard]] static QString state(const services::Engine::Status& engine);
    /// "14 of 34 MB"; empty until the size is known.
    [[nodiscard]] static QString fetched(const services::Engine::Status& engine);
};

} // namespace olivia::ui

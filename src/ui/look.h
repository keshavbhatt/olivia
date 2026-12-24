#pragma once

#include "ui/dye.h"

#include <QObject>

#include <optional>

class QApplication;

namespace olivia::core {
class Settings;
}

namespace olivia::ui {

/// The look of every window: ktechpit-style in its media mood, dyed in the colours of the record
/// that plays, in the theme and text size the settings hold.
class Look : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Look)

public:
    /// Sets the look up; before any window.
    Look(QApplication& app, const core::Settings& settings);
    ~Look() override;

    /// The colours of the record that plays; none gives Olivia's own back.
    void setRecord(const std::optional<Dyestuff>& record);
    /// What the window is dyed with now.
    [[nodiscard]] Dyestuff dyestuff() const;

private:
    void applyTheme();
    void repaint();

    const core::Settings& m_settings;
    std::optional<Dyestuff> m_record;
};

} // namespace olivia::ui

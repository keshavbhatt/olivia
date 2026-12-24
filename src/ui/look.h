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
    /// Whether the cover shows behind the window: not with its colours turned off, nor on black.
    [[nodiscard]] bool showsBackdrop() const;
    /// A bar over the backdrop, see-through by `share` of its colour.
    [[nodiscard]] static QColor barOverBackdrop(double share);
    static constexpr double kSideBar = 0.72;
    static constexpr double kPlayerBar = 0.88;
    /// What the window is dyed with now.
    [[nodiscard]] Dyestuff dyestuff() const;

Q_SIGNALS:
    /// Every colour changes next.
    void aboutToChange();

private:
    void applyTheme();
    void repaint();
    void setColours();

    const core::Settings& m_settings;
    std::optional<Dyestuff> m_record;
};

} // namespace olivia::ui

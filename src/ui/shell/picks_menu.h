#pragma once

#include "core/music/picks.h"
#include "tk/ui/choices.h"

#include <QMenu>

namespace olivia::core {
class Settings;
}

namespace tk::ui {
class Paragraph;
class SegmentBox;
} // namespace tk::ui

namespace olivia::ui {

/// "How Olivia picks" the songs that follow. What is chosen here takes effect at once.
class PicksMenu : public QMenu
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PicksMenu)

public:
    explicit PicksMenu(core::Settings& settings, QWidget* parent = nullptr);
    ~PicksMenu() override;

    /// How familiar the picks are, as a control that sets it and follows it.
    [[nodiscard]] static tk::ui::SegmentBox* shareChoice(core::Settings& settings, tk::ui::SegmentFit fit);

private:
    [[nodiscard]] QWidget* makeBody();
    [[nodiscard]] static QString wordsOf(core::Share share);
    void fit();
    void showShare();

    core::Settings& m_settings;
    tk::ui::SegmentBox* m_share;
    tk::ui::Paragraph* m_words;
    QWidget* m_body;
};

} // namespace olivia::ui

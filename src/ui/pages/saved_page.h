#pragma once

#include "ui/music.h"

#include <QWidget>

class QStackedLayout;

namespace tk::ui {
class SegmentBox;
}

namespace olivia::ui {

class CardGrid;

/// The albums and artists the listener liked.
class SavedPage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SavedPage)

public:
    explicit SavedPage(const Music& music, QWidget* parent = nullptr);
    ~SavedPage() override;

private:
    void refresh();
    [[nodiscard]] QWidget* makeNone(const QString& icon, const QString& title, const QString& text);

    Music m_music;
    tk::ui::SegmentBox* m_kinds;
    CardGrid* m_grid;
    QStackedLayout* m_body;
};

} // namespace olivia::ui

#pragma once

#include "core/music/recap.h"
#include "ui/music.h"

#include <QWidget>

class QComboBox;
class QPushButton;
class QVBoxLayout;

namespace tk::ui {
class PageHead;
class SegmentBox;
} // namespace tk::ui

namespace olivia::ui {

/// What the listener heard in a month or a year.
class RecapPage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(RecapPage)

public:
    explicit RecapPage(const Music& music, QWidget* parent = nullptr);
    ~RecapPage() override;

    /// Draws the recap that is shown into a file; empty when it is there, else why not.
    [[nodiscard]] QString savePicture(const QString& file) const;

    /// A recap of fewer songs says nothing.
    static constexpr int kFewest = 5;

protected:
    void showEvent(QShowEvent* event) override;

private:
    void refresh();
    void fillPeriods();
    void showPeriod();
    void askForPicture();
    void showBody(QWidget* body);
    [[nodiscard]] core::Span span() const;
    [[nodiscard]] QString periodName() const;

    Music m_music;
    tk::ui::PageHead* m_head;
    tk::ui::SegmentBox* m_span;
    QComboBox* m_period;
    QPushButton* m_save;
    QVBoxLayout* m_column;
    QWidget* m_body = nullptr;
    core::Recap m_recap;
    bool m_stale = true;
};

} // namespace olivia::ui

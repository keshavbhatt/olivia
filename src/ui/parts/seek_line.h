#pragma once

#include "tk/ui/sliders.h"

#include <QList>

#include <utility>

namespace olivia::ui {

/// Where the song is, as a line to move in it: the part that was heard in the record's colour.
class SeekLine : public tk::ui::LineSlider
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SeekLine)

public:
    explicit SeekLine(const QString& name, QWidget* parent = nullptr);
    ~SeekLine() override;

    /// Marks parts of the line, in the slider's values.
    void setMarks(const QList<std::pair<int, int>>& marks);

protected:
    void paintEvent(QPaintEvent* event) override;
    bool event(QEvent* event) override;

private:
    [[nodiscard]] QRectF markRect(const std::pair<int, int>& mark, const QRectF& track) const;

    QList<std::pair<int, int>> m_marks;
};

} // namespace olivia::ui

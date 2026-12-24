#pragma once

#include "core/music/song.h"

#include <QFrame>
#include <QStringList>

class QListWidget;

namespace olivia::ui {

/// Past searches and suggestions, floating under the search field, which keeps the keyboard.
class SuggestionList : public QFrame
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SuggestionList)

public:
    explicit SuggestionList(QWidget* window);
    ~SuggestionList() override;

    void fill(const QStringList& past, const QStringList& suggested, const QList<core::Song>& own = {});
    [[nodiscard]] bool isEmpty() const;
    /// Moves the mark to the next or the previous line that can be chosen.
    void step(int by);
    /// The marked words; empty when none is marked.
    [[nodiscard]] QString marked() const;
    /// Does what the marked line does; false when none is marked.
    bool activateMarked();
    /// Under `field`, as wide as it is.
    void placeUnder(const QWidget* field);

Q_SIGNALS:
    void chosen(const QString& words);
    void songChosen(const olivia::core::Song& song);
    void clearPastRequested();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void activate(int row);

    QListWidget* m_rows;
};

} // namespace olivia::ui

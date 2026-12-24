// SPDX-License-Identifier: MIT
#pragma once

#include "tk/ui/style.h"

#include <QString>
#include <QPointer>
#include <QWidget>

class QHBoxLayout;
class QLabel;
class QTimer;

namespace tk::ui {

/// The turning ring that says work is under way. Always shown with words. It stands still when
/// the desktop has animations turned off: the words carry the state.
class BusyRing : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(BusyRing)

public:
    /// `large`: 28 px, centred in an empty area; otherwise 16 px, beside a line.
    explicit BusyRing(bool large = false, QWidget* parent = nullptr);
    ~BusyRing() override;

    void setTone(Tone tone);
    void setLineHeight(int height);
    /// As tall as the first line of `words`, whatever their font becomes.
    void setLineOf(const QWidget* words);
    [[nodiscard]] QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QTimer* m_timer;
    Tone m_tone = Tone::Accent;
    bool m_large;
    qreal m_line = 0;
    QPointer<const QWidget> m_words;
};

/// A ring with its words: beside a line, or (`centered`) in the middle of an empty area with the
/// line under it.
QWidget* busyLine(const QString& text, bool centered = false, QWidget* parent = nullptr);

/// Work whose amount is known: words at the left, the count at the right in fixed-width digits,
/// a 4 px track below. With the amount unknown, a piece travels along the track.
class ProgressLine : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ProgressLine)

public:
    explicit ProgressLine(const QString& words = {}, QWidget* parent = nullptr);
    ~ProgressLine() override;

    void setWords(const QString& words);
    /// "1 of 2 done": the count beside the words.
    void setCount(const QString& count);
    /// How fast the work arrives ("24 kB/s", "3 pages a minute"), shown after the count. For
    /// long jobs on a network or a slow disk; empty takes it away.
    void setRate(const QString& rate);
    /// 0 to 1; a negative value means the amount is not known.
    void setFraction(qreal fraction);
    [[nodiscard]] qreal fraction() const { return m_fraction; }
    [[nodiscard]] QString words() const;
    /// For a job whose done part grows too slowly to see: a ring turns before the words.
    void setRing(bool shown);
    /// For the same case: a soft band travels slowly along the track, over the real fill. Not
    /// drawn while the desktop has animations turned off; the numbers show the life then.
    void setSweep(bool sweep);
    [[nodiscard]] bool hasSweep() const { return m_sweep; }

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void showCount();
    void run();
    /// The count beside the words when both fit on one line, else under the words, so the words
    /// are never squeezed into a narrow column.
    void arrange();

    BusyRing* m_ring;
    QLabel* m_words;
    QLabel* m_count;
    QHBoxLayout* m_row = nullptr;
    QHBoxLayout* m_under = nullptr;
    bool m_countUnder = false;
    QWidget* m_track;
    QTimer* m_timer;
    QString m_countText;
    QString m_rate;
    qreal m_fraction = 0.0;
    bool m_sweep = false;
};

/// A wait in the words people use: "a few seconds", "about 40 seconds", "about a minute",
/// "about 25 minutes", "about an hour", "about 6 hours", "about a day", "about 3 days". Never
/// "380 min". `startsSentence` gives the capital: "About 6 hours".
[[nodiscard]] QString aboutDuration(qint64 seconds, bool startsSentence = false);

} // namespace tk::ui

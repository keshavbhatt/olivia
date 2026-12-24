// SPDX-License-Identifier: MIT
#pragma once

#include "tk/ui/style.h"

#include <QAbstractButton>
#include <QFrame>
#include <QList>
#include <QStringList>

class QAbstractButton;
class QButtonGroup;
class QVariantAnimation;

namespace tk::ui {

/// How a segment box takes its row: as wide as its segments, across the row with the segments
/// keeping their own width, or across the row in equal shares.
enum class SegmentFit
{
    Content,
    Row,
    Equal,
};

/// Two to four choices that exclude each other, each one or two words: a track with the chosen
/// segment as a raised piece. Chooses a mode or view at once; never starts a job. One Tab stop;
/// Left and Right move and choose.
class SegmentBox : public QFrame
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SegmentBox)

public:
    SegmentBox(const QStringList& names, int checked, QButtonGroup* group = nullptr, QWidget* parent = nullptr,
               SegmentFit fit = SegmentFit::Content, const QStringList& icons = {});
    ~SegmentBox() override;

    /// The 26 px size, for choices inside a section.
    void setSmall(bool small);
    [[nodiscard]] int current() const;
    void setCurrent(int index);
    [[nodiscard]] QButtonGroup* group() const { return m_group; }
    [[nodiscard]] QAbstractButton* segment(int index) const;

Q_SIGNALS:
    void currentChanged(int index);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool event(QEvent* event) override;

private:
    void slideTo(QAbstractButton* segment);

    QButtonGroup* m_group;
    QVariantAnimation* m_slide;
    QRectF m_piece;
};

/// `names` as segments in a box, the one at `checked` on, each added to `group` with its index as
/// id; with `icons`, each segment shows its icon before its name.
SegmentBox* segmentBox(const QStringList& names, int checked, QButtonGroup* group, QWidget* parent,
                       SegmentFit fit = SegmentFit::Content, const QStringList& icons = {});
/// Renames a segment, keeping the box fitted to its room.
void setSegmentName(QAbstractButton* segment, const QString& name);

/// A setting that takes effect at once: its label at the left (with an optional second line),
/// the switch at the right edge of its row. The label says the thing, not the state. Clicking
/// the label toggles too. Reports as a check box to screen readers.
class Switch : public QAbstractButton
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Switch)

public:
    explicit Switch(const QString& text = {}, const QString& note = {}, QWidget* parent = nullptr);
    ~Switch() override;

    /// The second line: what the setting does, or why it is unavailable.
    void setNote(const QString& note);
    [[nodiscard]] QString note() const { return m_note; }
    void setProMark(bool shown);
    /// Draws the switch at the middle of its lines instead of beside the first one: in a list of
    /// settings, where every control stands at the middle of its row.
    void setMiddle(bool middle);

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;
    [[nodiscard]] bool hasHeightForWidth() const override { return true; }
    [[nodiscard]] int heightForWidth(int width) const override;
    /// Where the switch itself is drawn.
    [[nodiscard]] QRect trackRect() const;

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void checkStateSet() override;
    void nextCheckState() override;
    bool event(QEvent* event) override;

private:
    struct Lines;
    [[nodiscard]] Lines lines(int width) const;
    void slide();

    QString m_note;
    QVariantAnimation* m_slide;
    qreal m_at = 0.0;
    bool m_pro = false;
    bool m_middle = false;
};

/// A check box or radio with a second line under its label, in small muted type.
QWidget* withNote(QAbstractButton* option, const QString& note, QWidget* parent = nullptr);

/// Views of the same thing inside a page (All, Unpaid, Overdue, Paid), up to about six. One Tab
/// stop; Left and Right move and switch.
class Tabs : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Tabs)

public:
    explicit Tabs(const QStringList& names, QWidget* parent = nullptr);
    ~Tabs() override;

    [[nodiscard]] int current() const { return m_current; }
    void setCurrent(int index);
    [[nodiscard]] int count() const { return static_cast<int>(m_tabs.size()); }
    void setTabText(int index, const QString& text);
    /// A tab that cannot be used now stays, faint, with the reason in its tooltip.
    void setTabUnavailable(int index, const QString& reason);
    [[nodiscard]] QRect tabRect(int index) const;
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

Q_SIGNALS:
    void currentChanged(int index);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    bool event(QEvent* event) override;

private:
    struct Tab
    {
        QString text;
        QString reason;
    };
    [[nodiscard]] int tabAt(const QPoint& pos) const;
    void updateFocusRect();

    QList<Tab> m_tabs;
    int m_current = 0;
    int m_hover = -1;
};

} // namespace tk::ui

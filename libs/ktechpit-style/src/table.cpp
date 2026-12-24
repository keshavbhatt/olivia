// SPDX-License-Identifier: MIT
#include "paint.h"
#include "tk/ui/text.h"
#include "tk/ui/icons.h"
#include "tk/ui/lists.h"

#include <QEvent>
#include <QHeaderView>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QToolTip>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace {

int headGap()
{
    return scaled(6);
}

class TableHeader : public QHeaderView
{
public:
    explicit TableHeader(QWidget* parent)
        : QHeaderView(Qt::Horizontal, parent)
    {
        setSectionsClickable(true);
        setHighlightSections(false);
        setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        setMinimumSectionSize(scaled(48));
    }

    [[nodiscard]] QSize sizeHint() const override
    {
        return {QHeaderView::sizeHint().width(), QFontMetrics(ui::font(Role::Small)).height() + scaled(10) + 1 + headGap()};
    }

protected:
    [[nodiscard]] QSize sectionSizeFromContents(int logicalIndex) const override
    {
        const QString text = model() != nullptr ? model()->headerData(logicalIndex, Qt::Horizontal).toString() : QString();
        const int arrow = gap::small() + scaled(13);
        return {QFontMetrics(ui::font(Role::Small)).horizontalAdvance(text) + (2 * pad::row()) + arrow, sizeHint().height()};
    }

    void paintSection(QPainter* painter, const QRect& rect, int logicalIndex) const override
    {
        const Tokens& t = tokens();
        const QString text = model()->headerData(logicalIndex, Qt::Horizontal).toString();
        const QVariant aligned = model()->headerData(logicalIndex, Qt::Horizontal, Qt::TextAlignmentRole);
        const bool right = aligned.isValid() && (aligned.toInt() & Qt::AlignRight) != 0;
        const QFont f = ui::font(Role::Small);
        const QFontMetrics fm(f);
        const int line = rect.bottom() - headGap();
        painter->save();
        painter->setClipRect(rect);
        painter->fillRect(QRect(rect.left(), line, rect.width(), 1), hairlineColor(this));
        painter->setFont(f);
        painter->setPen(t.muted);
        const QRect area(rect.left() + pad::row(), rect.top(), rect.width() - (2 * pad::row()), fm.height());
        const bool sorted = isSortIndicatorShown() && sortIndicatorSection() == logicalIndex;
        const int arrow = scaled(13);
        const int words = fm.horizontalAdvance(text);
        int x = right ? area.right() + 1 - words - (sorted ? arrow + gap::small() : 0) : area.left();
        painter->drawText(QRect(x, area.top(), words + 1, area.height()), Qt::AlignVCenter | Qt::AlignLeft, text);
        if (sorted) {
            x += words + gap::small();
            const QString glyph = sortIndicatorOrder() == Qt::AscendingOrder ? u"arrow-up"_s : u"arrow-down"_s;
            painter->drawPixmap(x, area.top() + ((area.height() - arrow) / 2) + 1,
                                icons::pixmap(glyph, t.muted, arrow, devicePixelRatioF()));
        }
        painter->restore();
    }
};

class TableDelegate : public QStyledItemDelegate
{
public:
    explicit TableDelegate(QTableView* view)
        : QStyledItemDelegate(view)
        , m_view(view)
    {}

    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem& /*option*/, const QModelIndex& index) const override
    {
        const QVariant badge = index.data(table::BadgeRole);
        const QString text = index.data(Qt::DisplayRole).toString();
        const int words = badge.isValid() ? Badge::sizeFor(text, static_cast<BadgeKind>(badge.toInt())).width()
                                          : QFontMetrics(cellFont(index)).horizontalAdvance(text);
        return {words + (2 * pad::row()) + 1, size::row() + gap::tight()};
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const Tokens& t = tokens();
        const int half = gap::tight() / 2;
        const QRect row = option.rect.adjusted(0, half, 0, -(gap::tight() - half));
        const QVariant frozen = m_view->property("hoverRow");
        const int hoverRow = frozen.isValid() ? frozen.toInt() : m_view->property("pointerRow").toInt() - 1;
        const bool selected = m_view->selectionModel() != nullptr && m_view->selectionModel()->isRowSelected(index.row());
        const QColor back = selected ? t.accentSoft : index.row() == hoverRow ? t.hover : QColor(Qt::transparent);

        painter->save();
        if (back.alpha() > 0) {
            const QHeaderView* header = m_view->horizontalHeader();
            const int visual = header->visualIndex(index.column());
            const bool first = visual == 0;
            const bool last = visual == header->count() - 1;
            painter->setClipRect(row);
            const int r = radius::control;
            paint::fillRounded(painter, QRectF(row.adjusted(first ? 0 : -r, 0, last ? 0 : r, 0)), r, back);
            painter->setClipping(false);
        }
        const QString text = index.data(Qt::DisplayRole).toString();
        const QRect area = row.adjusted(pad::row(), 0, -pad::row(), 0);
        const QVariant badge = index.data(table::BadgeRole);
        if (badge.isValid()) {
            const auto kind = static_cast<BadgeKind>(badge.toInt());
            const QSize pill = Badge::sizeFor(text, kind);
            Badge::paint(painter, QRectF(area.left(), area.center().y() + 1 - (pill.height() / 2.0), pill.width(), pill.height()),
                         text, kind);
        } else {
            const QFont f = cellFont(index);
            const QFontMetrics fm(f);
            painter->setFont(f);
            painter->setPen(index.data(table::MutedRole).toBool() ? t.muted : t.text);
            const bool right = isRight(index);
            painter->drawText(area, static_cast<int>(Qt::AlignVCenter | (right ? Qt::AlignRight : Qt::AlignLeft)) | Qt::TextSingleLine,
                              right ? text : fm.elidedText(text, Qt::ElideRight, area.width()));
        }
        painter->restore();
    }

    bool helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option,
                   const QModelIndex& index) override
    {
        if (event->type() == QEvent::ToolTip && index.isValid() && !index.data(table::BadgeRole).isValid()) {
            const QString text = index.data(Qt::DisplayRole).toString();
            const int room = option.rect.width() - (2 * pad::row());
            if (!isRight(index) && QFontMetrics(cellFont(index)).horizontalAdvance(text) > room) {
                QToolTip::showText(event->globalPos(), text, view, option.rect);
                return true;
            }
            QToolTip::hideText();
            return true;
        }
        return QStyledItemDelegate::helpEvent(event, view, option, index);
    }

private:
    static bool isRight(const QModelIndex& index)
    {
        const QVariant aligned = index.data(Qt::TextAlignmentRole);
        return aligned.isValid() && (aligned.toInt() & Qt::AlignRight) != 0;
    }

    static QFont cellFont(const QModelIndex& /*index*/) { return numeric(ui::font(Role::Body)); }

    QTableView* m_view;
};

// Tells the delegate which row the pointer is over.
class RowHover : public QObject
{
public:
    explicit RowHover(QTableView* view)
        : QObject(view)
        , m_view(view)
    {}

protected:
    bool eventFilter(QObject* /*watched*/, QEvent* event) override
    {
        int row = 0;
        if (event->type() == QEvent::MouseMove) {
            row = m_view->rowAt(static_cast<QMouseEvent*>(event)->pos().y()) + 1;
        } else if (event->type() != QEvent::Leave) {
            return false;
        }
        if (m_view->property("pointerRow").toInt() != row) {
            m_view->setProperty("pointerRow", row);
            m_view->viewport()->update();
        }
        return false;
    }

private:
    QTableView* m_view;
};

} // namespace

void styleTable(QTableView* view)
{
    view->setShowGrid(false);
    view->setFrameShape(QFrame::NoFrame);
    view->setWordWrap(false);
    view->setAlternatingRowColors(false);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    view->verticalHeader()->hide();
    const auto rows = [view] {
        view->verticalHeader()->setMinimumSectionSize(scaled(24));
        view->verticalHeader()->setDefaultSectionSize(size::row() + gap::tight());
        view->horizontalHeader()->setMinimumSectionSize(scaled(48));
    };
    auto* header = new TableHeader(view);
    view->setHorizontalHeader(header);
    rows();
    QObject::connect(notifier(), &StyleNotifier::scaleChanged, view, rows);
    view->setItemDelegate(new TableDelegate(view));
    view->viewport()->setMouseTracking(true);
    view->viewport()->installEventFilter(new RowHover(view));
    view->viewport()->setAutoFillBackground(false);
    QPalette quiet = view->palette();
    quiet.setColor(QPalette::Highlight, Qt::transparent);
    view->setPalette(quiet);
}

} // namespace tk::ui

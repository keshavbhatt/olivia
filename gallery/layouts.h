// SPDX-License-Identifier: MIT
#pragma once

#include "tk/ui/style.h"

#include <QLayout>
#include <QList>

#include <algorithm>

namespace gallery {

// Parts side by side, going on to the next line where the room ends.
class FlowLayout : public QLayout
{
public:
    explicit FlowLayout(QWidget* parent)
        : QLayout(parent)
    {
        setContentsMargins(0, 0, 0, 0);
    }
    ~FlowLayout() override { qDeleteAll(m_items); }

    void addItem(QLayoutItem* item) override { m_items.append(item); }
    [[nodiscard]] int count() const override { return static_cast<int>(m_items.size()); }
    [[nodiscard]] QLayoutItem* itemAt(int index) const override { return m_items.value(index); }
    QLayoutItem* takeAt(int index) override
    {
        return index >= 0 && index < m_items.size() ? m_items.takeAt(index) : nullptr;
    }
    [[nodiscard]] bool hasHeightForWidth() const override { return true; }
    [[nodiscard]] int heightForWidth(int width) const override
    {
        const QMargins edge = contentsMargins();
        return arrange(QRect(0, 0, width - edge.left() - edge.right(), 0), false) + edge.top() + edge.bottom();
    }
    [[nodiscard]] QSize sizeHint() const override
    {
        int width = 0;
        int height = 0;
        for (const QLayoutItem* item : m_items) {
            width += item->sizeHint().width() + tk::ui::gap::related();
            height = std::max(height, item->sizeHint().height());
        }
        const QMargins edge = contentsMargins();
        return {std::max(0, width - tk::ui::gap::related()) + edge.left() + edge.right(), height + edge.top() + edge.bottom()};
    }
    [[nodiscard]] QSize minimumSize() const override
    {
        QSize least;
        for (const QLayoutItem* item : m_items) {
            least = least.expandedTo(item->minimumSize());
        }
        const QMargins edge = contentsMargins();
        return {least.width() + edge.left() + edge.right(), least.height() + edge.top() + edge.bottom()};
    }
    void setGeometry(const QRect& rect) override
    {
        QLayout::setGeometry(rect);
        arrange(rect.marginsRemoved(contentsMargins()), true);
    }

private:
    int arrange(const QRect& rect, bool apply) const
    {
        const int space = tk::ui::gap::related();
        int x = rect.left();
        int y = rect.top();
        int line = 0;
        QList<std::pair<QLayoutItem*, QPoint>> row;
        const auto flush = [&] {
            if (apply) {
                for (const auto& [item, at] : std::as_const(row)) {
                    const QSize s = item->sizeHint();
                    item->setGeometry(QRect(at.x(), at.y() + ((line - s.height()) / 2), s.width(), s.height()));
                }
            }
            row.clear();
        };
        for (QLayoutItem* item : m_items) {
            const QSize s = item->sizeHint();
            if (x > rect.left() && x + s.width() > rect.right() + 1) {
                flush();
                x = rect.left();
                y += line + space;
                line = 0;
            }
            row.append({item, QPoint(x, y)});
            x += s.width() + space;
            line = std::max(line, s.height());
        }
        flush();
        return y + line - rect.top();
    }

    QList<QLayoutItem*> m_items;
};

} // namespace gallery

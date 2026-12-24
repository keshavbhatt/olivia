#pragma once

#include "core/music/page.h"

#include <QObject>
#include <QPointer>
#include <QWidget>

namespace olivia::ui {

/// Where any part of the window asks for a page.
class Places : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Places)

public:
    explicit Places(QObject* parent = nullptr)
        : QObject(parent)
    {}
    ~Places() override = default;

    void open(const core::Card& card) { Q_EMIT asked(card); }
    /// All of a shelf that had room for one row.
    void showAll(const core::Shelf& shelf) { Q_EMIT shelfAsked(shelf); }
    void showRecent() { Q_EMIT recentAsked(); }
    void showOffline() { Q_EMIT offlineAsked(); }
    void showFiles() { Q_EMIT filesAsked(); }
    void showMoods() { Q_EMIT moodsAsked(); }
    /// The window that has room for sheets; it comes in front when fullWindowAsked() is emitted.
    void setFullWindow(QWidget* window) { m_full = window; }
    /// Where a sheet asked for by `part` opens: its own window, or the full one when `part` is in
    /// a window too small for sheets.
    [[nodiscard]] QWidget* windowFor(const QWidget* part)
    {
        if (m_full == nullptr || part->window() == m_full) {
            return part->window();
        }
        Q_EMIT fullWindowAsked();
        return m_full;
    }
    /// `page` shows something that is no more.
    void leave(QWidget* page) { Q_EMIT left(page); }

Q_SIGNALS:
    void asked(const core::Card& card);
    void shelfAsked(const core::Shelf& shelf);
    void recentAsked();
    void filesAsked();
    void offlineAsked();
    void moodsAsked();
    void left(QWidget* page);
    void fullWindowAsked();

private:
    QPointer<QWidget> m_full;
};

} // namespace olivia::ui

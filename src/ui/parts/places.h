#pragma once

#include "core/music/page.h"

#include <QObject>

class QWidget;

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
};

} // namespace olivia::ui

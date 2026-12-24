#pragma once

#include "core/music/page.h"

#include <QObject>

namespace olivia::ui {

/// Where any part of the window asks for the page of an album, an artist or a playlist.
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

Q_SIGNALS:
    void asked(const core::Card& card);
};

} // namespace olivia::ui

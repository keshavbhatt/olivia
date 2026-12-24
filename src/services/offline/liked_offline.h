#pragma once

#include <QObject>

namespace olivia::services {

class Library;
class OfflineSongs;

/// Keeps every liked song offline while it is on. One that is not liked any more goes when it was
/// kept for that alone.
class LikedOffline : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LikedOffline)

public:
    LikedOffline(Library& library, OfflineSongs& offline, QObject* parent = nullptr);
    ~LikedOffline() override;

    void setOn(bool on);

private:
    Library& m_library;
    OfflineSongs& m_offline;
    bool m_on = false;
};

} // namespace olivia::services

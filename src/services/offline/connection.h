#pragma once

#include "services/catalogue/catalogue.h"

#include <QObject>

namespace olivia::services {

/// Whether Olivia may and can use the internet: the listener's own choice, and what the last
/// request met.
class Connection : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Connection)

public:
    explicit Connection(QObject* parent = nullptr);
    ~Connection() override;

    /// The listener chose to work offline.
    [[nodiscard]] bool isTurnedOff() const { return m_off; }
    void setTurnedOff(bool off);
    /// The internet was not there when it was last needed.
    [[nodiscard]] bool isLost() const { return m_lost; }
    void setLost(bool lost);
    [[nodiscard]] bool isOffline() const { return m_off || m_lost; }

    /// Notices by itself when the internet is back.
    void followNetwork();

Q_SIGNALS:
    void changed();

private:
    bool m_off = false;
    bool m_lost = false;
};

/// A catalogue that asks nothing while the listener works offline, and tells the connection what
/// its answers say about it.
class ConnectedCatalogue : public Catalogue
{
    Q_DISABLE_COPY_MOVE(ConnectedCatalogue)

public:
    ConnectedCatalogue(Catalogue& catalogue, Connection& connection);
    ~ConnectedCatalogue() override;

    [[nodiscard]] QFuture<SongPage> searchSongs(const QString& words) override;
    [[nodiscard]] QFuture<PageAnswer> searchAll(const QString& words) override;
    [[nodiscard]] QFuture<PageAnswer> search(const QString& words, core::Kind kind) override;
    [[nodiscard]] QFuture<PageAnswer> open(const QString& pageId) override;
    [[nodiscard]] QFuture<ChartAnswer> chart(const QString& country) override;
    [[nodiscard]] QFuture<PageAnswer> newMusic() override;
    [[nodiscard]] QFuture<PageAnswer> moods() override;
    [[nodiscard]] QFuture<PageAnswer> morePage(const QString& next) override;
    [[nodiscard]] QFuture<SongPage> radio(const QString& radio) override;
    [[nodiscard]] QFuture<Suggestions> suggest(const QString& typed) override;
    [[nodiscard]] QFuture<SongPage> song(const QString& songId) override;
    [[nodiscard]] QFuture<SongPage> songsLike(const QString& songId) override;
    [[nodiscard]] QFuture<SongPage> more(const QString& next) override;

private:
    template <class Answer, class Ask>
    QFuture<Answer> through(Ask ask);

    Catalogue& m_catalogue;
    Connection& m_connection;
};

} // namespace olivia::services

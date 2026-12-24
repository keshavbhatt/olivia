#include "services/offline/connection.h"

#include <QNetworkInformation>

namespace olivia::services {

Connection::Connection(QObject* parent)
    : QObject(parent)
{}

Connection::~Connection() = default;

void Connection::setTurnedOff(bool off)
{
    if (m_off != off) {
        m_off = off;
        // Whether it is there is found out anew.
        m_lost = false;
        Q_EMIT changed();
    }
}

void Connection::setLost(bool lost)
{
    if (m_lost != lost && !m_off) {
        m_lost = lost;
        Q_EMIT changed();
    }
}

void Connection::followNetwork()
{
    if (!QNetworkInformation::loadBackendByFeatures(QNetworkInformation::Feature::Reachability)) {
        return;
    }
    connect(QNetworkInformation::instance(), &QNetworkInformation::reachabilityChanged, this,
            [this](QNetworkInformation::Reachability now) {
                if (now == QNetworkInformation::Reachability::Online) {
                    setLost(false);
                }
            });
}

ConnectedCatalogue::ConnectedCatalogue(Catalogue& catalogue, Connection& connection)
    : m_catalogue(catalogue)
    , m_connection(connection)
{}

ConnectedCatalogue::~ConnectedCatalogue() = default;

template <class Answer, class Ask>
QFuture<Answer> ConnectedCatalogue::through(Ask ask)
{
    if (m_connection.isTurnedOff()) {
        Answer none;
        none.error = CatalogueError::Offline;
        return QtFuture::makeReadyValueFuture(none);
    }
    return ask().then(&m_connection, [&connection = m_connection](const Answer& answer) {
        connection.setLost(answer.error == CatalogueError::Offline);
        return answer;
    });
}

QFuture<SongPage> ConnectedCatalogue::searchSongs(const QString& words)
{
    return through<SongPage>([&] { return m_catalogue.searchSongs(words); });
}

QFuture<PageAnswer> ConnectedCatalogue::searchAll(const QString& words)
{
    return through<PageAnswer>([&] { return m_catalogue.searchAll(words); });
}

QFuture<PageAnswer> ConnectedCatalogue::search(const QString& words, core::Kind kind)
{
    return through<PageAnswer>([&] { return m_catalogue.search(words, kind); });
}

QFuture<PageAnswer> ConnectedCatalogue::open(const QString& pageId)
{
    return through<PageAnswer>([&] { return m_catalogue.open(pageId); });
}

QFuture<ChartAnswer> ConnectedCatalogue::chart(const QString& country)
{
    return through<ChartAnswer>([&] { return m_catalogue.chart(country); });
}

QFuture<PageAnswer> ConnectedCatalogue::newMusic()
{
    return through<PageAnswer>([&] { return m_catalogue.newMusic(); });
}

QFuture<PageAnswer> ConnectedCatalogue::moods()
{
    return through<PageAnswer>([&] { return m_catalogue.moods(); });
}

QFuture<PageAnswer> ConnectedCatalogue::morePage(const QString& next)
{
    return through<PageAnswer>([&] { return m_catalogue.morePage(next); });
}

QFuture<SongPage> ConnectedCatalogue::radio(const QString& radio)
{
    return through<SongPage>([&] { return m_catalogue.radio(radio); });
}

QFuture<Suggestions> ConnectedCatalogue::suggest(const QString& typed)
{
    return through<Suggestions>([&] { return m_catalogue.suggest(typed); });
}

QFuture<SongPage> ConnectedCatalogue::song(const QString& songId)
{
    return through<SongPage>([&] { return m_catalogue.song(songId); });
}

QFuture<SongPage> ConnectedCatalogue::songsLike(const QString& songId)
{
    return through<SongPage>([&] { return m_catalogue.songsLike(songId); });
}

QFuture<SongPage> ConnectedCatalogue::more(const QString& next)
{
    return through<SongPage>([&] { return m_catalogue.more(next); });
}

} // namespace olivia::services

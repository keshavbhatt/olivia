#pragma once

#include "services/player/cut.h"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QUrl>

#include <chrono>
#include <optional>

class QJsonArray;
class QNetworkAccessManager;
class QNetworkReply;

namespace olivia::services {

class Player;
class Store;

/// Passes over the parts of a song that are not music, as SponsorBlock's listeners marked them.
/// The service is asked by the first letters of a hash, which many songs share, so it does not
/// learn which song it is. A part the listener moves into is played.
class NotMusic : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(NotMusic)

public:
    /// `address` is for tests.
    NotMusic(Store& store, QNetworkAccessManager& network, Player& player, const QUrl& address = {},
             QObject* parent = nullptr);
    ~NotMusic() override;

    void setOn(bool on);
    /// Asks for nothing while this is on; what is known still counts.
    void setOffline(bool offline) { m_offline = offline; }
    /// Has the parts of a song that comes soon at hand.
    void look(const QString& songId);

    /// From the service's answer: in order, each once, and none when they leave hardly any song.
    [[nodiscard]] static Cuts cutsOf(const QJsonArray& answer, const QString& songId,
                                     std::chrono::seconds length);

private:
    void onSong();
    void onPosition();
    void onAnswer(QNetworkReply* reply, const QString& songId);
    [[nodiscard]] std::optional<Cuts> read(const QString& songId) const;
    void keep(const QString& songId, const Cuts& cuts);
    /// Hands them to the player when it is the song that plays.
    void show(const QString& songId);

    Store& m_store;
    QNetworkAccessManager& m_network;
    Player& m_player;
    QUrl m_address;
    /// Of the songs that were looked at since the start.
    QHash<QString, Cuts> m_known;
    QSet<QString> m_asking;
    /// Where the song was at the last look; empty when wherever it is counts as reached by itself.
    std::optional<std::chrono::milliseconds> m_last;
    QElapsedTimer m_refused;
    bool m_on = true;
    bool m_offline = false;
};

} // namespace olivia::services

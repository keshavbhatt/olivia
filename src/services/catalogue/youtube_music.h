#pragma once

#include "services/catalogue/catalogue.h"

#include <QObject>
#include <QUrl>

class QJsonObject;
class QNetworkAccessManager;
class QNetworkReply;

namespace olivia::services {

/// The catalogue of YouTube Music, asked without an account and without cookies.
class YouTubeMusic : public QObject, public Catalogue
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(YouTubeMusic)

public:
    /// `country` is two letters and decides what can be found; empty leaves it to the service.
    YouTubeMusic(QNetworkAccessManager& network, QString country, QObject* parent = nullptr);
    /// For tests: another address to ask.
    YouTubeMusic(QNetworkAccessManager& network, QString country, QUrl address, QObject* parent = nullptr);
    ~YouTubeMusic() override;

    void setCountry(const QString& country) { m_country = country; }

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
    /// The queue the service makes for this song: the song, then others like it.
    [[nodiscard]] QNetworkReply* postFor(const QString& songId);
    [[nodiscard]] QNetworkReply* post(const QString& what, QJsonObject question);
    template <typename Answer, typename Read>
    [[nodiscard]] QFuture<Answer> answerOf(QNetworkReply* reply, Read read);

    QNetworkAccessManager& m_network;
    QString m_country;
    QUrl m_address;
};

/// The country of the desktop's region, for YouTubeMusic; empty when it has none.
[[nodiscard]] QString desktopCountry();

} // namespace olivia::services

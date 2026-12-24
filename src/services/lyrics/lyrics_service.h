#pragma once

#include "core/music/lyrics.h"
#include "core/music/song.h"

#include <QElapsedTimer>
#include <QFuture>
#include <QPointer>
#include <QPromise>
#include <QUrl>

#include <deque>
#include <optional>

class QNetworkAccessManager;
class QNetworkReply;

namespace olivia::services {

enum class LyricsError
{
    None,
    Offline,
    /// The service did not answer, or not in a way that can be read.
    Failed,
};

/// The words of one version of a song.
struct FoundLyrics
{
    QString title;
    QString artist;
    QString album;
    std::chrono::seconds length{0};
    core::Lyrics lyrics;
};

struct LyricsAnswer
{
    QList<FoundLyrics> found;
    LyricsError error = LyricsError::None;
};

/// Asks LRCLIB for the words of songs, one question at a time. When it says that it was asked too
/// much, nothing is asked until the time that it names.
class LyricsService : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LyricsService)

public:
    /// `address` is for tests.
    explicit LyricsService(QNetworkAccessManager& network, const QUrl& address = {},
                           QObject* parent = nullptr);
    ~LyricsService() override;

    /// The versions with this title by this artist.
    [[nodiscard]] QFuture<LyricsAnswer> versionsOf(const core::Song& song);
    [[nodiscard]] QFuture<LyricsAnswer> search(const QString& words);

private:
    struct Question
    {
        QUrl address;
        QPromise<LyricsAnswer> promise;
    };

    [[nodiscard]] QFuture<LyricsAnswer> ask(const QList<std::pair<QString, QString>>& query);
    void askNext();
    void onAnswer();
    void rest(const QNetworkReply& reply);

    QNetworkAccessManager& m_network;
    QUrl m_address;
    std::deque<Question> m_questions;
    QPointer<QNetworkReply> m_reply;
    std::chrono::seconds m_rest{0};
    QElapsedTimer m_resting;
};

/// The words that belong to this recording: of versions of another length the times do not fit,
/// so only the words are taken from them.
[[nodiscard]] std::optional<core::Lyrics> bestLyrics(const core::Song& song, const QList<FoundLyrics>& found);

} // namespace olivia::services

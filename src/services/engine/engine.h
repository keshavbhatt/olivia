#pragma once

#include <QCryptographicHash>
#include <QDateTime>
#include <QObject>
#include <QTimer>
#include <QUrl>

#include <functional>
#include <memory>

class QNetworkAccessManager;
class QNetworkReply;
class QSaveFile;

namespace olivia::services {

/// The playback engine's own copy on this computer: fetched at the first start, checked against
/// its publisher's checksum before it is used, and looked after once a day.
class Engine : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Engine)

public:
    enum class State
    {
        Missing,  ///< there is none; problem() says why
        Fetching, ///< the first copy is on its way
        Ready,    ///< usable, also while a newer one is on its way
    };
    Q_ENUM(State)

    enum class Problem
    {
        None,
        Offline,
        /// What arrived is not what the publisher made.
        Damaged,
        /// It cannot be stored: no room, or no right to write.
        Disk,
        /// There is none for this kind of computer.
        Unsupported,
        Unknown,
    };
    Q_ENUM(Problem)

    /// `folder` is the engine's own; `releases` is where its versions are published.
    Engine(QNetworkAccessManager& network, QString folder, QUrl releases, QObject* parent = nullptr);
    ~Engine() override;

    /// Takes the copy that is there into use, fetches one if there is none, and looks for a newer
    /// one from now on, once a day.
    void start();
    /// Looks now; also the way to try again after a problem.
    void look();
    /// While offline it is not looked for.
    void setOffline(bool offline);
    [[nodiscard]] bool isOffline() const { return m_offline; }

    struct Status
    {
        State state = State::Missing;
        Problem problem = Problem::None;
        /// Of the copy on its way; the total is 0 until it is known.
        qint64 fetched = 0;
        qint64 total = 0;
        /// It is being looked for, or fetched.
        bool looking = false;
        /// When the copy in use was last found to be the newest.
        QDateTime checked{};
    };
    [[nodiscard]] Status status() const
    {
        return {.state = m_state,
                .problem = m_problem,
                .fetched = m_fetched,
                .total = m_total,
                .looking = m_reply != nullptr,
                .checked = checked()};
    }
    [[nodiscard]] State state() const { return m_state; }
    [[nodiscard]] Problem problem() const { return m_problem; }
    [[nodiscard]] QString version() const { return m_version; }
    [[nodiscard]] QString program() const;
    /// Of the copy on its way; the total is 0 until it is known.
    [[nodiscard]] qint64 fetched() const { return m_fetched; }
    [[nodiscard]] qint64 total() const { return m_total; }

Q_SIGNALS:
    void changed();

private:
    void get(const QUrl& url, bool follow, const std::function<void(QNetworkReply&)>& then);
    void askForSums(const QString& version);
    void fetch(const QString& version, const QByteArray& sum);
    void take();
    void install(const QString& version, const QByteArray& sum);
    void noteVersion(const QString& version);
    [[nodiscard]] bool isDue() const;
    [[nodiscard]] QDateTime checked() const;
    void fail(Problem problem, const QString& why);

    QNetworkAccessManager& m_network;
    QString m_folder;
    QUrl m_releases;
    bool m_offline = false;
    QTimer m_daily;
    QNetworkReply* m_reply = nullptr;
    std::unique_ptr<QSaveFile> m_file;
    QCryptographicHash m_hash{QCryptographicHash::Sha256};
    State m_state = State::Missing;
    Problem m_problem = Problem::None;
    QString m_version;
    qint64 m_fetched = 0;
    qint64 m_total = 0;
};

} // namespace olivia::services

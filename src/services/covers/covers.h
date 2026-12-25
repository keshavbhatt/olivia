#pragma once

#include <QCache>
#include <QImage>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QUrl>

#include <functional>

namespace olivia::services {

/// The address of the same cover at least `side` pixels wide, where its server offers sizes.
[[nodiscard]] QUrl coverAt(const QUrl& cover, int side);

/// Covers of songs, kept in memory while they are looked at and on disk for the next time.
class Covers : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Covers)

public:
    /// `folder` is the covers' own, and `keptFolder` that of those which must last.
    explicit Covers(const QString& folder, QString keptFolder = {}, QObject* parent = nullptr);
    ~Covers() override;

    /// Hands the cover, at least `side` pixels wide where there is one, to `then`: at once when it
    /// is in memory. A cover that cannot be had is an empty image. Nothing is called once `asker`
    /// is gone.
    void ask(const QUrl& cover, int side, QObject* asker, const std::function<void(const QImage&)>& then);

    /// Fetches a cover to have it without the internet.
    void keep(const QUrl& cover);
    [[nodiscard]] bool isFetching() const { return m_fetching > 0; }
    /// While offline, covers come only from this computer.
    void setOffline(bool offline) { m_offline = offline; }

Q_SIGNALS:
    /// None is on its way any more.
    void fetched();

private:
    int m_fetching = 0;
    [[nodiscard]] QString keptFile(const QUrl& cover) const;
    /// Has `make` read the picture beside the window's own work, and hands it on.
    void take(const QUrl& address, const QPointer<QObject>& asker,
              const std::function<void(const QImage&)>& then, const std::function<QImage()>& make);

    QString m_keptFolder;
    bool m_offline = false;
    QNetworkAccessManager m_network;
    QCache<QUrl, QImage> m_known;
};

} // namespace olivia::services

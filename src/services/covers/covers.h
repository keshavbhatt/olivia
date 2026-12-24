#pragma once

#include <QCache>
#include <QImage>
#include <QNetworkAccessManager>
#include <QObject>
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
    /// `folder` is the covers' own.
    explicit Covers(const QString& folder, QObject* parent = nullptr);
    ~Covers() override;

    /// Hands the cover, at least `side` pixels wide where there is one, to `then`: at once when it
    /// is in memory. A cover that cannot be had is an empty image. Nothing is called once `asker`
    /// is gone.
    void ask(const QUrl& cover, int side, QObject* asker, const std::function<void(const QImage&)>& then);

private:
    QNetworkAccessManager m_network;
    QCache<QUrl, QImage> m_known;
};

} // namespace olivia::services

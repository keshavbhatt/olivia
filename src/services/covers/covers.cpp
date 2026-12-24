#include "services/covers/covers.h"

#include <QBuffer>
#include <QImageReader>
#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QRegularExpression>

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace olivia::services {

namespace {

constexpr qint64 kDiskBytes = 200LL * 1024 * 1024;
constexpr int kMemoryKilobytes = 48 * 1024;
constexpr qint64 kMostBytes = 8LL * 1024 * 1024;
constexpr int kMostSide = 4096;
/// Few sizes, so that one download serves every place a cover is shown at about that size.
constexpr std::array kSides{120, 240, 544, 1080};

QImage read(QNetworkReply& reply)
{
    if (reply.error() != QNetworkReply::NoError || reply.bytesAvailable() > kMostBytes) {
        return {};
    }
    QByteArray bytes = reply.readAll();
    QBuffer buffer(&bytes);
    QImageReader reader(&buffer);
    const QSize size = reader.size();
    if (size.width() > kMostSide || size.height() > kMostSide) {
        return {};
    }
    return reader.read();
}

} // namespace

QUrl coverAt(const QUrl& cover, int side)
{
    static const QRegularExpression kSize(uR"(=w\d+-h\d+)"_s);
    const auto* const enough = std::ranges::find_if(kSides, [side](int offered) { return offered >= side; });
    const QString wanted = QString::number(enough == kSides.end() ? kSides.back() : *enough);
    QString address = cover.toString(QUrl::FullyEncoded);
    address.replace(kSize, u"=w"_s + wanted + u"-h"_s + wanted);
    return QUrl(address);
}

Covers::Covers(const QString& folder, QObject* parent)
    : QObject(parent)
    , m_known(kMemoryKilobytes)
{
    auto* disk = new QNetworkDiskCache(this);
    disk->setCacheDirectory(folder);
    disk->setMaximumCacheSize(kDiskBytes);
    m_network.setCache(disk);
}

Covers::~Covers() = default;

void Covers::ask(const QUrl& cover, int side, QObject* asker, const std::function<void(const QImage&)>& then)
{
    const QUrl address = coverAt(cover, side);
    if (const QImage* known = m_known.object(address)) {
        then(*known);
        return;
    }
    if (cover.isLocalFile()) {
        const QImage image(cover.toLocalFile());
        if (!image.isNull()) {
            m_known.insert(address, new QImage(image), static_cast<int>(image.sizeInBytes() / 1024));
        }
        then(image);
        return;
    }
    if (address.scheme() != u"https"_s && address.scheme() != u"http"_s) {
        then({});
        return;
    }
    QNetworkRequest request(address);
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
    QNetworkReply* reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, address, then, asker = QPointer(asker)] {
        reply->deleteLater();
        const QImage image = read(*reply);
        if (!image.isNull()) {
            m_known.insert(address, new QImage(image), static_cast<int>(image.sizeInBytes() / 1024));
        }
        if (asker != nullptr) {
            then(image);
        }
    });
}

} // namespace olivia::services

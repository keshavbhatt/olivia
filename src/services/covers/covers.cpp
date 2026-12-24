#include "services/covers/covers.h"

#include "services/logging.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QRegularExpression>
#include <QSaveFile>

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace olivia::services {

namespace {

constexpr qint64 kDiskBytes = 200LL * 1024 * 1024;
constexpr int kMemoryKilobytes = 48 * 1024;
constexpr qint64 kMostBytes = 8LL * 1024 * 1024;
constexpr int kMostSide = 4096;
constexpr int kKeptSide = 544;
/// Few sizes, so that one download serves every place a cover is shown at about that size.
constexpr std::array kSides{120, 240, 544, 1080};

int sideFor(int side)
{
    const auto* const enough = std::ranges::find_if(kSides, [side](int offered) { return offered >= side; });
    return enough == kSides.end() ? kSides.back() : *enough;
}

/// No larger than it is shown: a scan in a music folder may be of any size.
QImage readFile(const QString& file, int side)
{
    QImageReader reader(file);
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    if (size.width() > side && size.height() > side) {
        reader.setScaledSize(size.scaled(side, side, Qt::KeepAspectRatioByExpanding));
    }
    return reader.read();
}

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
    const QString wanted = QString::number(sideFor(side));
    QString address = cover.toString(QUrl::FullyEncoded);
    address.replace(kSize, u"=w"_s + wanted + u"-h"_s + wanted);
    return QUrl(address);
}

Covers::Covers(const QString& folder, QString keptFolder, QObject* parent)
    : QObject(parent)
    , m_keptFolder(std::move(keptFolder))
    , m_known(kMemoryKilobytes)
{
    auto* disk = new QNetworkDiskCache(this);
    disk->setCacheDirectory(folder);
    disk->setMaximumCacheSize(kDiskBytes);
    m_network.setCache(disk);
}

Covers::~Covers() = default;

QString Covers::keptFile(const QUrl& cover) const
{
    const QByteArray address = coverAt(cover, kKeptSide).toEncoded();
    return m_keptFolder + u'/' +
           QString::fromLatin1(QCryptographicHash::hash(address, QCryptographicHash::Sha1).toHex());
}

void Covers::keep(const QUrl& cover)
{
    if (cover.isEmpty() || cover.isLocalFile() || m_keptFolder.isEmpty() || QFile::exists(keptFile(cover))) {
        return;
    }
    QNetworkReply* reply = m_network.get(QNetworkRequest(coverAt(cover, kKeptSide)));
    connect(reply, &QNetworkReply::finished, this, [this, reply, cover] {
        reply->deleteLater();
        const QByteArray bytes = reply->readAll();
        if (reply->error() != QNetworkReply::NoError || bytes.size() > kMostBytes ||
            !QDir().mkpath(m_keptFolder)) {
            return;
        }
        QSaveFile file(keptFile(cover));
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
            qCWarning(lcLibrary) << "a cover could not be kept:" << file.errorString();
        }
    });
}

void Covers::ask(const QUrl& cover, int side, QObject* asker, const std::function<void(const QImage&)>& then)
{
    QUrl address = coverAt(cover, side);
    if (cover.isLocalFile()) {
        address.setFragment(QString::number(sideFor(side)));
    }
    if (const QImage* known = m_known.object(address)) {
        then(*known);
        return;
    }
    if (cover.isLocalFile()) {
        const QImage image = readFile(cover.toLocalFile(), sideFor(side));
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
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute,
                         m_offline ? QNetworkRequest::AlwaysCache : QNetworkRequest::PreferCache);
    QNetworkReply* reply = m_network.get(request);
    ++m_fetching;
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, address, cover, side, then, asker = QPointer(asker)] {
                reply->deleteLater();
                QImage image = read(*reply);
                if (const QString kept = keptFile(cover); image.isNull() && QFile::exists(kept)) {
                    image = readFile(kept, sideFor(side));
                }
                if (!image.isNull()) {
                    m_known.insert(address, new QImage(image), static_cast<int>(image.sizeInBytes() / 1024));
                }
                if (asker != nullptr) {
                    then(image);
                }
                if (--m_fetching == 0) {
                    Q_EMIT fetched();
                }
            });
}

} // namespace olivia::services

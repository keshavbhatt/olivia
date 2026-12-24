#include "services/files/folder_reader.h"

#include "services/logging.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QImage>
#include <QSaveFile>

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace olivia::services {

namespace {

constexpr int kTellEvery = 500;
constexpr qsizetype kMostAtOnce = 200;
constexpr int kCoverSide = 1080;
constexpr int kCoverQuality = 90;

FileOnDisk onDisk(const QFileInfo& info)
{
    return {.path = info.absoluteFilePath(),
            .size = info.size(),
            .changed = info.lastModified().toMSecsSinceEpoch()};
}

/// Finds the cover of one file after another; many of them share one.
class CoverFinder
{
public:
    explicit CoverFinder(QString folder)
        : m_folder(std::move(folder))
    {}

    QUrl coverOf(const QString& file, const QByteArray& picture)
    {
        const QUrl kept = picture.isEmpty() ? QUrl() : keep(picture);
        return kept.isEmpty() ? besides(QFileInfo(file).absolutePath()) : kept;
    }

private:
    [[nodiscard]] QUrl keep(const QByteArray& picture) const
    {
        const QString name =
            QString::fromLatin1(QCryptographicHash::hash(picture, QCryptographicHash::Sha1).toHex()) +
            u".jpg"_s;
        const QString path = m_folder + u'/' + name;
        if (QFileInfo::exists(path)) {
            return QUrl::fromLocalFile(path);
        }
        QImage image = QImage::fromData(picture);
        if (image.isNull() || !QDir().mkpath(m_folder)) {
            return {};
        }
        if (std::max(image.width(), image.height()) > kCoverSide) {
            image = image.scaled(kCoverSide, kCoverSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        QSaveFile out(path);
        if (!out.open(QIODevice::WriteOnly) || !image.save(&out, "JPG", kCoverQuality) || !out.commit()) {
            qCWarning(lcLibrary) << "a cover could not be kept:" << out.errorString();
            return {};
        }
        return QUrl::fromLocalFile(path);
    }

    /// The picture that lies in the same folder.
    QUrl besides(const QString& folder)
    {
        if (const auto known = m_besides.constFind(folder); known != m_besides.cend()) {
            return *known;
        }
        static constexpr std::array kNames{"cover", "folder", "front", "album"};
        const QFileInfoList pictures =
            QDir(folder).entryInfoList({u"*.jpg"_s, u"*.jpeg"_s, u"*.png"_s, u"*.webp"_s}, QDir::Files);
        QUrl cover;
        for (const char* name : kNames) {
            const auto found = std::ranges::find_if(pictures, [name](const QFileInfo& one) {
                return one.completeBaseName().compare(QLatin1StringView(name), Qt::CaseInsensitive) == 0;
            });
            if (found != pictures.end()) {
                cover = QUrl::fromLocalFile(found->absoluteFilePath());
                break;
            }
        }
        m_besides.insert(folder, cover);
        return cover;
    }

    QString m_folder;
    QHash<QString, QUrl> m_besides;
};

struct Wanted
{
    FileOnDisk file;
    qint64 folder;
};

/// Lists what is in the folders; what has not changed is only noted.
QList<Wanted> listed(const ReadJob& job, const ReadNews& news, ReadResult& result)
{
    QList<Wanted> wanted;
    for (const ReadJob::Folder& folder : job.folders) {
        if (!QDir(folder.path).exists()) {
            continue;
        }
        result.there.append(folder.id);
        result.folders.append(folder.path);
        QDirIterator all(folder.path, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
                         QDirIterator::Subdirectories);
        while (all.hasNext() && !news.isStopped()) {
            const QFileInfo info = all.nextFileInfo();
            if (info.isDir()) {
                result.folders.append(info.absoluteFilePath());
            } else if (isMusicFile(info.fileName())) {
                const FileOnDisk file = onDisk(info);
                result.found.insert(file.path, folder.id);
                if (job.known.value(file.path) != file) {
                    wanted.append({file, folder.id});
                }
            }
        }
    }
    for (const QString& path : job.files) {
        const FileOnDisk file = onDisk(QFileInfo(path));
        if (job.known.value(file.path) != file) {
            wanted.append({file, 0});
        }
    }
    return wanted;
}

} // namespace

ReadResult readFolders(const ReadJob& job, const ReadNews& news)
{
    ReadResult result;
    const QList<Wanted> wanted = listed(job, news, result);
    news.total(wanted.size());
    CoverFinder covers(job.covers);
    QList<FileRead> read;
    QElapsedTimer sinceTold;
    sinceTold.start();
    for (qsizetype i = 0; i < wanted.size() && !news.isStopped(); ++i) {
        const Wanted& one = wanted.at(i);
        if (std::optional<Tags> tags = readTags(one.file.path)) {
            const QUrl cover = covers.coverOf(one.file.path, std::exchange(tags->picture, {}));
            read.append({.file = one.file, .folder = one.folder, .tags = *tags, .cover = cover});
        } else {
            result.refused.append(one.file.path);
        }
        if (sinceTold.elapsed() >= kTellEvery || read.size() >= kMostAtOnce || i + 1 == wanted.size()) {
            news.read(std::exchange(read, {}), i + 1);
            sinceTold.restart();
        }
    }
    result.stopped = news.isStopped();
    return result;
}

} // namespace olivia::services

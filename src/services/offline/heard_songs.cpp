#include "services/offline/heard_songs.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace olivia::services {

namespace {

// The player library chooses how to write by the last part of the name.
const QString kPart = u".part.mka"_s;
const QString kWhole = u".mka"_s;

} // namespace

HeardSongs::HeardSongs(QString folder, QObject* parent)
    : QObject(parent)
    , m_folder(std::move(folder))
    , m_quality(u"best"_s)
{}

HeardSongs::~HeardSongs() = default;

QString HeardSongs::fileOf(const QString& songId) const
{
    // An id is letters, digits, - and _; anything else never becomes a path.
    static const QRegularExpression kOther(u"[^A-Za-z0-9_-]"_s);
    return m_folder + u'/' + QString(songId).remove(kOther) + u'.' + m_quality;
}

void HeardSongs::setMost(qint64 bytes)
{
    m_most = bytes;
    tidy();
}

bool HeardSongs::has(const QString& songId) const
{
    return QFile::exists(fileOf(songId) + kWhole);
}

QString HeardSongs::use(const QString& songId) const
{
    QFile file(fileOf(songId) + kWhole);
    if (!file.open(QIODevice::ReadWrite | QIODevice::ExistingOnly)) {
        return {};
    }
    file.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
    return file.fileName();
}

QString HeardSongs::placeFor(const QString& songId) const
{
    if (m_most <= 0 || has(songId) || !QDir().mkpath(m_folder)) {
        return {};
    }
    return fileOf(songId) + kPart;
}

void HeardSongs::take(const QString& place, bool whole)
{
    const QString file = place.chopped(kPart.size()) + kWhole;
    if (!whole || m_most <= 0 || QFile::exists(file) || !QFile::rename(place, file)) {
        QFile::remove(place);
        return;
    }
    tidy();
}

void HeardSongs::discard(const QString& songId)
{
    if (QFile::remove(fileOf(songId) + kWhole)) {
        tidy();
    }
}

void HeardSongs::empty()
{
    QDir(m_folder).removeRecursively();
    tidy();
}

void HeardSongs::tidy()
{
    m_bytes = 0;
    // The latest first.
    const QFileInfoList files = QDir(m_folder).entryInfoList(QDir::Files, QDir::Time);
    for (const QFileInfo& file : files) {
        const bool isPart = file.fileName().endsWith(kPart);
        if (isPart && file.lastModified().secsTo(QDateTime::currentDateTime()) < 60) {
            continue; // being written
        }
        if (isPart || m_bytes + file.size() > m_most) {
            QFile::remove(file.filePath());
        } else {
            m_bytes += file.size();
        }
    }
    Q_EMIT changed();
}

} // namespace olivia::services

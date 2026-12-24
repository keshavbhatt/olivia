#include "services/engine/engine_release.h"

#include <QRegularExpression>
#include <QVersionNumber>

using namespace Qt::StringLiterals;

namespace olivia::services::engine_release {

QUrl home()
{
    return QUrl(u"https://github.com/yt-dlp/yt-dlp/releases"_s);
}

QString fileName(const QString& cpu)
{
    if (cpu == u"x86_64"_s) {
        return u"yt-dlp_linux"_s;
    }
    return cpu == u"arm64"_s ? u"yt-dlp_linux_aarch64"_s : QString();
}

QUrl latestUrl(const QUrl& home)
{
    return QUrl(home.toString() + u"/latest"_s);
}

QUrl fileUrl(const QUrl& home, const QString& version, const QString& file)
{
    return QUrl(home.toString() + u"/download/"_s + version + u'/' + file);
}

QUrl sumsUrl(const QUrl& home, const QString& version)
{
    return fileUrl(home, version, u"SHA2-256SUMS"_s);
}

QString versionFrom(const QUrl& release)
{
    static const QRegularExpression kTag(u"/tag/(\\d{4}\\.\\d{1,2}\\.\\d{1,2}(?:\\.\\d+)?)$"_s);
    return kTag.match(release.path()).captured(1);
}

QByteArray sumFor(const QByteArray& sums, const QString& file)
{
    constexpr qsizetype kSumLength = 64;
    const QList<QByteArray> lines = sums.split('\n');
    for (const QByteArray& line : lines) {
        const QList<QByteArray> parts = line.simplified().split(' ');
        if (parts.size() == 2 && parts.last() == file.toUtf8() && parts.first().size() == kSumLength) {
            return parts.first().toLower();
        }
    }
    return {};
}

bool isNewer(const QString& version, const QString& than)
{
    return QVersionNumber::fromString(version) > QVersionNumber::fromString(than);
}

} // namespace olivia::services::engine_release

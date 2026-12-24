#include "services/catalogue/links.h"

#include "services/library/playlist_import.h"

#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>

using namespace Qt::StringLiterals;

namespace olivia::services {

std::optional<Link> linkIn(const QString& text)
{
    QString address = text.trimmed();
    if (address.contains(u' ')) {
        return std::nullopt;
    }
    if (!address.contains(u"://"_s)) {
        address.prepend(u"https://"_s);
    }
    const QUrl url(address);
    QString host = url.host().toLower();
    for (const QStringView start : {u"www.", u"m.", u"music."}) {
        if (host.startsWith(start)) {
            host = host.mid(start.size());
        }
    }
    const QStringList path = url.path().split(u'/', Qt::SkipEmptyParts);
    const QString first = path.value(0);
    const bool isShort = host == "youtu.be"_L1;
    if ((!isShort && host != "youtube.com"_L1) || path.isEmpty()) {
        return std::nullopt;
    }
    const QString song = isShort                                      ? first
                         : first == "watch"_L1                        ? QUrlQuery(url).queryItemValue(u"v"_s)
                         : first == "shorts"_L1 || first == "live"_L1 ? path.value(1)
                                                                      : QString();
    static const QRegularExpression kSong(uR"(^[A-Za-z0-9_-]{11}$)"_s);
    if (kSong.match(song).hasMatch()) {
        return Link{.id = song};
    }
    if (const QString list = playlistPageOf(address); !list.isEmpty()) {
        return Link{.page = core::Kind::Playlist, .id = list};
    }
    static const QRegularExpression kPage(uR"(^[A-Za-z0-9_-]{8,80}$)"_s);
    const QString page = path.value(1);
    if (!kPage.match(page).hasMatch()) {
        return std::nullopt;
    }
    if (page.startsWith(u"UC"_s) && (first == "channel"_L1 || first == "browse"_L1)) {
        return Link{.page = core::Kind::Artist, .id = page};
    }
    if (first == "browse"_L1 && page.startsWith(u"MPRE"_s)) {
        return Link{.page = core::Kind::Album, .id = page};
    }
    if (first == "browse"_L1 && page.startsWith(u"VL"_s)) {
        return Link{.page = core::Kind::Playlist, .id = page};
    }
    return std::nullopt;
}

} // namespace olivia::services

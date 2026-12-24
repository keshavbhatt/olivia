#include "services/radio/stations.h"

#include <QCoreApplication>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::services {

namespace {

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::services::Station", text);
}

} // namespace

core::Song Station::song() const
{
    core::Song song;
    song.id = id;
    song.title = name;
    return song;
}

QList<Station> stations()
{
    return {
        {.id = u"radio:paradise"_s,
         .name = u"Radio Paradise"_s,
         .line = words("A mix of everything, United States"),
         .url = QUrl(u"https://stream.radioparadise.com/mp3-128"_s),
         .kbps = 128},
        {.id = u"radio:paradise-mellow"_s,
         .name = u"Radio Paradise Mellow"_s,
         .line = words("Calm, United States"),
         .url = QUrl(u"https://stream.radioparadise.com/mellow-128"_s),
         .kbps = 128},
        {.id = u"radio:fip"_s,
         .name = u"FIP"_s,
         .line = words("A mix of everything, France"),
         .url = QUrl(u"https://icecast.radiofrance.fr/fip-midfi.mp3"_s),
         .kbps = 128},
        {.id = u"radio:fip-jazz"_s,
         .name = u"FIP Jazz"_s,
         .line = words("Jazz, France"),
         .url = QUrl(u"https://icecast.radiofrance.fr/fipjazz-midfi.mp3"_s),
         .kbps = 128},
        {.id = u"radio:fip-world"_s,
         .name = u"FIP Monde"_s,
         .line = words("Music of the world, France"),
         .url = QUrl(u"https://icecast.radiofrance.fr/fipworld-midfi.mp3"_s),
         .kbps = 128},
        {.id = u"radio:swiss-classic"_s,
         .name = u"Radio Swiss Classic"_s,
         .line = words("Classical, Switzerland"),
         .url = QUrl(u"https://stream.srg-ssr.ch/m/rsc_de/mp3_128"_s),
         .kbps = 128},
        {.id = u"radio:swiss-jazz"_s,
         .name = u"Radio Swiss Jazz"_s,
         .line = words("Jazz and soul, Switzerland"),
         .url = QUrl(u"https://stream.srg-ssr.ch/m/rsj/mp3_128"_s),
         .kbps = 128},
        {.id = u"radio:swiss-pop"_s,
         .name = u"Radio Swiss Pop"_s,
         .line = words("Pop, Switzerland"),
         .url = QUrl(u"https://stream.srg-ssr.ch/m/rsp/mp3_128"_s),
         .kbps = 128},
        {.id = u"radio:kexp"_s,
         .name = u"KEXP"_s,
         .line = words("Indie, United States"),
         .url = QUrl(u"https://kexp.streamguys1.com/kexp160.aac"_s),
         .kbps = 160},
        {.id = u"radio:nts-1"_s,
         .name = u"NTS 1"_s,
         .line = words("Electronic and more, United Kingdom"),
         .url = QUrl(u"https://stream-relay-geo.ntslive.net/stream"_s),
         .kbps = 256},
        {.id = u"radio:wfmu"_s,
         .name = u"WFMU"_s,
         .line = words("Whatever the host likes, United States"),
         .url = QUrl(u"https://stream0.wfmu.org/freeform-128k"_s),
         .kbps = 128},
    };
}

Station station(const QString& id)
{
    const QList<Station> all = stations();
    const auto found = std::ranges::find(all, id, &Station::id);
    return found == all.end() ? Station() : *found;
}

} // namespace olivia::services

#include "services/files/tags.h"

#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>
#include <array>
#include <fileref.h>
#include <tfile.h>
#include <tpropertymap.h>
#include <tvariant.h>

using namespace Qt::StringLiterals;

namespace olivia::services {

namespace {

constexpr std::array kSuffixes{"mp3",  "flac", "ogg", "oga", "opus", "m4a", "m4b", "aac", "wav", "aif",
                               "aiff", "wma",  "ape", "wv",  "mpc",  "tta", "spx", "dsf", "dff"};
constexpr qsizetype kMostPicture = 16LL * 1024 * 1024;

QString text(const TagLib::String& words)
{
    return QString::fromStdString(words.to8Bit(true)).trimmed();
}

QStringList all(const TagLib::PropertyMap& tags, const char* name)
{
    QStringList values;
    const auto found = tags.find(name);
    if (found == tags.end()) {
        return values;
    }
    for (const TagLib::String& value : found->second) {
        if (const QString words = text(value); !words.isEmpty()) {
            values.append(words);
        }
    }
    return values;
}

/// "3" and "3/12" are both the third.
int number(const TagLib::PropertyMap& tags, const char* name)
{
    return all(tags, name).value(0).section(u'/', 0, 0).toInt();
}

QByteArray pictureIn(const TagLib::FileRef& file)
{
    const TagLib::List<TagLib::VariantMap> pictures = file.complexProperties("PICTURE");
    QByteArray first;
    for (const TagLib::VariantMap& picture : pictures) {
        const TagLib::ByteVector bytes = picture.value("data").toByteVector();
        if (bytes.isEmpty() || bytes.size() > kMostPicture) {
            continue;
        }
        const QByteArray copy(bytes.data(), static_cast<qsizetype>(bytes.size()));
        if (picture.value("pictureType").toString() == "Front Cover") {
            return copy;
        }
        if (first.isEmpty()) {
            first = copy;
        }
    }
    return first;
}

/// "04 - Mira Vale - Fernlight" and "04. Fernlight" name a song too.
void readName(const QString& file, Tags& tags)
{
    static const QRegularExpression kNumber(uR"(^\s*(\d{1,3})\s*[-._)\s]\s*(?=\S))"_s);
    QString name = QFileInfo(file).completeBaseName();
    const QString whole = name;
    if (const QRegularExpressionMatch match = kNumber.match(name); match.hasMatch()) {
        name.remove(0, match.capturedLength());
        tags.track = tags.track == 0 ? match.captured(1).toInt() : tags.track;
    }
    name.replace(u'_', u' ');
    const qsizetype between = name.indexOf(u" - "_s);
    if (between > 0 && tags.artists.isEmpty()) {
        tags.artists = {name.first(between).trimmed()};
        name = name.sliced(between + 3);
    }
    tags.title = name.trimmed().isEmpty() ? whole : name.trimmed();
}

} // namespace

std::optional<Tags> readTags(const QString& file)
{
#ifdef Q_OS_WIN
    const TagLib::FileRef music(reinterpret_cast<const wchar_t*>(file.utf16()));
#else
    const TagLib::FileRef music(QFile::encodeName(file).constData());
#endif
    // Any file with the right ending opens; only one with sound in it has a rate.
    if (music.isNull() || !music.file()->isValid() || music.audioProperties() == nullptr ||
        music.audioProperties()->sampleRate() <= 0) {
        return std::nullopt;
    }
    const TagLib::PropertyMap map = music.properties();
    Tags tags{.title = all(map, "TITLE").value(0),
              .artists = all(map, "ARTIST"),
              .album = all(map, "ALBUM").value(0),
              .albumArtist = all(map, "ALBUMARTIST").value(0),
              .disc = number(map, "DISCNUMBER"),
              .track = number(map, "TRACKNUMBER"),
              .length = std::chrono::seconds(music.audioProperties()->lengthInSeconds()),
              .picture = pictureIn(music)};
    if (tags.title.isEmpty()) {
        readName(file, tags);
    }
    return tags;
}

QStringList musicFilePatterns()
{
    QStringList patterns;
    for (const char* suffix : kSuffixes) {
        patterns.append(u"*."_s + QString::fromLatin1(suffix));
    }
    return patterns;
}

bool isMusicFile(const QString& file)
{
    const QString suffix = QFileInfo(file).suffix().toLower();
    return std::ranges::any_of(kSuffixes,
                               [&suffix](const char* one) { return suffix == QLatin1StringView(one); });
}

} // namespace olivia::services

#pragma once

#include "fake_sounds.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>

#include <attachedpictureframe.h>
#include <id3v2tag.h>
#include <tpropertymap.h>
#include <wavfile.h>

/// What a test writes into a music file.
struct WrittenTags
{
    QString title{};
    QString artist{};
    QString album{};
    QString albumArtist{};
    int track = 0;
    QColor cover{};
};

/// Writes a short tone with its names, and says whether it could.
inline bool writeMusic(const QString& path, const WrittenTags& tags, double seconds = 1)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(tone(seconds)) <= 0) {
        return false;
    }
    file.close();
    TagLib::RIFF::WAV::File music(QFile::encodeName(path).constData());
    TagLib::PropertyMap map;
    const auto put = [&map](const char* name, const QString& value) {
        if (!value.isEmpty()) {
            map.insert(name, TagLib::StringList(TagLib::String(value.toStdString(), TagLib::String::UTF8)));
        }
    };
    put("TITLE", tags.title);
    put("ARTIST", tags.artist);
    put("ALBUM", tags.album);
    put("ALBUMARTIST", tags.albumArtist);
    put("TRACKNUMBER", tags.track > 0 ? QString::number(tags.track) : QString());
    music.setProperties(map);
    if (tags.cover.isValid()) {
        QImage image(64, 64, QImage::Format_RGB32);
        image.fill(tags.cover);
        QByteArray bytes;
        QBuffer buffer(&bytes);
        image.save(&buffer, "PNG");
        auto* picture = new TagLib::ID3v2::AttachedPictureFrame;
        picture->setMimeType("image/png");
        picture->setType(TagLib::ID3v2::AttachedPictureFrame::FrontCover);
        picture->setPicture(TagLib::ByteVector(bytes.constData(), static_cast<unsigned int>(bytes.size())));
        music.ID3v2Tag()->addFrame(picture);
    }
    return music.save();
}

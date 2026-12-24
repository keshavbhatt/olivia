#include "ui/parts/lyrics_line.h"

#include "core/music/lyrics.h"
#include "services/lyrics/song_lyrics.h"
#include "services/playback/playback.h"
#include "tk/ui/style.h"
#include "tk/ui/tokens.h"

#include <QPainter>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::Player;
using services::SongLyrics;

namespace {

constexpr int kText = 17;
constexpr int kRows = 2;
/// A line that is still too long gets this share of the size.
constexpr double kLess = 0.8;

} // namespace

LyricsLine::LyricsLine(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
{
    setObjectName(u"lyricsLine"_s);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    const Player& player = music.playback.player();
    connect(&player, &Player::songChanged, this, &LyricsLine::look);
    connect(&player, &Player::positionChanged, this, &LyricsLine::refresh);
    connect(&music.lyrics, &SongLyrics::changed, this, &LyricsLine::refresh);
}

LyricsLine::~LyricsLine() = default;

QSize LyricsLine::sizeHint() const
{
    QFont font = tk::ui::font(tk::ui::Role::BodyStrong);
    font.setPixelSize(tk::ui::scaled(kText));
    return {0, (QFontMetrics(font).lineSpacing() * kRows) + tk::ui::gap::tight()};
}

void LyricsLine::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    look();
}

void LyricsLine::look()
{
    const core::Song& song = m_music.playback.player().song();
    if (isVisible() && !song.id.isEmpty()) {
        m_music.lyrics.look(song);
    }
    refresh();
}

void LyricsLine::refresh()
{
    const Player& player = m_music.playback.player();
    const QString& song = player.song().id;
    QString words;
    bool sung = false;
    switch (m_music.lyrics.state(song)) {
    case SongLyrics::State::Unknown:
        break;
    case SongLyrics::State::Looking:
        words = tr("Looking for the lyrics...");
        break;
    case SongLyrics::State::None:
        words = m_music.lyrics.lyrics(song).instrumental ? tr("This song has no words.")
                                                         : tr("No lyrics found for this song.");
        break;
    case SongLyrics::State::Offline:
        words = tr("Its lyrics are not kept here, and Olivia is offline.");
        break;
    case SongLyrics::State::Failed:
        words = tr("The lyrics could not be looked up right now.");
        break;
    case SongLyrics::State::Found: {
        const core::Lyrics& lyrics = m_music.lyrics.lyrics(song);
        if (!lyrics.timed) {
            words = tr("These lyrics have no times, so they do not follow the song.");
            break;
        }
        sung = true;
        const qsizetype line = core::lineAt(lyrics, player.position());
        words = line >= 0 ? lyrics.lines.at(line).words : QString();
        if (words.isEmpty()) {
            words = u"\u266A"_s;
        }
        break;
    }
    }
    if (words == m_words && sung == m_sung) {
        return;
    }
    m_words = words;
    m_sung = sung;
    setAccessibleName(words);
    update();
}

void LyricsLine::paintEvent(QPaintEvent* /*event*/)
{
    using namespace tk::ui;
    QPainter p(this);
    constexpr int kFlags = static_cast<int>(Qt::AlignCenter) | static_cast<int>(Qt::TextWordWrap);
    QFont font = tk::ui::font(m_sung ? Role::BodyStrong : Role::Small);
    if (m_sung) {
        font.setPixelSize(scaled(kText));
        if (QFontMetrics(font).boundingRect(rect(), kFlags, m_words).height() > height()) {
            font.setPixelSize(static_cast<int>(font.pixelSize() * kLess));
        }
    }
    p.setFont(font);
    p.setPen(m_sung ? tokens().text : tokens().muted);
    p.drawText(rect(), kFlags, m_words);
}

} // namespace olivia::ui

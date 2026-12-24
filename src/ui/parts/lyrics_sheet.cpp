#include "ui/parts/lyrics_sheet.h"

#include "services/lyrics/song_lyrics.h"
#include "tk/ui/fields.h"
#include "tk/ui/lists.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/time_text.h"

#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::ui {

using services::FoundLyrics;
using services::LyricsError;
using tk::ui::State;

namespace {

constexpr int kWidth = 520;
constexpr auto kTyping = 600ms;
constexpr qsizetype kMostRows = 6;
constexpr auto kSameLength = 3s;

QString lineOf(const FoundLyrics& found)
{
    QStringList parts{found.artist};
    if (!found.album.isEmpty() && found.album != found.title) {
        parts.append(found.album);
    }
    if (found.length > 0s) {
        parts.append(timeText(found.length));
    }
    return QString(
        parts.join(u", "_s) + u". "_s +
        (found.lyrics.timed ? LyricsSheet::tr("Follow the song") : LyricsSheet::tr("Without times")));
}

} // namespace

LyricsSheet::LyricsSheet(const Music& music, const core::Song& song, QWidget* parent)
    : Sheet(tr("Search for lyrics"), parent)
    , m_music(music)
    , m_song(song)
    , m_words(tk::ui::searchField(tr("Song and artist")))
    , m_list(new QWidget)
    , m_line(new tk::ui::StatusLine(State::Busy, {}))
{
    setObjectName(u"lyricsSheet"_s);
    setWidthPx(kWidth);
    m_words->setObjectName(u"lyricsWords"_s);
    auto* rows = new QVBoxLayout(m_list);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(tk::ui::gap::tight());
    body()->addWidget(m_words);
    body()->addWidget(m_line);
    body()->addWidget(m_list);
    QPushButton* useThese = setFoot(tr("Use these")).primary;
    useThese->setObjectName(u"useLyrics"_s);
    useThese->setEnabled(false);
    connect(useThese, &QPushButton::clicked, this, &LyricsSheet::use);

    m_typing.setSingleShot(true);
    m_typing.setInterval(kTyping);
    connect(&m_typing, &QTimer::timeout, this, &LyricsSheet::search);
    connect(m_words, &QLineEdit::textEdited, &m_typing, qOverload<>(&QTimer::start));
    connect(m_words, &QLineEdit::returnPressed, this, &LyricsSheet::search);
    connect(m_line, &tk::ui::StatusLine::actionTriggered, this, [this] {
        m_asked.clear();
        search();
    });
    m_words->setText(QString(song.title + u' ' + song.artistNames()).trimmed());
    search();
}

LyricsSheet::~LyricsSheet() = default;

void LyricsSheet::tell(State state, const QString& words)
{
    m_line->setState(state);
    m_line->setText(words);
    m_line->setAction(state == State::Error ? tr("Try again") : QString());
    m_line->setVisible(!words.isEmpty());
}

void LyricsSheet::search()
{
    m_typing.stop();
    const QString words = m_words->text().simplified();
    if (words.isEmpty() || words == m_asked) {
        return;
    }
    m_asked = words;
    onFound({});
    tell(State::Busy, tr("Looking for lyrics..."));
    m_music.lyrics.search(words).then(
        this, [this, asked = ++m_searches](const services::LyricsAnswer& answer) {
            if (asked != m_searches) {
                return;
            }
            onFound(answer);
            if (answer.error == LyricsError::None) {
                tell(State::Note, answer.found.isEmpty() ? tr("Nothing found. Try fewer words.") : QString());
            } else {
                tell(State::Error, answer.error == LyricsError::Offline
                                       ? tr("No internet connection.")
                                       : tr("The lyrics service did not answer. Try again later."));
                m_asked.clear();
            }
        });
}

void LyricsSheet::onFound(const services::LyricsAnswer& answer)
{
    for (tk::ui::ListRow* row : std::exchange(m_rows, {})) {
        row->hide();
        row->deleteLater();
    }
    // Those of this recording's length first: their times fit.
    m_found = answer.found;
    m_found.removeIf([](const FoundLyrics& found) { return found.lyrics.isEmpty(); });
    std::ranges::stable_sort(m_found, {}, [this](const FoundLyrics& found) {
        return std::pair(std::chrono::abs(found.length - m_song.length) > kSameLength, !found.lyrics.timed);
    });
    m_found.resize(std::min(m_found.size(), kMostRows));
    for (const FoundLyrics& found : std::as_const(m_found)) {
        auto* row = new tk::ui::ListRow(found.title);
        row->setLeadingIcon(u"mic-vocal"_s);
        row->setNote(lineOf(found));
        row->setClickable(true);
        connect(row, &tk::ui::ListRow::clicked, this,
                [this, index = static_cast<int>(m_rows.size())] { choose(index); });
        m_list->layout()->addWidget(row);
        m_rows.append(row);
    }
    m_list->setVisible(!m_rows.isEmpty());
    choose(m_rows.isEmpty() ? -1 : 0);
}

void LyricsSheet::choose(int index)
{
    m_chosen = index;
    for (int i = 0; i < m_rows.size(); ++i) {
        m_rows.at(i)->setSelected(i == index);
    }
    primaryButton()->setEnabled(index >= 0);
}

void LyricsSheet::use()
{
    if (m_chosen >= 0) {
        m_music.lyrics.choose(m_song, m_found.at(m_chosen).lyrics);
        finish(true);
    }
}

void openLyricsSearch(const Music& music, const core::Song& song, QWidget* window)
{
    (new LyricsSheet(music, song, window))->open(window);
}

} // namespace olivia::ui

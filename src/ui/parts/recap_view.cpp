#include "ui/parts/recap_view.h"

#include "services/playback/playback.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/parts/card_grid.h"
#include "ui/parts/cover.h"
#include "ui/parts/shelf.h"
#include "ui/parts/song_list.h"
#include "ui/parts/song_row.h"

#include <QHBoxLayout>
#include <QHelpEvent>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kBars = 96;
constexpr int kBarCorner = 4;
constexpr int kHuge = 60;
constexpr int kFirstCover = 150;
/// Under this width the two cards stand one above the other.
constexpr int kSideBySide = 690;

/// One bar for each day or month, the highest in the colour of the record.
class Bars : public QWidget
{
public:
    Bars(const core::Recap& recap, core::Span span)
        : m_recap(recap)
        , m_span(span)
    {
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }
    [[nodiscard]] QSize sizeHint() const override { return {0, tk::ui::scaled(kBars)}; }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        const tk::ui::Tokens& t = tk::ui::tokens();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        const double corner = tk::ui::scaled(kBarCorner);
        for (int i = 0; i < count(); ++i) {
            QRectF bar = place(i);
            const double part = m_recap.most < 0
                                    ? 0.0
                                    : static_cast<double>(m_recap.parts.at(i).count()) /
                                          static_cast<double>(m_recap.parts.at(m_recap.most).count());
            bar.setTop(bar.bottom() - std::max(bar.height() * part, corner));
            // Round at its top only.
            QPainterPath path;
            path.setFillRule(Qt::WindingFill);
            path.addRoundedRect(bar, corner, corner);
            path.addRect(bar.adjusted(0, corner, 0, 0));
            p.fillPath(path, i == m_recap.most ? t.accentStrong : t.track);
        }
    }

    bool event(QEvent* event) override
    {
        if (event->type() != QEvent::ToolTip) {
            return QWidget::event(event);
        }
        const auto* help = static_cast<QHelpEvent*>(event);
        for (int i = 0; i < count(); ++i) {
            if (place(i).contains(help->pos())) {
                const QLocale locale;
                const QString name = m_span == core::Span::Month ? locale.standaloneDayName(i + 1)
                                                                 : locale.standaloneMonthName(i + 1);
                QToolTip::showText(help->globalPos(), name + u", "_s + hoursText(m_recap.parts.at(i)), this);
                return true;
            }
        }
        QToolTip::hideText();
        return true;
    }

private:
    [[nodiscard]] int count() const { return static_cast<int>(m_recap.parts.size()); }
    [[nodiscard]] QRectF place(int index) const
    {
        const double gap = tk::ui::gap::small();
        const double wide = (width() - (gap * (count() - 1))) / count();
        return {(wide + gap) * index, 0, wide, static_cast<double>(height())};
    }

    core::Recap m_recap;
    core::Span m_span;
};

/// A number that is read from across the room.
class HugeLabel : public tk::ui::ElidedLabel
{
public:
    explicit HugeLabel(const QString& text)
        : ElidedLabel(text)
    {
        refit();
        connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, &HugeLabel::refit);
    }

private:
    void refit()
    {
        QFont font = tk::ui::font(tk::ui::Role::Title);
        font.setPixelSize(tk::ui::scaled(kHuge));
        font.setWeight(QFont::ExtraBold);
        setFont(font);
    }
};

QLabel* muted(const QString& text)
{
    return tk::ui::label(text, tk::ui::Role::Body, tk::ui::Tone::Muted);
}

QString mostlyOn(const core::Recap& recap, core::Span span)
{
    if (span == core::Span::Year) {
        return RecapView::tr("Most of all in %1.").arg(QLocale().standaloneMonthName(recap.most + 1));
    }
    const QStringList days{
        RecapView::tr("Most of all on Mondays."),    RecapView::tr("Most of all on Tuesdays."),
        RecapView::tr("Most of all on Wednesdays."), RecapView::tr("Most of all on Thursdays."),
        RecapView::tr("Most of all on Fridays."),    RecapView::tr("Most of all on Saturdays."),
        RecapView::tr("Most of all on Sundays.")};
    return days.value(recap.most);
}

QString timesText(int times)
{
    return times == 1 ? RecapView::tr("once") : RecapView::tr("%1 times").arg(QLocale().toString(times));
}

} // namespace

QString hoursText(std::chrono::milliseconds time)
{
    using namespace std::chrono;
    const auto all = duration_cast<minutes>(time + 30s).count();
    if (all < 60) {
        return all == 1 ? RecapView::tr("1 minute") : RecapView::tr("%1 minutes").arg(all);
    }
    const auto whole = duration_cast<hours>(time + 30min).count();
    return whole == 1 ? RecapView::tr("1 hour") : RecapView::tr("%1 hours").arg(QLocale().toString(whole));
}

RecapView::RecapView(const Music& music, const core::Recap& recap, core::Span span, const QString& name,
                     For use, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_span(span)
    , m_use(use)
    , m_cards(new QHBoxLayout)
{
    using namespace tk::ui;
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::groups());
    if (use == For::Picture) {
        column->setContentsMargins(pad::page(), pad::page(), pad::page(), pad::page());
        auto* head = new PageHead(tr("My music, %1").arg(name));
        head->setSubtitle(tr("Heard with Olivia"));
        column->addWidget(head);
    }
    m_cards->setSpacing(gap::groups());
    m_cards->addWidget(makeListened(recap), 8);
    if (!recap.topSongs.isEmpty()) {
        m_cards->addWidget(makeFirst(recap.topSongs.first()), 7);
    }
    column->addLayout(m_cards);
    column->addWidget(makeSongs(recap.topSongs));
    column->addWidget(makeArtists(recap.topArtists));
}

RecapView::~RecapView() = default;

void RecapView::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    m_cards->setDirection(width() < tk::ui::scaled(kSideBySide) ? QBoxLayout::TopToBottom
                                                                : QBoxLayout::LeftToRight);
}

QWidget* RecapView::makeListened(const core::Recap& recap)
{
    auto* card = new tk::ui::Card;
    const QLocale locale;
    const QString songs = recap.songs == 1 ? tr("1 song") : tr("%1 songs").arg(locale.toString(recap.songs));
    const QString by =
        recap.artists == 1 ? tr("by 1 artist") : tr("by %1 artists").arg(locale.toString(recap.artists));
    auto* what = new tk::ui::Paragraph(songs + u' ' + by + u". "_s + mostlyOn(recap, m_span));
    tk::ui::setTone(what, tk::ui::Tone::Muted);
    card->body()->addWidget(muted(m_use == For::Picture ? tr("Listened for") : tr("You listened for")));
    card->body()->addWidget(new HugeLabel(hoursText(recap.length)));
    card->body()->addWidget(what);
    card->body()->addStretch();
    card->body()->addWidget(new Bars(recap, m_span));
    return card;
}

QWidget* RecapView::makeFirst(const core::Recap::TopSong& first)
{
    using namespace tk::ui;
    auto* card = new Card;
    auto* cover = new Cover(m_music.covers, kFirstCover);
    cover->setCover(first.song.cover);
    auto* title = new Paragraph(first.song.title);
    setRole(title, Role::Heading);
    auto* artist = new ElidedLabel(first.song.artistNames());
    auto* times =
        new ElidedLabel(first.times == 1 ? tr("Played once") : tr("Played %1").arg(timesText(first.times)));
    for (ElidedLabel* line : {artist, times}) {
        setRole(line, Role::Small);
        setTone(line, Tone::Muted);
    }
    auto* words = new QVBoxLayout;
    words->setSpacing(gap::tight());
    words->addStretch();
    words->addWidget(title);
    words->addWidget(artist);
    words->addWidget(times);
    words->addStretch();
    auto* row = new QHBoxLayout;
    row->setSpacing(gap::groups());
    row->addWidget(cover);
    row->addLayout(words, 1);
    card->body()->addWidget(
        muted(m_span == core::Span::Year ? tr("Song of the year") : tr("Song of the month")));
    card->body()->addLayout(row);
    card->body()->addStretch();
    return card;
}

QWidget* RecapView::makeSongs(const QList<core::Recap::TopSong>& songs)
{
    auto* part = new QWidget;
    auto* column = new QVBoxLayout(part);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(tk::ui::gap::items());
    column->addWidget(new ShelfHead(tr("Top songs")));
    const auto line = [](const core::Recap::TopSong& one) {
        return one.song.artistNames() + u", "_s + timesText(one.times);
    };
    if (m_use == For::Picture) {
        for (qsizetype i = 0; i < songs.size(); ++i) {
            auto* row =
                new SongRow(m_music.covers, songs.at(i).song, SongRow::Look::Ranked, static_cast<int>(i) + 1);
            row->setLine(line(songs.at(i)));
            column->addWidget(row);
        }
        return part;
    }
    QList<core::Song> all;
    QHash<QString, QString> lines;
    for (const core::Recap::TopSong& one : songs) {
        all.append(one.song);
        lines.insert(one.song.id, line(one));
    }
    auto* list = new SongList(m_music, SongList::Look::Ranks);
    list->setLines(lines);
    list->setSongs(all);
    connect(list, &SongList::songClicked, this,
            [this, all](int index) { m_music.playback.play(all.at(index)); });
    column->addWidget(list);
    return part;
}

QWidget* RecapView::makeArtists(const QList<core::Recap::TopArtist>& artists)
{
    QList<core::Card> cards;
    for (const core::Recap::TopArtist& one : artists) {
        cards.append({.kind = core::Kind::Artist,
                      .id = one.artist.id,
                      .title = one.artist.name,
                      .line = hoursText(one.length),
                      .lineShown = true,
                      .picture = one.picture});
    }
    auto* part = new QWidget;
    auto* column = new QVBoxLayout(part);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(tk::ui::gap::items());
    column->addWidget(new ShelfHead(tr("Top artists")));
    column->addWidget(
        new CardGrid(m_music, cards, m_use == For::Picture ? CardGrid::Rows::One : CardGrid::Rows::All));
    return part;
}

} // namespace olivia::ui

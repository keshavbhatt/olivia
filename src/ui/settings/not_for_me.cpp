#include "ui/settings/not_for_me.h"

#include "services/library/library.h"
#include "tk/ui/buttons.h"
#include "tk/ui/lists.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/song_row.h"

#include <QCoreApplication>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kWidth = 460;

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::Settings", text);
}

/// The row leaves at once, and the focus goes on to the next one.
QPushButton* allowButton(const QString& what)
{
    QPushButton* allow = tk::ui::button(words("Allow"), tk::ui::Kind::Default, tk::ui::Size::Small);
    allow->setAccessibleName(words("Allow %1").arg(what));
    return allow;
}

QWidget* makeRows(const Music& music)
{
    using namespace tk::ui;
    services::Library& library = music.library;
    auto* list = new QWidget;
    auto* rows = new QVBoxLayout(list);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(gap::tight());
    const QList<core::Song> songs = library.notForMe();
    for (const core::Song& song : songs) {
        auto* row = new SongRow(music.covers, song, SongRow::Look::Narrow);
        QPushButton* allow = allowButton(song.title);
        // Queued: the click ends before its row does.
        QObject::connect(
            allow, &QPushButton::clicked, &library,
            [&library, id = song.id] { library.takeBackNotForMe(id); }, Qt::QueuedConnection);
        row->addAction(allow);
        rows->addWidget(row);
    }
    const QList<core::Card> artists = library.artistsNotForMe();
    for (const core::Card& artist : artists) {
        auto* row = new ListRow(artist.title);
        row->setLeadingIcon(u"user"_s);
        row->setNote(words("Artist"));
        QPushButton* allow = allowButton(artist.title);
        QObject::connect(
            allow, &QPushButton::clicked, &library,
            [&library, id = artist.id] { library.takeBackArtist(id); }, Qt::QueuedConnection);
        row->addAction(allow);
        rows->addWidget(row);
    }
    if (songs.isEmpty() && artists.isEmpty()) {
        rows->addWidget(label(words("Nothing is left out any more."), Role::Body, Tone::Muted));
    }
    return list;
}

} // namespace

void openNotForMe(const Music& music, tk::ui::Sheet* under)
{
    auto* sheet = new tk::ui::Sheet(words("Not for me"));
    sheet->setObjectName(u"notForMeSheet"_s);
    sheet->setWidthPx(kWidth);
    sheet->body()->addWidget(
        new tk::ui::Paragraph(words("These are never picked. You can still play them yourself.")));
    auto* rows = new QVBoxLayout;
    sheet->body()->addLayout(rows);
    const auto fill = [music, rows] {
        if (QLayoutItem* old = rows->takeAt(0)) {
            old->widget()->hide();
            old->widget()->deleteLater();
            delete old;
        }
        rows->addWidget(makeRows(music));
    };
    QObject::connect(&music.library, &services::Library::notForMeChanged, sheet, fill);
    fill();
    sheet->setCloseFoot();
    sheet->openOver(under);
}

} // namespace olivia::ui

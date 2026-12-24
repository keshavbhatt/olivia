#include "ui/support/credits_sheet.h"

#include "tk/ui/buttons.h"
#include "tk/ui/icons.h"
#include "tk/ui/lists.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QUrl>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kWidth = 480;

struct Credit
{
    const char* name;
    const char* part;
    const char* licence;
    const char* address;
};

constexpr Credit kCredits[] = {
    {.name = "Qt",
     .part = QT_TRANSLATE_NOOP("olivia::ui::Credits", "The program and its window"),
     .licence = "LGPL 3",
     .address = "https://www.qt.io"},
    {.name = "mpv",
     .part = QT_TRANSLATE_NOOP("olivia::ui::Credits", "Playing"),
     .licence = "GPL 2+",
     .address = "https://mpv.io"},
    {.name = "TagLib",
     .part = QT_TRANSLATE_NOOP("olivia::ui::Credits", "Names and covers in your files"),
     .licence = "LGPL 2.1, MPL 1.1",
     .address = "https://taglib.org"},
    {.name = "LRCLIB",
     .part = QT_TRANSLATE_NOOP("olivia::ui::Credits", "Lyrics"),
     .licence = "",
     .address = "https://lrclib.net"},
    {.name = "SponsorBlock",
     .part = QT_TRANSLATE_NOOP("olivia::ui::Credits", "Which parts of a video are not music"),
     .licence = "CC BY-NC-SA 4.0",
     .address = "https://sponsor.ajay.app"},
    {.name = "Lucide",
     .part = QT_TRANSLATE_NOOP("olivia::ui::Credits", "Icons"),
     .licence = "ISC",
     .address = "https://lucide.dev"},
};

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::Credits", text);
}

} // namespace

void openCredits(tk::ui::Sheet* about)
{
    using namespace tk::ui;
    auto* sheet = new Sheet(words("Credits"));
    sheet->setObjectName(u"creditsSheet"_s);
    sheet->setWidthPx(kWidth);
    // The highlight of a row reaches past its words, which stand in line with the text above.
    QMargins around = sheet->body()->contentsMargins();
    around -= QMargins(pad::row(), 0, pad::row(), 0);
    sheet->body()->setContentsMargins(around);
    auto* said = new QHBoxLayout;
    said->setContentsMargins(pad::row(), 0, pad::row(), 0);
    said->addWidget(new Paragraph(
        words("Olivia is made with this software and open data. Thank you to everyone behind it.")));
    sheet->body()->addLayout(said);
    auto* rows = new QVBoxLayout;
    rows->setSpacing(gap::tight());
    for (const Credit& credit : kCredits) {
        auto* row = new ListRow(QString::fromLatin1(credit.name));
        row->setNote(words(credit.part));
        row->setMeta(QString::fromLatin1(credit.licence));
        row->addAction(new Icon(u"external-link"_s, Tone::Muted, size::icon()));
        row->setClickable(true);
        const QUrl address(QString::fromLatin1(credit.address));
        row->setToolTip(plainTip(address.toDisplayString()));
        QObject::connect(row, &ListRow::clicked, sheet, [address] { QDesktopServices::openUrl(address); });
        rows->addWidget(row);
    }
    sheet->body()->addLayout(rows);
    sheet->setCloseFoot(words("Olivia itself: GPL 3 or later"));
    sheet->openOver(about);
}

} // namespace olivia::ui

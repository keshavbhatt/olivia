#include "ui/support/support_sheets.h"

#include "core/settings/settings.h"
#include "services/library/library.h"
#include "services/licensing/supporter.h"
#include "services/offline/connection.h"
#include "tk/ui/buttons.h"
#include "tk/ui/fields.h"
#include "tk/ui/icons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/parts/app_mark.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDate>
#include <QDesktopServices>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

using services::Supporter;

constexpr int kWidth = 520;
constexpr int kNarrow = 460;
constexpr int kTile = 56;

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::Support", text);
}

QString counted(const char* text, int count)
{
    return QCoreApplication::translate("olivia::ui::Support", text, nullptr, count);
}

tk::ui::Sheet* newSheet(const QString& title, const QString& name, int width)
{
    auto* sheet = new tk::ui::Sheet(title);
    sheet->setObjectName(name);
    sheet->setWidthPx(width);
    return sheet;
}

/// Olivia's icon beside some words.
QHBoxLayout* besideMark(QWidget* text, bool star)
{
    auto* line = new QHBoxLayout;
    line->setSpacing(tk::ui::gap::groups());
    auto* mark = new tk::ui::IconTile(u"headphones"_s, kTile);
    mark->setPicture(appPicture(star));
    line->addWidget(mark);
    line->addWidget(text, 1, Qt::AlignVCenter);
    return line;
}

void addPurchases(const Music& music, tk::ui::Sheet* sheet)
{
    QPushButton* purchases = tk::ui::button(words("Manage purchases"), tk::ui::Kind::Link);
    purchases->setToolTip(tk::ui::plainTip(words("Opens your browser")));
    QObject::connect(purchases, &QPushButton::clicked, sheet,
                     [&supporter = music.supporter] { QDesktopServices::openUrl(supporter.purchasesUrl()); });
    sheet->addFootLead(purchases);
}

void openThanks(const Music& music, QWidget* window)
{
    const Supporter& supporter = music.supporter;
    tk::ui::Sheet* sheet = newSheet(words("Supporter"), u"thanksSheet"_s, kNarrow);
    auto* text = new QWidget;
    auto* lines = new QVBoxLayout(text);
    lines->setContentsMargins(0, 0, 0, 0);
    lines->setSpacing(0);
    lines->addWidget(
        tk::ui::label(words("Thank you for supporting Olivia"), tk::ui::Role::Heading, tk::ui::Tone::Text));
    const QString day = QLocale().toString(supporter.since(), u"d MMMM yyyy"_s);
    const QString since = supporter.isByPass()    ? words("Since %1, with the Ktechpit Pass")
                          : supporter.isForLife() ? words("Since %1, for life")
                                                  : words("Since %1");
    lines->addWidget(tk::ui::label(since.arg(day), tk::ui::Role::Small, tk::ui::Tone::Muted));
    sheet->body()->addLayout(besideMark(text, true));
    sheet->body()->addWidget(new tk::ui::Paragraph(words("The gold star on Olivia's mark is yours.")));
    sheet->setCloseFoot();
    addPurchases(music, sheet);
    sheet->open(window);
}

/// Shows on `line` what the check says. A yes brings the thanks in the sheet's place.
void followCheck(const Music& music, tk::ui::Sheet* sheet, tk::ui::StatusLine* line, QPushButton* check)
{
    QObject::connect(check, &QPushButton::clicked, sheet, [music, line, check] {
        if (music.connection.isTurnedOff()) {
            line->setState(tk::ui::State::Warning);
            line->setText(words("Olivia works offline. Go online to check."));
        } else {
            check->setEnabled(false);
            line->setState(tk::ui::State::Busy);
            line->setText(words("Asking ktechpit.com..."));
            music.supporter.check();
        }
        line->show();
    });
    QObject::connect(
        &music.supporter, &Supporter::answered, sheet, [music, sheet, line, check](Supporter::Answer answer) {
            if (music.supporter.isSupporter()) {
                openThanks(music, sheet->window());
                return;
            }
            check->setEnabled(true);
            line->setState(tk::ui::State::Warning);
            line->setText(answer == Supporter::Answer::No
                              ? words("Nothing bought with this Account ID yet. It can take a minute.")
                              : words("Could not reach ktechpit.com. Check the connection and try again."));
        });
}

void openWaiting(const Music& music, QWidget* window)
{
    tk::ui::Sheet* sheet = newSheet(words("Finish in your browser"), u"waitingSheet"_s, kNarrow);
    sheet->body()->addWidget(
        new tk::ui::Paragraph(words("The page to support Olivia is open in your browser. Come back here "
                                    "when you are done.")));
    auto* line = new tk::ui::StatusLine(tk::ui::State::Busy, {});
    line->hide();
    sheet->body()->addWidget(line);
    const tk::ui::FootButtons foot = sheet->setFoot(words("Check now"));
    foot.cancel->setText(words("Close"));
    foot.primary->setObjectName(u"checkNow"_s);
    followCheck(music, sheet, line, foot.primary);
    sheet->open(window);
}

void goSupport(const Music& music, const QString& source, QWidget* window)
{
    QDesktopServices::openUrl(music.supporter.checkoutUrl(source));
    openWaiting(music, window);
}

QHBoxLayout* gift(const QString& icon, const QString& text)
{
    auto* row = new QHBoxLayout;
    row->setSpacing(tk::ui::gap::items());
    row->addWidget(new tk::ui::Icon(icon, tk::ui::Tone::Muted, tk::ui::size::icon()));
    row->addWidget(new tk::ui::Paragraph(text), 1);
    return row;
}

QHBoxLayout* accountLine(const QString& account, QPushButton* check)
{
    auto* line = new QHBoxLayout;
    line->setSpacing(tk::ui::gap::related());
    tk::ui::Field* field = tk::ui::Field::line(words("Account ID"));
    field->lineEdit()->setText(account);
    field->lineEdit()->setCursorPosition(0);
    field->setReadOnly(true);
    line->addWidget(field, 1);
    QPushButton* copy =
        tk::ui::button(words("Copy"), tk::ui::Kind::Default, tk::ui::Size::Default, u"copy"_s);
    QObject::connect(copy, &QPushButton::clicked, copy, [copy, account] {
        QGuiApplication::clipboard()->setText(account);
        tk::ui::showToast(copy->window(), words("Account ID copied"));
    });
    line->addWidget(copy, 0, Qt::AlignBottom);
    line->addWidget(check, 0, Qt::AlignBottom);
    return line;
}

} // namespace

void openSupport(const Music& music, QWidget* window)
{
    if (music.supporter.isSupporter()) {
        openThanks(music, window);
        return;
    }
    tk::ui::Sheet* sheet = newSheet(words("Support Olivia"), u"supportSheet"_s, kWidth);
    sheet->body()->addWidget(
        new tk::ui::Paragraph(words("Everything in Olivia is free and stays free. If you enjoy it, you can "
                                    "support its making once, for life.")));
    auto* gifts = new QVBoxLayout;
    gifts->setSpacing(tk::ui::gap::related());
    gifts->addLayout(gift(u"star"_s, words("A gold star on Olivia's mark, in the window and in About")));
    gifts->addLayout(gift(u"bell"_s, words("No reminder at the start any more")));
    sheet->body()->addLayout(gifts);

    QPushButton* check = tk::ui::button(words("Check again"));
    check->setObjectName(u"checkAgain"_s);
    auto* line = new tk::ui::StatusLine(tk::ui::State::Busy, {});
    line->setObjectName(u"checkLine"_s);
    line->hide();
    sheet->body()->addLayout(accountLine(music.supporter.accountId(), check));
    sheet->body()->addWidget(line);
    followCheck(music, sheet, line, check);

    auto* pass = new QHBoxLayout;
    pass->setSpacing(tk::ui::gap::small());
    pass->addWidget(tk::ui::label(words("The Ktechpit Pass supports every app."), tk::ui::Role::Small,
                                  tk::ui::Tone::Muted));
    QPushButton* about = tk::ui::button(words("About the Pass"), tk::ui::Kind::Link, tk::ui::Size::Small);
    QObject::connect(about, &QPushButton::clicked, sheet,
                     [&supporter = music.supporter] { QDesktopServices::openUrl(supporter.passUrl()); });
    pass->addWidget(about);
    pass->addStretch();
    sheet->body()->addLayout(pass);

    const tk::ui::FootButtons foot = sheet->setFoot(words("Become a supporter"));
    foot.cancel->setText(words("Close"));
    QObject::connect(foot.primary, &QPushButton::clicked, sheet,
                     [music, window] { goSupport(music, u"in_app"_s, window); });
    addPurchases(music, sheet);
    sheet->open(window);
}

void openReminder(const Music& music, QWidget* window)
{
    tk::ui::Sheet* sheet = newSheet(words("Enjoying Olivia?"), u"reminderSheet"_s, kNarrow);
    const int played = music.library.playCount();
    const QString text =
        played > 0 ? counted("You have played %n song(s) with Olivia. It is free and stays free. If you "
                             "like, support its making.",
                             played)
                   : words("Olivia is free and stays free. If you like, support its making.");
    sheet->body()->addLayout(besideMark(new tk::ui::Paragraph(text), false));
    const auto day = static_cast<int>(music.settings.firstDay().daysTo(QDate::currentDate())) + 1;
    sheet->body()->addWidget(tk::ui::label(words("Day %1 with Olivia. No trial, no time limit.").arg(day),
                                           tk::ui::Role::Small, tk::ui::Tone::Muted));
    const tk::ui::FootButtons foot = sheet->setFoot(words("Become a supporter"));
    foot.cancel->setText(words("Keep using it free"));
    foot.cancel->setObjectName(u"keepFree"_s);
    QObject::connect(foot.primary, &QPushButton::clicked, sheet,
                     [music, window] { goSupport(music, u"reminder"_s, window); });
    sheet->open(window);
    foot.cancel->setFocus(Qt::OtherFocusReason);
}

void remindOfSupport(const Music& music, QWidget* window)
{
    const QDate today = QDate::currentDate();
    if (music.supporter.isSupporter() || !music.settings.mayRemind(today)) {
        return;
    }
    music.settings.noteReminded(today);
    openReminder(music, window);
}

} // namespace olivia::ui

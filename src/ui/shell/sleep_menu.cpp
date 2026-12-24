#include "ui/shell/sleep_menu.h"

#include "services/playback/sleep_timer.h"
#include "tk/ui/buttons.h"
#include "tk/ui/fields.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/time_text.h"

#include <QHBoxLayout>
#include <QLocale>
#include <QMenu>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::ui {

using services::SleepTimer;

namespace {

constexpr int kSheetWidth = 400;
constexpr int kFirstMinutes = 45;

} // namespace

SleepButton::SleepButton(SleepTimer& timer, QWidget* parent)
    : QWidget(parent)
    , m_timer(timer)
    , m_idle(tk::ui::iconButton(u"timer"_s, tr("Sleep timer")))
    , m_running(tk::ui::button({}, tk::ui::Kind::Flat, tk::ui::Size::Default, u"timer"_s))
{
    m_idle->setObjectName(u"sleepButton"_s);
    m_running->setObjectName(u"sleepRunning"_s);
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    row->addWidget(m_idle);
    row->addWidget(m_running);
    m_running->hide();
    connect(m_idle, &QToolButton::clicked, this, [this] { openMenu(); });
    connect(m_running, &QPushButton::clicked, this, [this] { openMenu(); });
    connect(&timer, &SleepTimer::changed, this, &SleepButton::refresh);
    refresh();
}

SleepButton::~SleepButton() = default;

bool SleepButton::isRunning() const
{
    return m_timer.mode() != SleepTimer::Mode::Off;
}

void SleepButton::refresh()
{
    const bool running = isRunning();
    if (running) {
        const std::chrono::seconds left = m_timer.left();
        const auto minutes = static_cast<int>(std::chrono::ceil<std::chrono::minutes>(left).count());
        const QString tip = m_timer.mode() == SleepTimer::Mode::EndOfSong
                                ? tr("Sleep timer: stops at the end of this song")
                                : tr("Sleep timer: stops in %n minute(s)", nullptr, minutes);
        m_running->setText(timeText(left));
        m_running->setToolTip(tk::ui::plainTip(tip));
        m_running->setAccessibleName(tip);
    }
    if (running != m_wasRunning) {
        m_wasRunning = running;
        m_idle->setVisible(!running);
        m_running->setVisible(running);
        Q_EMIT turned();
    }
}

void SleepButton::openMenu(QWidget* button)
{
    using tk::ui::addMenuItem;
    auto* menu = new QMenu(this);
    menu->setObjectName(u"sleepMenu"_s);
    connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    const auto add = [this, menu](const QString& icon, const QString& text, const QString& name,
                                  const std::function<void()>& act) {
        QAction* item = addMenuItem(menu, icon, text);
        item->setObjectName(name);
        connect(item, &QAction::triggered, this, act);
    };
    const auto endOfSong = [this, &add] {
        if (!m_timer.songEnds()) {
            return;
        }
        add(u"music"_s, tr("At the end of this song"), u"sleepAfterSong"_s,
            [this] { m_timer.stopAfterSong(); });
    };
    const auto another = [this, &add] {
        add(u"clock"_s, tr("Another time..."), u"sleepOther"_s,
            [this] { (new SleepSheet(m_timer, window()))->open(window()); });
    };
    switch (m_timer.mode()) {
    case SleepTimer::Mode::Off:
        tk::ui::addMenuHeading(menu, tr("Stop playing in"));
        add(u"timer"_s, tr("15 minutes"), u"sleep15"_s, [this] { m_timer.start(15min); });
        add(u"timer"_s, tr("30 minutes"), u"sleep30"_s, [this] { m_timer.start(30min); });
        add(u"timer"_s, tr("1 hour"), u"sleep60"_s, [this] { m_timer.start(60min); });
        endOfSong();
        another();
        break;
    case SleepTimer::Mode::Time:
        tk::ui::addMenuHeading(
            menu, tr("Stops at %1").arg(QLocale().toString(m_timer.endsAt().time(), QLocale::ShortFormat)));
        add(u"x"_s, tr("Turn the timer off"), u"sleepOff"_s, [this] { m_timer.turnOff(); });
        add(u"plus"_s, tr("15 minutes more"), u"sleepMore"_s, [this] { m_timer.addTime(15min); });
        endOfSong();
        break;
    case SleepTimer::Mode::EndOfSong:
        tk::ui::addMenuHeading(menu, tr("Stops at the end of this song"));
        add(u"x"_s, tr("Turn the timer off"), u"sleepOff"_s, [this] { m_timer.turnOff(); });
        another();
        break;
    }
    if (button != nullptr) {
        tk::ui::popOver(menu, button, Qt::AlignLeft);
    } else {
        tk::ui::popOver(menu, this);
    }
}

SleepSheet::SleepSheet(SleepTimer& timer, QWidget* parent)
    : Sheet(tr("Sleep timer"), parent)
    , m_minutes(new QSpinBox)
{
    using namespace tk::ui;
    setObjectName(u"sleepSheet"_s);
    setWidthPx(kSheetWidth);
    m_minutes->setObjectName(u"sleepMinutes"_s);
    m_minutes->setRange(1, static_cast<int>(std::chrono::minutes(SleepTimer::kLongest).count()));
    m_minutes->setValue(kFirstMinutes);
    m_minutes->selectAll();
    body()->addWidget(new Field(tr("Stop playing after this many minutes"), m_minutes));
    body()->addWidget(label(tr("The sound fades out in the last minute."), Role::Small, Tone::Muted));
    QPushButton* start = setFoot(tr("Start the timer")).primary;
    start->setObjectName(u"startSleep"_s);
    connect(start, &QPushButton::clicked, this, [this, &timer] {
        timer.start(std::chrono::minutes(m_minutes->value()));
        finish(true);
    });
    m_minutes->setFocus();
}

SleepSheet::~SleepSheet() = default;

} // namespace olivia::ui

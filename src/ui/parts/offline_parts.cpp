#include "ui/parts/offline_parts.h"

#include "core/settings/settings.h"
#include "services/offline/connection.h"
#include "services/offline/offline_songs.h"
#include "tk/ui/buttons.h"
#include "tk/ui/icons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::OfflineSongs;
using State = OfflineSongs::State;

namespace {

constexpr int kMark = 16;

} // namespace

OfflineMark::OfflineMark(const Music& music, QString songId, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_songId(std::move(songId))
    , m_kept(new tk::ui::Icon(u"circle-check"_s, tk::ui::Tone::Muted, kMark))
    , m_percent(tk::ui::label({}, tk::ui::Role::Small, tk::ui::Tone::Muted))
{
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(tk::ui::gap::small(), 0, tk::ui::gap::small(), 0);
    row->addWidget(m_kept);
    row->addWidget(m_percent);
    connect(&music.offline, &OfflineSongs::changed, this, &OfflineMark::refresh);
    connect(&music.offline, &OfflineSongs::moved, this, [this] {
        if (m_music.offline.current() == m_songId) {
            refresh();
        }
    });
    refresh();
}

OfflineMark::~OfflineMark() = default;

void OfflineMark::refresh()
{
    const bool kept = m_music.offline.isKept(m_songId);
    const bool coming = m_music.offline.current() == m_songId;
    m_kept->setVisible(kept);
    m_percent->setVisible(coming);
    m_percent->setText(tr("%1%").arg(m_music.offline.percent()));
    setToolTip(kept ? tr("Kept offline") : tr("Keeping it offline"));
    setAccessibleName(toolTip());
    setVisible(kept || coming);
}

KeepOffline::KeepOffline(const Music& music, const QString& what, QWidget* page)
    : QObject(page)
    , m_music(music)
    , m_button(tk::ui::button(tr("Keep offline"), tk::ui::Kind::Default, tk::ui::Size::Default, u"download"_s,
                              page))
    , m_progress(new tk::ui::ProgressLine(tr("Keeping %1 offline").arg(what), page))
{
    m_button->setObjectName(u"keepOffline"_s);
    m_button->hide();
    m_progress->hide();
    connect(m_button, &QPushButton::clicked, this, &KeepOffline::act);
    connect(&music.offline, &OfflineSongs::changed, this, &KeepOffline::refresh);
    connect(&music.offline, &OfflineSongs::moved, this, &KeepOffline::refresh);
}

KeepOffline::~KeepOffline() = default;

QWidget* KeepOffline::progress() const
{
    return m_progress;
}

QStringList KeepOffline::ids() const
{
    QStringList ids;
    for (const core::Song& song : m_songs) {
        ids.append(song.id);
    }
    return ids;
}

void KeepOffline::setSongs(const QList<core::Song>& songs, const QString& name)
{
    m_songs = songs;
    // The listener's own files are here already.
    m_songs.removeIf([](const core::Song& song) { return core::isFile(song.id); });
    m_name = name;
    refresh();
}

void KeepOffline::refresh()
{
    const OfflineSongs& offline = m_music.offline;
    const auto count = [this, &offline](State state) {
        return std::ranges::count_if(
            m_songs, [&offline, state](const core::Song& song) { return offline.state(song.id) == state; });
    };
    const qsizetype kept = count(State::Kept);
    const qsizetype waiting = count(State::Waiting);
    m_shows = waiting > 0 ? Shows::Stop : kept == m_songs.size() ? Shows::Remove : Shows::Keep;
    m_button->setVisible(!m_songs.isEmpty());
    const bool goes =
        waiting > 0 && !m_music.connection.isTurnedOff() && offline.problem() == OfflineSongs::Problem::None;
    m_progress->setVisible(goes);
    switch (m_shows) {
    case Shows::Stop:
        m_button->setText(tr("Stop keeping, %1 of %2").arg(kept).arg(kept + waiting));
        tk::ui::setButtonIcon(m_button, u"x"_s);
        break;
    case Shows::Remove:
        m_button->setText(tr("Remove from offline"));
        tk::ui::setButtonIcon(m_button, u"circle-check"_s);
        break;
    case Shows::Keep:
        m_button->setText(tr("Keep offline"));
        tk::ui::setButtonIcon(m_button, u"download"_s);
        break;
    }
    if (goes) {
        const bool here = ids().contains(offline.current());
        const double part = here ? offline.percent() / 100.0 : 0;
        m_progress->setFraction((static_cast<double>(kept) + part) / static_cast<double>(kept + waiting));
        m_progress->setCount(tr("%1 of %2 songs").arg(kept).arg(kept + waiting));
    }
}

void KeepOffline::act()
{
    OfflineSongs& offline = m_music.offline;
    switch (m_shows) {
    case Shows::Keep:
        offline.keep(m_songs, m_name);
        break;
    case Shows::Remove:
        removeFromOffline(m_music, m_songs, m_button->window());
        break;
    case Shows::Stop: {
        QStringList waiting = ids();
        waiting.removeIf([&offline](const QString& id) { return offline.state(id) != State::Waiting; });
        offline.remove(waiting);
        break;
    }
    }
}

void removeFromOffline(const Music& music, const QList<core::Song>& songs, QWidget* window)
{
    QStringList ids;
    for (const core::Song& song : songs) {
        ids.append(song.id);
    }
    music.offline.remove(ids);
    tk::ui::showToast(window,
                      songs.size() == 1
                          ? KeepOffline::tr("%1 is no longer kept offline.").arg(songs.first().title)
                          : KeepOffline::tr("%1 songs are no longer kept offline.").arg(songs.size()),
                      KeepOffline::tr("Keep again"),
                      [&offline = music.offline, songs] { offline.keep(songs, KeepOffline::tr("songs")); });
}

void setWorksOffline(const Music& music, bool offline)
{
    music.settings.setWorksOffline(offline);
    music.connection.setTurnedOff(offline);
}

QString sizeText(qint64 bytes)
{
    return QLocale().formattedDataSize(bytes, bytes < 1000LL * 1000 * 1000 ? 0 : 1,
                                       QLocale::DataSizeSIFormat);
}

} // namespace olivia::ui

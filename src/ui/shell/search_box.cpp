#include "ui/shell/search_box.h"

#include "core/music/song_search.h"
#include "core/settings/settings.h"
#include "services/catalogue/catalogue.h"
#include "services/files/own_files.h"
#include "services/library/library.h"
#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "tk/ui/fields.h"
#include "tk/ui/style.h"
#include "ui/shell/suggestion_list.h"

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QShortcut>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kWidth = 380;
constexpr int kLeastWidth = 160;
constexpr int kTypingMs = 180;
constexpr int kMostPast = 3;
constexpr int kMostSuggested = 7;
constexpr qsizetype kMostOwn = 3;

} // namespace

SearchBox::SearchBox(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_field(tk::ui::searchField(tr("Search songs, artists, albums"), QKeySequence(Qt::CTRL | Qt::Key_K)))
    , m_list(new SuggestionList(this))
{
    setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    m_field->setMinimumWidth(tk::ui::scaled(kLeastWidth));
    m_field->setFixedHeight(tk::ui::size::controlLarge());
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(m_field);
    m_field->installEventFilter(this);

    auto* open = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_K), this);
    connect(open, &QShortcut::activated, this, [this] {
        m_field->setFocus(Qt::ShortcutFocusReason);
        m_field->selectAll();
    });

    m_list->hide();
    connect(m_list, &SuggestionList::chosen, this, &SearchBox::search);
    connect(m_list, &SuggestionList::songChosen, this, [this](const core::Song& song) {
        hideList();
        m_music.playback.play(song);
    });
    connect(m_list, &SuggestionList::clearPastRequested, this, [this] {
        m_music.settings.clearPastSearches();
        showList();
    });

    m_typing.setSingleShot(true);
    m_typing.setInterval(kTypingMs);
    connect(&m_typing, &QTimer::timeout, this, &SearchBox::ask);
    connect(m_field, &QLineEdit::textEdited, this, [this] {
        m_typing.start();
        showList();
    });
    connect(m_field, &QLineEdit::textChanged, this, [this](const QString& words) {
        if (words.isEmpty()) {
            m_suggested.clear();
            m_own.clear();
        }
    });
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, [this] {
        m_field->setMinimumWidth(tk::ui::scaled(kLeastWidth));
        m_field->setFixedHeight(tk::ui::size::controlLarge());
        updateGeometry();
    });
}

SearchBox::~SearchBox() = default;

QSize SearchBox::sizeHint() const
{
    return {tk::ui::scaled(kWidth), tk::ui::size::controlLarge()};
}

void SearchBox::setWords(const QString& words)
{
    m_field->setText(words);
    hideList();
}

bool SearchBox::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
    case QEvent::KeyPress:
        return onKey(static_cast<QKeyEvent*>(event)->key());
    case QEvent::ShortcutOverride:
        if (m_list->isVisible() && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
            event->accept();
            return true;
        }
        break;
    case QEvent::MouseButtonPress:
        showList();
        break;
    case QEvent::FocusOut:
        hideList();
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

bool SearchBox::onKey(int key)
{
    const bool open = m_list->isVisible();
    switch (key) {
    case Qt::Key_Down:
    case Qt::Key_Up:
        if (open) {
            m_list->step(key == Qt::Key_Down ? 1 : -1);
        } else {
            showList();
        }
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (!open || !m_list->activateMarked()) {
            search(m_field->text());
        }
        return true;
    case Qt::Key_Escape:
        if (open) {
            hideList();
            return true;
        }
        return false;
    default:
        return false;
    }
}

void SearchBox::search(const QString& words)
{
    const QString wanted = words.simplified();
    if (wanted.isEmpty()) {
        return;
    }
    m_typing.stop();
    m_askedFor.clear();
    m_music.settings.addPastSearch(wanted);
    setWords(wanted);
    Q_EMIT searched(wanted);
}

void SearchBox::ask()
{
    const QString typed = m_field->text().simplified();
    m_askedFor = typed;
    if (typed.isEmpty()) {
        return;
    }
    m_own = ownWith(typed);
    showList();
    m_music.catalogue.suggest(typed).then(this, [this, typed](const services::Suggestions& answer) {
        if (typed == m_askedFor) {
            m_suggested = answer.words.mid(0, kMostSuggested);
            showList();
        }
    });
}

QList<core::Song> SearchBox::ownWith(const QString& words) const
{
    QList<core::Song> found;
    const QList<QList<core::Song>> places{m_music.library.liked(), m_music.offline.songs(),
                                          m_music.files.songs()};
    for (const QList<core::Song>& songs : places) {
        const QList<core::Song> here = core::songsWith(songs, words);
        for (const core::Song& song : here) {
            if (found.size() < kMostOwn &&
                std::ranges::find(found, song.id, &core::Song::id) == found.end()) {
                found.append(song);
            }
        }
    }
    return found;
}

void SearchBox::showList()
{
    if (!m_field->hasFocus()) {
        return;
    }
    if (m_list->parentWidget() != window()) {
        m_list->setParent(window());
    }
    const QString typed = m_field->text().simplified();
    QStringList past = m_music.settings.pastSearches();
    past.removeIf([&typed](const QString& words) { return !words.contains(typed, Qt::CaseInsensitive); });
    past = past.mid(0, typed.isEmpty() ? kMostSuggested : kMostPast);
    QStringList suggested = m_suggested;
    suggested.removeIf([&past](const QString& words) { return past.contains(words, Qt::CaseInsensitive); });
    m_list->fill(past, suggested, typed.isEmpty() ? QList<core::Song>() : m_own);
    m_list->placeUnder(m_field);
    m_list->setVisible(!m_list->isEmpty());
    m_list->raise();
}

void SearchBox::hideList()
{
    m_list->hide();
}

} // namespace olivia::ui

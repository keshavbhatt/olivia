#include "ui/parts/play_actions.h"

#include "services/catalogue/catalogue.h"
#include "services/library/library.h"
#include "services/playback/playback.h"
#include "tk/ui/overlays.h"

#include <QCoreApplication>
#include <QPointer>
#include <QRandomGenerator>
#include <QWidget>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using core::Kind;
using core::Queue;

namespace {

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::PlayActions", text);
}

void replaceQueue(const Music& music, const Playlist& list, qsizetype from, QWidget* part)
{
    services::Playback& playback = music.playback;
    const Queue::Songs before = playback.queue().songs();
    const auto position = playback.player().position();
    const bool went = playback.player().isGoing();
    playback.clear(Queue::Part::Queued);
    playback.play(list.songs, from, list.name, list.rest);

    const qsizetype lost = before.queued.size();
    if (lost == 0) {
        return;
    }
    const QString text =
        lost == 1 ? words("%1 took the place of a song in your queue.").arg(list.subject)
                  : words("%1 took the place of %2 songs in your queue.").arg(list.subject).arg(lost);
    tk::ui::showToast(part->window(), text, words("Undo"), [&playback, before, position, went] {
        playback.restore(before, position);
        if (went) {
            playback.player().resume();
        }
    });
}

} // namespace

void playAll(const Music& music, const Playlist& list, QWidget* part)
{
    if (!list.songs.isEmpty()) {
        const qsizetype from =
            music.playback.queue().isShuffled() ? QRandomGenerator::global()->bounded(list.songs.size()) : 0;
        replaceQueue(music, list, from, part);
    }
}

void shuffleAll(const Music& music, const Playlist& list, QWidget* part)
{
    music.playback.setShuffled(true);
    playAll(music, list, part);
}

Playlist playlistOf(const core::Page& page)
{
    switch (page.about.kind) {
    case Kind::Album:
        return {.songs = page.songs(), .name = words("the album"), .subject = words("The album")};
    case Kind::Artist:
        return {.songs = page.songs(), .name = page.about.title, .subject = page.about.title};
    case Kind::Playlist:
    case Kind::Song:
    case Kind::Mood:
    case Kind::Own:
    case Kind::Folder:
        break;
    }
    return {
        .songs = page.songs(), .name = page.about.title, .subject = words("The playlist"), .rest = page.next};
}

void playCard(const Music& music, const core::Card& card, QWidget* part)
{
    if (card.song) {
        music.playback.play(*card.song);
        return;
    }
    if (card.kind == Kind::Own) {
        const Playlist own{.songs = music.library.playlists().songs(card.id.toLongLong()),
                           .name = card.title,
                           .subject = words("The playlist")};
        playAll(music, own, part);
        return;
    }
    if (!card.songs.isEmpty()) {
        playAll(music, {.songs = card.songs, .name = card.title, .subject = card.title}, part);
        return;
    }
    // The card may be gone by the time its songs are there; the window is not.
    const QPointer<QWidget> window = part->window();
    music.catalogue.open(card.id).then(
        window.data(), [music, card, window](const services::PageAnswer& answer) {
            const Playlist list = playlistOf(answer.page);
            if (list.songs.isEmpty()) {
                tk::ui::showToast(window, words("Could not get the songs of %1.").arg(card.title), {}, {},
                                  tk::ui::State::Error);
                return;
            }
            playAll(music, list, window);
        });
}

} // namespace olivia::ui

#pragma once

#include "services/catalogue/catalogue.h"

#include <QHash>
#include <QPromise>
#include <QStringList>

#include <memory>
#include <vector>

/// Finds what the test says at once, and songs like another when it says so.
class FakeCatalogue : public olivia::services::Catalogue
{
public:
    QFuture<olivia::services::SongPage> searchSongs(const QString& words) override
    {
        searched.append(words);
        return QtFuture::makeReadyValueFuture(found);
    }
    QFuture<olivia::services::PageAnswer> searchAll(const QString& /*words*/) override
    {
        return QtFuture::makeReadyValueFuture(mixed);
    }
    QFuture<olivia::services::PageAnswer> search(const QString& words, olivia::core::Kind kind) override
    {
        searched.append(words);
        return QtFuture::makeReadyValueFuture(kinds.value(kind));
    }
    QFuture<olivia::services::PageAnswer> open(const QString& pageId) override
    {
        opened.append(pageId);
        return QtFuture::makeReadyValueFuture(
            pages.value(pageId, {.error = olivia::services::CatalogueError::Offline}));
    }
    QFuture<olivia::services::ChartAnswer> chart(const QString& country) override
    {
        charted.append(country);
        return QtFuture::makeReadyValueFuture(charts);
    }
    QFuture<olivia::services::PageAnswer> newMusic() override
    {
        return QtFuture::makeReadyValueFuture(newest);
    }
    QFuture<olivia::services::PageAnswer> moods() override
    {
        return QtFuture::makeReadyValueFuture(moodPage);
    }
    QFuture<olivia::services::PageAnswer> morePage(const QString& next) override
    {
        if (!holdsMore) {
            return open(next);
        }
        opened.append(next);
        held.push_back(std::make_unique<QPromise<olivia::services::PageAnswer>>());
        held.back()->start();
        return held.back()->future();
    }
    QFuture<olivia::services::SongPage> radio(const QString& radio) override { return ask(radio); }
    QFuture<olivia::services::Suggestions> suggest(const QString& /*typed*/) override
    {
        return QtFuture::makeReadyValueFuture(suggested);
    }
    QFuture<olivia::services::SongPage> song(const QString& songId) override
    {
        opened.append(songId);
        return QtFuture::makeReadyValueFuture(found);
    }
    QFuture<olivia::services::SongPage> songsLike(const QString& songId) override { return ask(songId); }
    QFuture<olivia::services::SongPage> more(const QString& next) override { return ask(next); }

    void answer(qsizetype index, const olivia::services::SongPage& page)
    {
        waiting.at(static_cast<size_t>(index))->addResult(page);
        waiting.at(static_cast<size_t>(index))->finish();
    }

    /// Answers the last morePage() that was held back.
    void answerMore(const olivia::services::PageAnswer& page)
    {
        held.back()->addResult(page);
        held.back()->finish();
    }

    /// morePage() waits for answerMore().
    bool holdsMore = false;
    std::vector<std::unique_ptr<QPromise<olivia::services::PageAnswer>>> held;
    olivia::services::SongPage found;
    olivia::services::PageAnswer mixed;
    QHash<olivia::core::Kind, olivia::services::PageAnswer> kinds;
    QHash<QString, olivia::services::PageAnswer> pages;
    QStringList opened;
    olivia::services::ChartAnswer charts;
    QStringList charted;
    olivia::services::PageAnswer newest;
    olivia::services::PageAnswer moodPage;
    olivia::services::Suggestions suggested;
    QStringList searched;
    QStringList asked;
    std::vector<std::unique_ptr<QPromise<olivia::services::SongPage>>> waiting;

private:
    QFuture<olivia::services::SongPage> ask(const QString& what)
    {
        asked.append(what);
        waiting.push_back(std::make_unique<QPromise<olivia::services::SongPage>>());
        waiting.back()->start();
        return waiting.back()->future();
    }
};

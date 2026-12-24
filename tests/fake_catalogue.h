#pragma once

#include "services/catalogue/catalogue.h"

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
    QFuture<olivia::services::Suggestions> suggest(const QString& /*typed*/) override
    {
        return QtFuture::makeReadyValueFuture(suggested);
    }
    QFuture<olivia::services::SongPage> songsLike(const QString& songId) override { return ask(songId); }
    QFuture<olivia::services::SongPage> more(const QString& next) override { return ask(next); }

    void answer(qsizetype index, const olivia::services::SongPage& page)
    {
        waiting.at(static_cast<size_t>(index))->addResult(page);
        waiting.at(static_cast<size_t>(index))->finish();
    }

    olivia::services::SongPage found;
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

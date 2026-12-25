#pragma once

#include "core/music/page.h"
#include "services/catalogue/catalogue.h"
#include "services/home/hidden_suggestions.h"

#include <QDateTime>
#include <QMap>
#include <QObject>

namespace olivia::services {

class Library;

/// What Home shows: mixes and shelves that grow from what was liked and heard, new music, and for
/// a first start what is popular where the listener is. Mixes stay the same for a day.
class HomeMusic : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(HomeMusic)

public:
    HomeMusic(Catalogue& catalogue, Library& library, QObject* parent = nullptr);
    ~HomeMusic() override;

    /// Reads again what is known, and asks for what is missing or too old.
    void refresh();
    /// Forgets what the catalogue answered, and asks again.
    void lookAnew();

    /// Nothing was liked or heard yet.
    [[nodiscard]] bool isFirstTime() const { return m_firstTime; }
    /// Something is still on its way.
    [[nodiscard]] bool isWaiting() const;
    [[nodiscard]] bool isWaitingForMixes() const;
    [[nodiscard]] bool isWaitingForBecause() const;
    /// Why something is missing; None when nothing is.
    [[nodiscard]] CatalogueError error() const { return m_error; }

    [[nodiscard]] QList<core::Card> mixes() const;
    /// Songs that go with one the listener played, and whose song that was.
    [[nodiscard]] QList<core::Card> because() const;
    [[nodiscard]] QString becauseOf() const;
    [[nodiscard]] QList<core::Card> newMusic() const;
    [[nodiscard]] QList<core::Card> recent() const;
    [[nodiscard]] QList<core::Card> popular() const;
    /// Two letters; "ZZ" is the whole world.
    [[nodiscard]] QString popularIn() const { return m_popular.country; }
    [[nodiscard]] QList<core::Card> moods() const { return m_moods; }

    static constexpr int kMixes = 7;
    /// One mix alone is not a shelf.
    static constexpr int kLeastMixes = 2;
    static constexpr int kMixSongs = 25;

Q_SIGNALS:
    void changed();

private:
    using Shelf = HiddenSuggestions::Shelf;
    /// Without what the listener has hidden.
    [[nodiscard]] QList<core::Card> shown(Shelf shelf, const QList<core::Card>& cards) const;

    /// A list to make: the song it starts from, and the name it is kept under.
    struct Wanted
    {
        QString name;
        core::Song seed;
    };

    void askForFirstTime();
    void askForNew();
    void readBecause();
    void readMixes();
    void askNext();
    void onSongs(const Wanted& wanted, const SongPage& page);
    [[nodiscard]] QList<core::Song> kept(const QString& name, const QDateTime& since) const;
    void note(CatalogueError error);

    Catalogue& m_catalogue;
    Library& m_library;
    bool m_firstTime = false;
    CatalogueError m_error = CatalogueError::None;
    /// The song each starts from comes first.
    QMap<QString, QList<core::Song>> m_mixes;
    QList<core::Song> m_because;
    QList<Wanted> m_wanted;
    /// The name of the list on its way.
    QString m_asking;
    QList<core::Card> m_new;
    QDateTime m_newSince;
    bool m_askingNew = false;
    ChartAnswer m_popular;
    QList<core::Card> m_moods;
    int m_askingFirst = 0;
};

} // namespace olivia::services

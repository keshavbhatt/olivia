#pragma once

#include "core/music/page.h"

#include <QObject>
#include <QSet>

namespace olivia::services {

class Store;

/// What the listener does not want to see on Home: single suggestions, and whole shelves.
class HiddenSuggestions : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(HiddenSuggestions)

public:
    enum class Shelf
    {
        Mixes,
        Because,
        New,
        Popular,
    };

    explicit HiddenSuggestions(Store& store, QObject* parent = nullptr);
    ~HiddenSuggestions() override;

    void setHidden(const core::Card& card, bool hidden);
    void setHidden(Shelf shelf, bool hidden);
    void showAll();
    [[nodiscard]] bool isHidden(const core::Card& card) const;
    [[nodiscard]] bool isHidden(Shelf shelf) const;
    /// A mix is hidden by the artist it is named after: another one tomorrow stays away too.
    [[nodiscard]] bool isMixHidden(const core::Song& seed) const;
    [[nodiscard]] QList<core::Card> without(QList<core::Card> cards) const;

    [[nodiscard]] qsizetype cards() const { return m_names.size() - shelves(); }
    [[nodiscard]] qsizetype shelves() const;

    /// The file was changed by other means.
    void readAnew();

Q_SIGNALS:
    void changed();

private:
    void set(const QString& name, bool hidden);

    Store& m_store;
    QSet<QString> m_names;
};

} // namespace olivia::services

#include "services/home/hidden_suggestions.h"

#include "services/library/store.h"

#include <QDateTime>
#include <QSqlQuery>

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace olivia::services {

namespace {

constexpr QStringView kShelf = u"shelf ";
constexpr std::array<QStringView, 4> kShelves{u"mixes", u"because", u"new", u"popular"};

QString nameOf(HiddenSuggestions::Shelf shelf)
{
    return kShelf.toString() + kShelves.at(static_cast<std::size_t>(shelf)).toString();
}

QString mixNameOf(const core::Song& seed)
{
    return u"mix "_s + (seed.artists.isEmpty() ? QString() : seed.artists.first().name.toCaseFolded());
}

QString nameOf(const core::Card& card)
{
    return card.songs.isEmpty() ? QString(u"card "_s + card.id) : mixNameOf(card.songs.first());
}

} // namespace

HiddenSuggestions::HiddenSuggestions(Store& store, QObject* parent)
    : QObject(parent)
    , m_store(store)
{
    readAnew();
}

HiddenSuggestions::~HiddenSuggestions() = default;

void HiddenSuggestions::readAnew()
{
    const QSet<QString> before = std::exchange(m_names, {});
    QSqlQuery query = m_store.prepared(u"SELECT name FROM hidden_on_home"_s);
    m_store.run(query);
    while (query.next()) {
        m_names.insert(query.value(0).toString());
    }
    if (m_names != before) {
        Q_EMIT changed();
    }
}

void HiddenSuggestions::set(const QString& name, bool hidden)
{
    if (hidden == m_names.contains(name)) {
        return;
    }
    QSqlQuery query = m_store.prepared(hidden ? u"INSERT OR REPLACE INTO hidden_on_home VALUES (?, ?)"_s
                                              : u"DELETE FROM hidden_on_home WHERE name = ?"_s);
    query.addBindValue(name);
    if (hidden) {
        query.addBindValue(QDateTime::currentMSecsSinceEpoch());
        m_names.insert(name);
    } else {
        m_names.remove(name);
    }
    m_store.run(query);
    Q_EMIT changed();
}

void HiddenSuggestions::setHidden(const core::Card& card, bool hidden)
{
    set(nameOf(card), hidden);
}

void HiddenSuggestions::setHidden(Shelf shelf, bool hidden)
{
    set(nameOf(shelf), hidden);
}

void HiddenSuggestions::showAll()
{
    if (!m_names.isEmpty()) {
        m_names.clear();
        m_store.run(u"DELETE FROM hidden_on_home"_s);
        Q_EMIT changed();
    }
}

bool HiddenSuggestions::isHidden(const core::Card& card) const
{
    return m_names.contains(nameOf(card));
}

bool HiddenSuggestions::isHidden(Shelf shelf) const
{
    return m_names.contains(nameOf(shelf));
}

bool HiddenSuggestions::isMixHidden(const core::Song& seed) const
{
    return m_names.contains(mixNameOf(seed));
}

QList<core::Card> HiddenSuggestions::without(QList<core::Card> cards) const
{
    cards.removeIf([this](const core::Card& card) { return isHidden(card); });
    return cards;
}

qsizetype HiddenSuggestions::shelves() const
{
    return std::ranges::count_if(m_names, [](const QString& name) { return name.startsWith(kShelf); });
}

} // namespace olivia::services

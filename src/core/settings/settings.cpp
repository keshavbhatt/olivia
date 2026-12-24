#include "core/settings/settings.h"

#include "core/app_paths.h"
#include "core/settings/settings_keys.h"

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace olivia::core {

namespace {

constexpr std::array kInBackup{
    keys::kVisualizer,   keys::kLyrics,       keys::kEqualizer,      keys::kSameLoudness,
    keys::kFades,        keys::kTheme,        keys::kTextSize,       keys::kCoverColours,
    keys::kShare,        keys::kGoesOn,       keys::kLeavesOutToday, keys::kLooksForFiles,
    keys::kChartCountry, keys::kPastSearches, keys::kKeepsPlaying,   keys::kTellsSongs,
    keys::kSmallLook,    keys::kSmallSlim,    keys::kSmallUpNext,    keys::kSmallLyrics,
    keys::kSmallOnTop,   keys::kSmallRests,   keys::kSmallClear};

constexpr double kLeastTextSize = 1.0;
constexpr double kMostTextSize = 1.5;
constexpr int kFullVolume = 100;

struct ThemeName
{
    Settings::Theme theme;
    QStringView name;
};

constexpr std::array kThemes{
    ThemeName{.theme = Settings::Theme::Dark, .name = u"dark"},
    ThemeName{.theme = Settings::Theme::Light, .name = u"light"},
    ThemeName{.theme = Settings::Theme::Black, .name = u"black"},
    ThemeName{.theme = Settings::Theme::System, .name = u"system"},
};

/// In the order of Settings::Visualizer.
constexpr std::array<QStringView, 4> kVisualizers{u"mirror", u"bars", u"wave", u"off"};

Settings::Visualizer visualizerFrom(const QString& name)
{
    const auto found = std::ranges::find(kVisualizers, name);
    return found == kVisualizers.end()
               ? Settings::Visualizer::Mirror
               : static_cast<Settings::Visualizer>(std::distance(kVisualizers.begin(), found));
}

QString nameOf(Settings::Visualizer look)
{
    return kVisualizers.at(static_cast<size_t>(look)).toString();
}

} // namespace

Settings::Settings(QObject* parent)
    : Settings(paths::settingsFile(), parent)
{}

Settings::Settings(const QString& file, QObject* parent)
    : QObject(parent)
    , m_store(file, QSettings::IniFormat)
{}

Settings::~Settings() = default;

bool Settings::store(QStringView key, const QVariant& value)
{
    if (m_store.value(key) == value) {
        return false;
    }
    m_store.setValue(key, value);
    return true;
}

Settings::Theme Settings::theme() const
{
    const QString name = m_store.value(keys::kTheme).toString();
    const auto* const found = std::ranges::find(kThemes, name, &ThemeName::name);
    return found == kThemes.end() ? Theme::Dark : found->theme;
}

void Settings::setTheme(Theme theme)
{
    const auto* const found = std::ranges::find(kThemes, theme, &ThemeName::theme);
    if (found != kThemes.end() && store(keys::kTheme, found->name.toString())) {
        Q_EMIT themeChanged();
    }
}

double Settings::textSize() const
{
    bool number = false;
    const double size = m_store.value(keys::kTextSize).toDouble(&number);
    return number ? std::clamp(size, kLeastTextSize, kMostTextSize) : kLeastTextSize;
}

void Settings::setTextSize(double size)
{
    if (store(keys::kTextSize, std::clamp(size, kLeastTextSize, kMostTextSize))) {
        Q_EMIT textSizeChanged();
    }
}

bool Settings::coverColours() const
{
    return m_store.value(keys::kCoverColours, true).toBool();
}

void Settings::setCoverColours(bool on)
{
    if (store(keys::kCoverColours, on)) {
        Q_EMIT coverColoursChanged();
    }
}

Settings::Visualizer Settings::visualizer() const
{
    return visualizerFrom(m_store.value(keys::kVisualizer).toString());
}

void Settings::setVisualizer(Visualizer look)
{
    if (store(keys::kVisualizer, nameOf(look))) {
        Q_EMIT visualizerChanged();
    }
}

bool Settings::showsLyrics() const
{
    return m_store.value(keys::kLyrics, true).toBool();
}

void Settings::setShowsLyrics(bool shows)
{
    std::ignore = store(keys::kLyrics, shows);
}

bool Settings::keepsPlaying() const
{
    return m_store.value(keys::kKeepsPlaying, true).toBool();
}

void Settings::setKeepsPlaying(bool keeps)
{
    std::ignore = store(keys::kKeepsPlaying, keeps);
}

bool Settings::tellsSongs() const
{
    return m_store.value(keys::kTellsSongs, true).toBool();
}

void Settings::setTellsSongs(bool tells)
{
    std::ignore = store(keys::kTellsSongs, tells);
}

bool Settings::toldOfTray() const
{
    return m_store.value(keys::kToldOfTray, false).toBool();
}

void Settings::setToldOfTray()
{
    std::ignore = store(keys::kToldOfTray, true);
}

Settings::SmallPlayer Settings::smallPlayer() const
{
    const SmallPlayer usual;
    const auto flag = [this](QStringView key, bool otherwise) {
        return m_store.value(key, otherwise).toBool();
    };
    return {.look = visualizerFrom(m_store.value(keys::kSmallLook).toString()),
            .slim = flag(keys::kSmallSlim, usual.slim),
            .upNext = flag(keys::kSmallUpNext, usual.upNext),
            .lyrics = flag(keys::kSmallLyrics, usual.lyrics),
            .onTop = flag(keys::kSmallOnTop, usual.onTop),
            .rests = flag(keys::kSmallRests, usual.rests),
            .clear = std::clamp(m_store.value(keys::kSmallClear, usual.clear).toInt(), 0, kMostClear)};
}

void Settings::setSmallPlayer(const SmallPlayer& small)
{
    if (small == smallPlayer()) {
        return;
    }
    m_store.setValue(keys::kSmallLook, nameOf(small.look));
    m_store.setValue(keys::kSmallSlim, small.slim);
    m_store.setValue(keys::kSmallUpNext, small.upNext);
    m_store.setValue(keys::kSmallLyrics, small.lyrics);
    m_store.setValue(keys::kSmallOnTop, small.onTop);
    m_store.setValue(keys::kSmallRests, small.rests);
    m_store.setValue(keys::kSmallClear, small.clear);
    Q_EMIT smallPlayerChanged();
}

std::optional<QPoint> Settings::smallPlace() const
{
    const QVariant place = m_store.value(keys::kSmallPlace);
    return place.canConvert<QPoint>() ? std::optional(place.toPoint()) : std::nullopt;
}

void Settings::setSmallPlace(QPoint place)
{
    m_store.setValue(keys::kSmallPlace, place);
}

QString Settings::equalizer() const
{
    return m_store.value(keys::kEqualizer).toString();
}

void Settings::setEqualizer(const QString& text)
{
    if (store(keys::kEqualizer, text)) {
        Q_EMIT soundChanged();
    }
}

bool Settings::sameLoudness() const
{
    return m_store.value(keys::kSameLoudness, true).toBool();
}

void Settings::setSameLoudness(bool same)
{
    if (store(keys::kSameLoudness, same)) {
        Q_EMIT soundChanged();
    }
}

bool Settings::fades() const
{
    return m_store.value(keys::kFades, false).toBool();
}

void Settings::setFades(bool fades)
{
    if (store(keys::kFades, fades)) {
        Q_EMIT soundChanged();
    }
}

QString Settings::output() const
{
    return m_store.value(keys::kOutput).toString();
}

void Settings::setOutput(const QString& id)
{
    if (store(keys::kOutput, id)) {
        Q_EMIT soundChanged();
    }
}

int Settings::volume() const
{
    bool number = false;
    const int volume = m_store.value(keys::kVolume).toInt(&number);
    return number ? std::clamp(volume, 0, kFullVolume) : kFullVolume;
}

void Settings::setVolume(int volume)
{
    m_store.setValue(keys::kVolume, std::clamp(volume, 0, kFullVolume));
}

Share Settings::share() const
{
    const QString share = m_store.value(keys::kShare).toString();
    return share == u"familiar"_s ? Share::Familiar : share == u"new"_s ? Share::New : Share::Mix;
}

void Settings::setShare(Share share)
{
    const QString name = share == Share::Familiar ? u"familiar"_s : share == Share::New ? u"new"_s : u"mix"_s;
    if (store(keys::kShare, name)) {
        Q_EMIT picksChanged();
    }
}

bool Settings::goesOn() const
{
    return m_store.value(keys::kGoesOn, true).toBool();
}

void Settings::setGoesOn(bool goesOn)
{
    if (store(keys::kGoesOn, goesOn)) {
        Q_EMIT picksChanged();
    }
}

bool Settings::worksOffline() const
{
    return m_store.value(keys::kWorksOffline, false).toBool();
}

void Settings::setWorksOffline(bool offline)
{
    std::ignore = store(keys::kWorksOffline, offline);
}

bool Settings::looksForFiles() const
{
    return m_store.value(keys::kLooksForFiles, true).toBool();
}

void Settings::setLooksForFiles(bool looks)
{
    std::ignore = store(keys::kLooksForFiles, looks);
}

bool Settings::leavesOutToday() const
{
    return m_store.value(keys::kLeavesOutToday, true).toBool();
}

void Settings::setLeavesOutToday(bool leavesOut)
{
    if (store(keys::kLeavesOutToday, leavesOut)) {
        Q_EMIT picksChanged();
    }
}

QString Settings::chartCountry() const
{
    const QString country = m_store.value(keys::kChartCountry).toString();
    return country.size() == 2 ? country : QString();
}

void Settings::setChartCountry(const QString& country)
{
    m_store.setValue(keys::kChartCountry, country);
}

QStringList Settings::pastSearches() const
{
    return m_store.value(keys::kPastSearches).toStringList().mid(0, kMostPastSearches);
}

void Settings::addPastSearch(const QString& words)
{
    const QString said = words.simplified();
    if (said.isEmpty()) {
        return;
    }
    QStringList searches = pastSearches();
    searches.removeIf([&said](const QString& past) { return past.compare(said, Qt::CaseInsensitive) == 0; });
    searches.prepend(said);
    m_store.setValue(keys::kPastSearches, searches.mid(0, kMostPastSearches));
}

void Settings::clearPastSearches()
{
    m_store.remove(keys::kPastSearches);
}

QByteArray Settings::windowGeometry() const
{
    return m_store.value(keys::kWindowGeometry).toByteArray();
}

void Settings::setWindowGeometry(const QByteArray& geometry)
{
    m_store.setValue(keys::kWindowGeometry, geometry);
}

QJsonObject Settings::toBackup() const
{
    QJsonObject backup;
    for (const QStringView key : kInBackup) {
        if (const QVariant value = m_store.value(key); value.isValid()) {
            backup.insert(key, QJsonValue::fromVariant(value));
        }
    }
    return backup;
}

void Settings::fromBackup(const QJsonObject& backup)
{
    for (const QStringView key : kInBackup) {
        const QJsonValue value = backup.value(key);
        if (value.isBool() || value.isDouble() || value.isString() || value.isArray()) {
            std::ignore =
                store(key, value.isArray() ? QVariant(value.toVariant().toStringList()) : value.toVariant());
        }
    }
    Q_EMIT themeChanged();
    Q_EMIT textSizeChanged();
    Q_EMIT coverColoursChanged();
    Q_EMIT picksChanged();
    Q_EMIT visualizerChanged();
    Q_EMIT soundChanged();
    Q_EMIT smallPlayerChanged();
}

} // namespace olivia::core

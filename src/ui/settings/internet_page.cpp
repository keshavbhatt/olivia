#include "core/settings/settings.h"
#include "services/catalogue/youtube_music.h"
#include "services/engine/engine.h"
#include "services/network/proxies.h"
#include "tk/ui/buttons.h"
#include "tk/ui/fields.h"
#include "tk/ui/shared.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/country.h"
#include "ui/parts/engine_words.h"
#include "ui/settings/proxy_choice.h"
#include "ui/settings/setting_row.h"
#include "ui/settings/settings_sheet.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QPushButton>

using namespace Qt::StringLiterals;

namespace olivia::ui::settings_pages {

using core::Settings;

namespace {

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::Settings", text);
}

constexpr int kCountryWidth = 190;

QWidget* makeCountry(Settings& settings)
{
    using namespace tk::ui;
    auto* list = new QComboBox;
    list->setObjectName(u"country"_s);
    styleComboPopup(list);
    fitToPanel(list);
    const auto fit = [list] { list->setFixedWidth(scaled(kCountryWidth)); };
    QObject::connect(notifier(), &StyleNotifier::scaleChanged, list, fit);
    fit();
    const QString own = services::desktopCountry();
    const auto codeOf = [own](const QString& country) { return country == own ? QString() : country; };
    if (own.isEmpty()) {
        list->addItem(countryName(own), own);
    }
    const QStringList countries = musicCountries();
    for (const QString& country : countries) {
        list->addItem(countryName(country), codeOf(country));
    }
    if (list->findData(QString()) < 0) {
        list->insertItem(0, countryName(own), QString());
    }
    auto* row = new SettingRow(words("Country for charts and new music"), {}, list);
    const auto show = [row, list, own, &settings] {
        list->setCurrentIndex(
            qMax(0, list->findData(settings.country() == own ? QString() : settings.country())));
        row->setNote(settings.country().isEmpty() || settings.country() == own
                         ? words("From the desktop's region")
                         : words("Chosen here"));
    };
    QObject::connect(&settings, &Settings::countryChanged, row, show);
    show();
    QObject::connect(list, &QComboBox::activated, &settings,
                     [list, &settings] { settings.setCountry(list->currentData().toString()); });
    return row;
}

QWidget* makeEngine(services::Engine& engine)
{
    using namespace tk::ui;
    QPushButton* check = button(words("Check now"));
    check->setObjectName(u"checkEngine"_s);
    QObject::connect(check, &QPushButton::clicked, &engine, &services::Engine::look);
    auto* row = new SettingRow(words("Playback engine"), {}, check);
    const auto show = [row, check, &engine] {
        const services::Engine::Status status = engine.status();
        row->setNote(engine.isOffline() ? words("Not looked for while Olivia works offline")
                                        : EngineWords::state(status));
        check->setEnabled(!status.looking && !engine.isOffline());
    };
    QObject::connect(&engine, &services::Engine::changed, row, show);
    show();
    return row;
}

} // namespace

void fillInternet(const Music& music, tk::ui::SettingsPage& page)
{
    tk::ui::SettingsSection* section = onlySection(page, words("Internet"));
    section->addRow(makeCountry(music.settings), words("Country for charts and new music region"));
    section->addRow(new ProxyChoice(music.settings, music.proxies),
                    words("Proxy Address Test it SOCKS HTTP"));
    section->addRow(makeEngine(music.engine), words("Playback engine Check now update"));
}

} // namespace olivia::ui::settings_pages

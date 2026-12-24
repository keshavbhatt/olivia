#include "ui/parts/country.h"

#include <QCoreApplication>
#include <QLocale>

using namespace Qt::StringLiterals;

namespace olivia::ui {

bool isEverywhere(const QString& country)
{
    return country.isEmpty() || country == u"ZZ"_s;
}

QString countryName(const QString& country)
{
    return isEverywhere(country) ? QCoreApplication::translate("olivia::ui::Country", "Everywhere")
                                 : QLocale::territoryToString(QLocale::codeToTerritory(country));
}

} // namespace olivia::ui

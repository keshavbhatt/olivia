#include "ui/parts/country.h"

#include <QCoreApplication>
#include <QLocale>

#include <algorithm>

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

QStringList musicCountries()
{
    QStringList countries =
        u"AE AR AT AU AZ BA BD BE BG BH BO BR BY CA CH CL CO CR CY CZ DE DK DO DZ EC EE EG ES FI FR GB GE GH "
        "GR GT HK HN HR HU ID IE IL IN IQ IS IT JM JO JP KE KH KR KW KZ LA LB LI LK LT LU LV LY MA ME MK MT "
        "MX MY NG NI NL NO NP NZ OM PA PE PG PH PK PL PR PT PY QA RO RS RU SA SE SG SI SK SN SV TH TN TR TW "
        "TZ UA UG US UY VE VN YE ZA ZW"_s.split(u' ');
    std::ranges::sort(countries, [](const QString& one, const QString& other) {
        return countryName(one).localeAwareCompare(countryName(other)) < 0;
    });
    return countries;
}

} // namespace olivia::ui

// SPDX-FileCopyrightText: 2026 Keshav Bhatt (Ktechpit)
// SPDX-License-Identifier: LicenseRef-Ktechpit-Licensing-Module

#include "services/licensing/supporter.h"

#include "AccountLicenseManager.h"
#include "services/logging.h"

#include <QCoreApplication>
#include <QTimer>
#include <QUrlQuery>

using namespace Qt::StringLiterals;

namespace olivia::services {

namespace {

constexpr QStringView kServer = u"https://ktechpit.com/USS/public/";
const QString kSince = u"supporter/since"_s;

AccountLicenseConfig config()
{
    const QString server = kServer.toString();
    AccountLicenseConfig config;
    config.appCode = u"OLIVIA"_s;
    config.appName = u"Olivia"_s;
    // By the application's name, so a --profile has an account of its own.
    config.settingsOrgName = QCoreApplication::organizationName();
    config.settingsAppName = QCoreApplication::applicationName();
    config.checkStatusEndpoint = QString(server + u"check/status.php"_s);
    config.checkoutUrlTemplate = QString(server + u"checkout.php?slug=olivia&accountId=%1"_s);
    config.selfServicePortalUrl = QString(server + u"user/"_s);
    // Nothing is ever locked, so there is nothing to try out.
    config.evaluationDurationSecs = 0;
    return config;
}

} // namespace

Supporter::Supporter(QObject* parent)
    : QObject(parent)
{}

Supporter::~Supporter() = default;

void Supporter::start(bool online)
{
    if (const QString stand = qEnvironmentVariable("OLIVIA_DEBUG_SUPPORTER"); !stand.isEmpty()) {
        pretend(stand == u"1"_s);
    }
    if (m_manager != nullptr || m_pretended) {
        return;
    }
    m_manager = std::make_unique<AccountLicenseManager>(config());
    connect(m_manager.get(), &AccountLicenseManager::licenseCheckInProgressChanged, this,
            [this](bool checking) { m_checking = checking; });
    m_manager->ensureSerial();
    m_accountId = m_manager->serial();
    take(m_manager->hasPremiumAccess(), m_manager->storeValue(u"license/type"_s).toString());
    connect(m_manager.get(), &AccountLicenseManager::licenseStatusUpdated, this,
            [this](const AccountLicenseManager::LicenseStatus& status) {
                qCInfo(lcSupporter) << "supporter:" << status.active
                                    << (status.fromNetworkError ? "(last known)" : "");
                take(status.active, status.licenseType);
                const Answer answer = status.fromNetworkError ? Answer::Unreachable
                                      : status.active         ? Answer::Yes
                                                              : Answer::No;
                Q_EMIT answered(answer);
            });
    if (online) {
        m_manager->checkPurchase(m_accountId);
    }
}

void Supporter::check()
{
    if (m_pretended) {
        const Answer answer = *m_pretended;
        QTimer::singleShot(0, this, [this, answer] {
            take(answer == Answer::Yes || m_supporter, u"lifetime"_s);
            Q_EMIT answered(answer);
        });
    } else if (m_manager != nullptr && !m_checking) {
        m_manager->checkPurchase(m_accountId, true);
    }
}

void Supporter::take(bool supporter, const QString& type)
{
    const bool before = m_supporter;
    m_supporter = supporter;
    m_byPass = type.contains(u"pass"_s, Qt::CaseInsensitive);
    m_forLife = type.contains(u"lifetime"_s, Qt::CaseInsensitive);
    if (m_manager != nullptr) {
        m_since = m_manager->storeValue(kSince).toDate();
    }
    if (supporter && !m_since.isValid()) {
        m_since = QDate::currentDate();
        if (m_manager != nullptr) {
            m_manager->setStoreValue(kSince, m_since);
        }
    }
    if (supporter != before) {
        Q_EMIT changed();
    }
}

void Supporter::pretend(bool supporter, std::optional<Answer> answer)
{
    m_pretended = answer.value_or(supporter ? Answer::Yes : Answer::No);
    m_accountId = u"K7Q2M9XD4PLR8TNW3HCF6BYZ"_s;
    take(supporter, u"lifetime"_s);
}

QUrl Supporter::checkoutUrl(const QString& source) const
{
    QUrl url(config().checkoutUrlTemplate.arg(m_accountId));
    QUrlQuery query(url);
    query.addQueryItem(u"source"_s, source);
    url.setQuery(query);
    return url;
}

QUrl Supporter::purchasesUrl() const
{
    return QUrl(config().selfServicePortalUrl);
}

QUrl Supporter::passUrl() const
{
    QUrl url(QString(kServer.toString() + u"user/ktechpit_pass.php"_s));
    url.setQuery(QUrlQuery{{u"app"_s, u"olivia"_s}, {u"acc_id"_s, m_accountId}});
    return url;
}

} // namespace olivia::services

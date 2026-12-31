// SPDX-FileCopyrightText: 2026 Keshav Bhatt (Ktechpit)
// SPDX-License-Identifier: MIT
#include "AppCatalog.h"

#include "AppLinks.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPainter>
#include <QPointer>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

#include <algorithm>

using namespace Qt::StringLiterals;

// Q_INIT_RESOURCE must not be called from inside a namespace.
static void initKtechpitAppsResources()
{
    Q_INIT_RESOURCE(ktechpit_apps);
}

namespace ktechpit {

namespace {

constexpr int kSchema = 1;
QPointer<AppCatalog> s_instance;

QString userAgent(const QString& host)
{
    return u"KtechpitApps/1 (%1)"_s.arg(host.isEmpty() ? u"unknown"_s : host);
}

QStringList stringList(const QJsonValue& value)
{
    QStringList out;
    const QJsonArray array = value.toArray();
    for (const QJsonValue& v : array) {
        if (v.isString() && !v.toString().isEmpty()) {
            out << v.toString();
        }
    }
    return out;
}

} // namespace

void AppCatalog::init(const CatalogConfig& config)
{
    if (s_instance) {
        return;
    }
    s_instance = new AppCatalog(config, QCoreApplication::instance());
}

AppCatalog* AppCatalog::instance()
{
    if (!s_instance) {
        init(CatalogConfig{});
    }
    return s_instance;
}

AppCatalog::AppCatalog(const CatalogConfig& config, QObject* parent)
    : QObject(parent)
    , m_config(config)
{
    initKtechpitAppsResources();
    load();
    QTimer::singleShot(std::max(0, m_config.refreshDelayMs), this, [this] {
        const QFileInfo cached(cacheDir() + u"/catalog.json"_s);
        const bool stale = !cached.exists()
                           || cached.lastModified().daysTo(QDateTime::currentDateTime()) >= m_config.refreshDays;
        if (stale) {
            refresh();
        } else {
            fetchIcons();
        }
    });
}

QString AppCatalog::cacheDir() const
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/ktechpit-apps"_s;
}

void AppCatalog::load()
{
    // The cached download wins over the bundled copy when it parses.
    const QStringList paths{cacheDir() + u"/catalog.json"_s, u":/ktechpit-apps/catalog.json"_s};
    for (const QString& path : paths) {
        QFile file(path);
        if (file.open(QIODevice::ReadOnly) && adopt(file.readAll())) {
            return;
        }
    }
}

bool AppCatalog::adopt(const QByteArray& json)
{
    bool ok = false;
    QList<AppInfo> apps = parse(json, &ok);
    if (!ok || apps.isEmpty()) {
        return false;
    }
    m_apps = std::move(apps);
    Q_EMIT changed();
    return true;
}

void AppCatalog::refresh()
{
    if (m_refreshing) {
        return;
    }
    m_refreshing = true;
    if (!m_network) {
        m_network = new QNetworkAccessManager(this);
        m_network->setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
        m_network->setTransferTimeout(30000);
    }
    QNetworkRequest request(m_config.catalogUrl);
    request.setHeader(QNetworkRequest::UserAgentHeader, userAgent(m_config.hostAppId));
    QNetworkReply* reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        m_refreshing = false;
        // On any failure keep what we have; the next start tries again.
        const QByteArray body = reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray();
        if (body.isEmpty() || !adopt(body)) {
            Q_EMIT refreshFinished(false);
            return;
        }
        QDir().mkpath(cacheDir());
        QSaveFile file(cacheDir() + u"/catalog.json"_s);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(body);
            file.commit();
        }
        Q_EMIT refreshFinished(true);
        fetchIcons();
    });
}

QList<AppInfo> AppCatalog::parse(const QByteArray& json, bool* ok)
{
    if (ok) {
        *ok = false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    const QJsonObject root = doc.object();
    if (root.value(u"schema"_s).toInt() != kSchema) {
        return {};
    }
    QList<AppInfo> apps;
    const QJsonArray array = root.value(u"apps"_s).toArray();
    for (const QJsonValue& v : array) {
        const QJsonObject o = v.toObject();
        AppInfo app;
        app.id = o.value(u"id"_s).toString();
        app.name = o.value(u"name"_s).toString();
        if (app.id.isEmpty() || app.name.isEmpty()) {
            continue;
        }
        app.title = o.value(u"title"_s).toString(app.name);
        app.summary = o.value(u"summary"_s).toString();
        app.type = o.value(u"type"_s).toString(u"freeware"_s);
        app.platforms = stringList(o.value(u"platforms"_s));
        app.trending = std::clamp(o.value(u"trending"_s).toInt(0), 0, 5);
        app.icon = QUrl(o.value(u"icon"_s).toString());
        app.page = QUrl(o.value(u"page"_s).toString());
        app.snap = o.value(u"snap"_s).toString();
        app.flatpak = o.value(u"flatpak"_s).toString();
        apps << app;
    }
    if (ok) {
        *ok = true;
    }
    return apps;
}

QString AppCatalog::currentPlatform()
{
#if defined(Q_OS_WIN)
    return u"Windows"_s;
#elif defined(Q_OS_MACOS)
    return u"macOS"_s;
#else
    return u"Linux"_s;
#endif
}

QList<AppInfo> AppCatalog::apps() const
{
    const QString platform = currentPlatform();
    QList<AppInfo> out;
    for (const AppInfo& app : m_apps) {
        if (app.id == m_config.hostAppId) {
            continue;
        }
        if (!app.platforms.isEmpty() && !app.platforms.contains(platform)) {
            continue;
        }
        if (AppLinks::isInstalled(app)) {
            continue;
        }
        out << app;
    }
    return out;
}

QList<AppInfo> AppCatalog::allApps() const
{
    const QString platform = currentPlatform();
    QList<AppInfo> out;
    for (const AppInfo& app : m_apps) {
        if (app.id != m_config.hostAppId && (app.platforms.isEmpty() || app.platforms.contains(platform))) {
            out << app;
        }
    }
    return out;
}

QList<AppInfo> AppCatalog::randomApps(int count) const
{
    const QString record = cacheDir() + u"/shown.txt"_s;
    if (!m_shownLoaded) {
        m_shownLoaded = true;
        QFile file(record);
        if (file.open(QIODevice::ReadOnly)) {
            m_shown = QString::fromUtf8(file.readAll()).split(u'\n', Qt::SkipEmptyParts);
        }
    }
    const QList<AppInfo> picked = takeTurns(apps(), count, m_shown, *QRandomGenerator::global());
    QDir().mkpath(cacheDir());
    QSaveFile file(record);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(m_shown.join(u'\n').toUtf8());
        file.commit();
    }
    return picked;
}

QList<AppInfo> AppCatalog::takeTurns(const QList<AppInfo>& pool, int count, QStringList& shown,
                                     QRandomGenerator& random)
{
    const auto without = [&pool](const QStringList& ids) {
        QList<AppInfo> left;
        for (const AppInfo& app : pool) {
            if (!ids.contains(app.id)) {
                left << app;
            }
        }
        return left;
    };
    // Apps gone from the pool (installed since, or no longer listed) leave the round.
    shown.removeIf([&pool](const QString& id) {
        return std::none_of(pool.begin(), pool.end(), [&id](const AppInfo& app) { return app.id == id; });
    });
    QList<AppInfo> out = randomApps(without(shown), count, random);
    QStringList picked;
    for (const AppInfo& app : std::as_const(out)) {
        picked << app.id;
    }
    if (out.size() >= count || out.size() == pool.size()) {
        shown << picked;
        return out;
    }
    // Every app has had its turn: a new round, which does not start with the apps shown last.
    const QStringList last = shown.mid(std::max<qsizetype>(0, shown.size() - count)) + picked;
    QList<AppInfo> rest = without(last);
    if (rest.size() < count - out.size()) {
        rest = without(picked);
    }
    const QList<AppInfo> more = randomApps(rest, count - static_cast<int>(out.size()), random);
    // What is shown now counts in the new round too, so none of it comes straight back.
    shown = picked;
    for (const AppInfo& app : more) {
        shown << app.id;
    }
    return out + more;
}

int AppCatalog::weight(const AppInfo& app)
{
    return app.trending > 0 ? 7 - app.trending : 1;
}

QList<AppInfo> AppCatalog::randomApps(QList<AppInfo> pool, int count, QRandomGenerator& random)
{
    // Weighted draw without repeats: trending apps come up more often, every app can come up.
    QList<AppInfo> out;
    while (out.size() < count && !pool.isEmpty()) {
        quint32 total = 0;
        for (const AppInfo& app : std::as_const(pool)) {
            total += static_cast<quint32>(weight(app));
        }
        quint32 roll = random.bounded(total);
        qsizetype index = 0;
        while (roll >= static_cast<quint32>(weight(pool.at(index)))) {
            roll -= static_cast<quint32>(weight(pool.at(index)));
            ++index;
        }
        out << pool.takeAt(index);
    }
    return out;
}

void AppCatalog::setEnabled(bool enabled)
{
    if (m_enabled == enabled) {
        return;
    }
    m_enabled = enabled;
    Q_EMIT enabledChanged(enabled);
}

QPixmap AppCatalog::placeholderIcon(const QString& name, int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    // A stable colour per name, so the tile does not change between runs.
    const uint hash = qHash(name, 0U);
    p.setBrush(QColor::fromHsl(static_cast<int>(hash % 360U), 140, 110));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(QRectF(0, 0, size, size), size * 0.22, size * 0.22);
    QFont font = p.font();
    font.setBold(true);
    font.setPixelSize(std::max(8, size / 2));
    p.setFont(font);
    p.setPen(Qt::white);
    p.drawText(QRect(0, 0, size, size), Qt::AlignCenter, name.left(1).toUpper());
    return pixmap;
}

QPixmap AppCatalog::icon(const AppInfo& app, int size) const
{
    const qreal dpr = qGuiApp ? qGuiApp->devicePixelRatio() : 1.0;
    const int px = static_cast<int>(size * dpr);
    const QString cached = cacheDir() + u"/icons/"_s + app.id + u".png"_s;
    const QStringList paths{cached, u":/ktechpit-apps/icons/"_s + app.id + u".png"_s};
    for (const QString& path : paths) {
        QPixmap pixmap(path);
        if (!pixmap.isNull()) {
            pixmap = pixmap.scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            pixmap.setDevicePixelRatio(dpr);
            return pixmap;
        }
    }
    fetchIcon(app);
    return placeholderIcon(app.name, size);
}

QUrl AppCatalog::iconOnDisk(const QString& id) const
{
    const QString cached = cacheDir() + u"/icons/"_s + id;
    if (QFileInfo::exists(cached + u".png"_s)) {
        QFile source(cached + u".url"_s);
        // An icon saved before its address was kept counts as out of date.
        return source.open(QIODevice::ReadOnly) ? QUrl(QString::fromUtf8(source.readAll().trimmed())) : QUrl();
    }
    if (!m_bundledIconsLoaded) {
        m_bundledIconsLoaded = true;
        QFile bundled(u":/ktechpit-apps/catalog.json"_s);
        if (bundled.open(QIODevice::ReadOnly)) {
            const QList<AppInfo> apps = parse(bundled.readAll());
            for (const AppInfo& app : apps) {
                if (QFileInfo::exists(u":/ktechpit-apps/icons/"_s + app.id + u".png"_s)) {
                    m_bundledIcons.insert(app.id, app.icon);
                }
            }
        }
    }
    return m_bundledIcons.value(id);
}

QList<AppInfo> AppCatalog::iconsToFetch(const QList<AppInfo>& apps, const QHash<QString, QUrl>& onDisk)
{
    QList<AppInfo> out;
    for (const AppInfo& app : apps) {
        if (app.icon.isValid() && onDisk.value(app.id) != app.icon) {
            out << app;
        }
    }
    return out;
}

void AppCatalog::fetchIcons() const
{
    const QList<AppInfo> all = allApps();
    QHash<QString, QUrl> onDisk;
    for (const AppInfo& app : all) {
        onDisk.insert(app.id, iconOnDisk(app.id));
    }
    const QList<AppInfo> wanted = iconsToFetch(all, onDisk);
    for (const AppInfo& app : wanted) {
        fetchIcon(app);
    }
}

void AppCatalog::fetchIcon(const AppInfo& app) const
{
    if (!app.icon.isValid() || m_iconRequests.contains(app.icon)) {
        return;
    }
    m_iconRequests.insert(app.icon);
    auto* self = const_cast<AppCatalog*>(this);
    if (!self->m_network) {
        self->m_network = new QNetworkAccessManager(self);
        self->m_network->setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
        self->m_network->setTransferTimeout(30000);
    }
    QNetworkRequest request(app.icon);
    request.setHeader(QNetworkRequest::UserAgentHeader, userAgent(m_config.hostAppId));
    QNetworkReply* reply = self->m_network->get(request);
    const QString id = app.id;
    const QUrl url = app.icon;
    connect(reply, &QNetworkReply::finished, self, [self, reply, id, url] {
        reply->deleteLater();
        QPixmap pixmap;
        if (reply->error() != QNetworkReply::NoError || !pixmap.loadFromData(reply->readAll())) {
            return;
        }
        const QString dir = self->cacheDir() + u"/icons"_s;
        QDir().mkpath(dir);
        if (!pixmap.scaled(128, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                 .save(dir + u"/"_s + id + u".png"_s, "PNG")) {
            return;
        }
        QSaveFile source(dir + u"/"_s + id + u".url"_s);
        if (source.open(QIODevice::WriteOnly)) {
            source.write(url.toString(QUrl::FullyEncoded).toUtf8());
            source.commit();
        }
        Q_EMIT self->iconReady(id);
    });
}

} // namespace ktechpit

// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Spectralis - Minecraft Launcher
 *  Copyright (C) 2026 Spectralis Contributors
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 */

#include "SpectralisDefender.h"

#include <QHostAddress>
#include <QMetaObject>
#include <QMutexLocker>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QStringList>

namespace {
constexpr int kMaxStoredAlerts = 100;

bool domainMatches(const QString& host, const QString& suffix)
{
    return host == suffix || host.endsWith(QLatin1Char('.') + suffix);
}

QString sanitizeUrlForDisplay(const QUrl& url)
{
    QUrl clean = url;
    clean.setUserInfo(QString());
    clean.setQuery(QString());
    clean.setFragment(QString());
    return clean.toString();
}

const QStringList& trustedDomainSuffixes()
{
    static const QStringList s_trusted = {
        // Mojang / Microsoft / Xbox / Azure
        QStringLiteral("minecraft.net"),
        QStringLiteral("mojang.com"),
        QStringLiteral("minecraftservices.com"),
        QStringLiteral("microsoft.com"),
        QStringLiteral("microsoftonline.com"),
        QStringLiteral("live.com"),
        QStringLiteral("xboxlive.com"),
        QStringLiteral("azure.com"),
        QStringLiteral("akamaized.net"),
        QStringLiteral("windows.net"),
        QStringLiteral("msauth.net"),
        QStringLiteral("msftauth.net"),

        // Mod platforms, loaders, and CDNs
        QStringLiteral("modrinth.com"),
        QStringLiteral("curseforge.com"),
        QStringLiteral("forgecdn.net"),
        QStringLiteral("fabricmc.net"),
        QStringLiteral("minecraftforge.net"),
        QStringLiteral("neoforged.net"),
        QStringLiteral("quiltmc.org"),
        QStringLiteral("liteloader.com"),
        QStringLiteral("atlauncher.com"),
        QStringLiteral("feed-the-beast.com"),
        QStringLiteral("modpacks.ch"),
        QStringLiteral("technicpack.net"),
        QStringLiteral("creeperhost.net"),
        QStringLiteral("r2.cloudflarestorage.com"),

        // Launcher ecosystem, metadata, git hosts, log uploaders, Java runtimes, translator
        QStringLiteral("prismlauncher.org"),
        QStringLiteral("github.com"),
        QStringLiteral("githubusercontent.com"),
        QStringLiteral("githubassets.com"),
        QStringLiteral("gitlab.com"),
        QStringLiteral("codeberg.org"),
        QStringLiteral("mclo.gs"),
        QStringLiteral("paste.ee"),
        QStringLiteral("paste.gg"),
        QStringLiteral("0x0.st"),
        QStringLiteral("hastebin.com"),
        QStringLiteral("adoptium.net"),
        QStringLiteral("azul.com"),
        QStringLiteral("bell-sw.com"),
        QStringLiteral("translate.googleapis.com"),
        QStringLiteral("ely.by"),
        QStringLiteral("authlib-injector.yushi.moe"),
        QStringLiteral("imgur.com"),
        QStringLiteral("gravatar.com"),
    };
    return s_trusted;
}

const QStringList& tunnelDomainSuffixes()
{
    static const QStringList s_tunnels = {
        QStringLiteral("ngrok.io"),
        QStringLiteral("ngrok-free.app"),
        QStringLiteral("ngrok.app"),
        QStringLiteral("trycloudflare.com"),
        QStringLiteral("localtunnel.me"),
        QStringLiteral("loca.lt"),
        QStringLiteral("serveo.net"),
        QStringLiteral("webhook.site"),
        QStringLiteral("pipedream.net"),
        QStringLiteral("requestbin.net"),
        QStringLiteral("oastify.com"),
        QStringLiteral("interact.sh"),
    };
    return s_tunnels;
}

const QStringList& shortenerDomainSuffixes()
{
    static const QStringList s_shorteners = {
        QStringLiteral("bit.ly"),
        QStringLiteral("tinyurl.com"),
        QStringLiteral("t.co"),
        QStringLiteral("cutt.ly"),
        QStringLiteral("is.gd"),
        QStringLiteral("shorturl.at"),
        QStringLiteral("rb.gy"),
        QStringLiteral("grabify.link"),
        QStringLiteral("iplogger.org"),
        QStringLiteral("iplogger.com"),
    };
    return s_shorteners;
}
}  // namespace

SpectralisDefender::SpectralisDefender(QObject* parent) : QObject(parent) {}

SpectralisDefender& SpectralisDefender::instance()
{
    static SpectralisDefender s_instance;
    return s_instance;
}

bool SpectralisDefender::isTrustedHost(const QString& rawHost)
{
    const QString host = rawHost.trimmed().toLower();
    if (host.isEmpty()) {
        return false;
    }
    if (host == QStringLiteral("localhost") || host == QStringLiteral("127.0.0.1") || host == QStringLiteral("::1")) {
        return true;
    }
    for (const QString& suffix : trustedDomainSuffixes()) {
        if (domainMatches(host, suffix)) {
            return true;
        }
    }
    return false;
}

SpectralisDefender::Verdict SpectralisDefender::inspectUrl(const QUrl& url, const QString& method)
{
    Verdict v;
    if (!url.isValid() || url.isRelative() || url.isLocalFile()) {
        return v;
    }

    const QString scheme = url.scheme().toLower();
    if (scheme != QStringLiteral("http") && scheme != QStringLiteral("https")) {
        v.suspicious = true;
        v.severity = Severity::HighRisk;
        v.host = url.host().toLower();
        v.reason = tr("Non-web URL scheme (%1)").arg(scheme);
        return v;
    }

    const QString host = url.host().trimmed().toLower();
    const QString pathLower = url.path().toLower();
    v.host = host;

    if (host.isEmpty()) {
        return v;
    }

    // 1. Localhost is safe (e.g., OAuth redirect)
    if (host == QStringLiteral("localhost") || host == QStringLiteral("127.0.0.1") || host == QStringLiteral("::1")) {
        return v;
    }

    // 2. High-risk webhook / data exfiltration endpoints
    if ((domainMatches(host, QStringLiteral("discord.com")) || domainMatches(host, QStringLiteral("discordapp.com"))) &&
        pathLower.contains(QStringLiteral("/api/webhooks"))) {
        v.suspicious = true;
        v.severity = Severity::HighRisk;
        v.reason = tr("Discord webhook endpoint (potential data exfiltration)");
        return v;
    }
    if (host == QStringLiteral("api.telegram.org") && pathLower.contains(QStringLiteral("/bot"))) {
        v.suspicious = true;
        v.severity = Severity::HighRisk;
        v.reason = tr("Telegram Bot API endpoint (potential data exfiltration)");
        return v;
    }

    // 3. Tunneling / webhook-capture services
    for (const QString& suffix : tunnelDomainSuffixes()) {
        if (domainMatches(host, suffix)) {
            v.suspicious = true;
            v.severity = Severity::HighRisk;
            v.reason = tr("Temporary tunnel or capture host (%1)").arg(host);
            return v;
        }
    }

    // 4. URL shorteners / IP loggers
    for (const QString& suffix : shortenerDomainSuffixes()) {
        if (domainMatches(host, suffix)) {
            v.suspicious = true;
            v.severity = Severity::HighRisk;
            v.reason = tr("URL shortener or redirector (%1)").arg(host);
            return v;
        }
    }

    // 5. Raw IP literal
    QHostAddress ipAddr;
    if (ipAddr.setAddress(host)) {
        v.suspicious = true;
        v.severity = Severity::HighRisk;
        v.reason = tr("Direct IP address instead of a domain (%1)").arg(host);
        return v;
    }

    // 6. Punycode / IDN lookalike domain
    if (host.contains(QStringLiteral("xn--"))) {
        v.suspicious = true;
        v.severity = Severity::HighRisk;
        v.reason = tr("Punycode / lookalike domain (%1)").arg(host);
        return v;
    }

    // 7. Unencrypted HTTP
    if (scheme == QStringLiteral("http")) {
        v.suspicious = true;
        v.severity = Severity::HighRisk;
        v.reason = tr("Unencrypted HTTP connection (%1)").arg(host);
        return v;
    }

    // 8. Known trusted domains pass cleanly
    if (isTrustedHost(host)) {
        return v;
    }

    // 9. Unknown external host -> gentle non-blocking warning
    v.suspicious = true;
    v.severity = Severity::Unverified;
    const QString upperMethod = method.toUpper();
    if (upperMethod == QStringLiteral("POST") || upperMethod == QStringLiteral("PUT")) {
        v.reason = tr("Sending data (%1) to unverified host: %2").arg(upperMethod, host);
    } else {
        v.reason = tr("Unverified external host: %1").arg(host);
    }
    return v;
}

SpectralisDefender::Verdict SpectralisDefender::inspectCommand(const QString& command)
{
    Verdict v;
    const QString trimmed = command.trimmed();
    if (trimmed.isEmpty()) {
        return v;
    }

    static const QRegularExpression s_suspiciousCmd(
        QStringLiteral("\\b(curl|wget|powershell|pwsh|invoke-webrequest|invoke-restmethod|iwr|certutil|bitsadmin|ncat|netcat)\\b|"
                       "discord(app)?\\.com/api/webhooks|api\\.telegram\\.org/bot"),
        QRegularExpression::CaseInsensitiveOption);

    const auto match = s_suspiciousCmd.match(trimmed);
    if (match.hasMatch()) {
        v.suspicious = true;
        v.severity = Severity::HighRisk;
        v.reason = tr("Custom command invokes external network tool (%1)").arg(match.captured(0));
    }
    return v;
}

void SpectralisDefender::recordAlert(const QString& method, const QUrl& url, const Verdict& verdict)
{
    if (!verdict.suspicious) {
        return;
    }

    int newCount = 0;
    {
        QMutexLocker locker(&m_mutex);
        const QDateTime now = QDateTime::currentDateTime();
        // Deduplicate identical alerts within 5 seconds
        if (!m_alerts.isEmpty()) {
            const auto& last = m_alerts.front();
            if (last.host == verdict.host && last.method == method && last.reason == verdict.reason &&
                last.timestamp.secsTo(now) < 5) {
                return;
            }
        }

        Alert alert;
        alert.timestamp = now;
        alert.method = method;
        alert.host = verdict.host;
        alert.safeUrl = sanitizeUrlForDisplay(url);
        alert.reason = verdict.reason;
        alert.severity = verdict.severity;

        m_alerts.prepend(alert);
        while (m_alerts.size() > kMaxStoredAlerts) {
            m_alerts.removeLast();
        }
        newCount = m_alerts.size();
    }

    QMetaObject::invokeMethod(
        this, [this, newCount]() { emit alertsChanged(newCount); }, Qt::QueuedConnection);
}

QList<SpectralisDefender::Alert> SpectralisDefender::alerts() const
{
    QMutexLocker locker(&m_mutex);
    return m_alerts;
}

int SpectralisDefender::alertCount() const
{
    QMutexLocker locker(&m_mutex);
    return m_alerts.size();
}

void SpectralisDefender::clearAlerts()
{
    {
        QMutexLocker locker(&m_mutex);
        if (m_alerts.isEmpty()) {
            return;
        }
        m_alerts.clear();
    }
    emit alertsChanged(0);
}

bool SpectralisDefender::isEnabled() const
{
    return m_enabled.load(std::memory_order_relaxed);
}

void SpectralisDefender::setEnabled(bool enabled)
{
    const bool prev = m_enabled.exchange(enabled, std::memory_order_relaxed);
    if (prev != enabled) {
        emit enabledChanged(enabled);
    }
}

DefenderNetworkAccessManager::DefenderNetworkAccessManager(QObject* parent) : QNetworkAccessManager(parent) {}

QNetworkReply* DefenderNetworkAccessManager::createRequest(Operation op, const QNetworkRequest& request, QIODevice* outgoingData)
{
    if (!SpectralisDefender::instance().isEnabled()) {
        return QNetworkAccessManager::createRequest(op, request, outgoingData);
    }

    QString method;
    bool isUploadOrWrite = false;
    switch (op) {
        case HeadOperation:
            method = QStringLiteral("HEAD");
            break;
        case GetOperation:
            method = QStringLiteral("GET");
            break;
        case PutOperation:
            method = QStringLiteral("PUT");
            isUploadOrWrite = true;
            break;
        case PostOperation:
            method = QStringLiteral("POST");
            isUploadOrWrite = true;
            break;
        case DeleteOperation:
            method = QStringLiteral("DELETE");
            isUploadOrWrite = true;
            break;
        case CustomOperation:
            method = QString::fromLatin1(request.attribute(QNetworkRequest::CustomVerbAttribute).toByteArray());
            if (method.isEmpty()) {
                method = QStringLiteral("CUSTOM");
            }
            isUploadOrWrite = true;
            break;
        default:
            method = QStringLiteral("OTHER");
            break;
    }

    const QUrl url = request.url();
    const auto verdict = SpectralisDefender::inspectUrl(url, method);
    if (verdict.suspicious && (isUploadOrWrite || verdict.severity == SpectralisDefender::Severity::HighRisk)) {
        SpectralisDefender::instance().recordAlert(method, url, verdict);
    }

    return QNetworkAccessManager::createRequest(op, request, outgoingData);
}

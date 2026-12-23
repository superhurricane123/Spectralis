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

#include "YggdrasilStep.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QUrl>
#include <QUuid>

#include "Application.h"
#include "net/RawHeaderProxy.h"

namespace {
const QString kElyByDefaultUrl = QStringLiteral("https://authserver.ely.by/api/authlib-injector");
}

QString YggdrasilStep::normalizeServerUrl(const QString& rawUrl)
{
    QString trimmed = rawUrl.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    while (trimmed.endsWith(QLatin1Char('/'))) {
        trimmed.chop(1);
    }

    const QUrl url(trimmed);
    if (!url.isValid() || url.isRelative() || url.host().isEmpty()) {
        return {};
    }
    if (url.scheme().toLower() != QStringLiteral("https")) {
        return {};
    }

    const QString hostLower = url.host().toLower();
    if ((hostLower == QStringLiteral("ely.by") || hostLower == QStringLiteral("authserver.ely.by")) &&
        (url.path().isEmpty() || url.path() == QStringLiteral("/"))) {
        return kElyByDefaultUrl;
    }

    return trimmed;
}

bool YggdrasilStep::isValidServerUrl(const QString& rawUrl)
{
    return !normalizeServerUrl(rawUrl).isEmpty();
}

YggdrasilStep::YggdrasilStep(AccountData* data, const QString& username, const QString& password, bool isRefresh)
    : AuthStep(data), m_username(username), m_password(password), m_isRefresh(isRefresh)
{}

QString YggdrasilStep::describe()
{
    return m_isRefresh ? tr("Refreshing Yggdrasil session...") : tr("Signing in to Yggdrasil server...");
}

void YggdrasilStep::abort()
{
    if (m_task) {
        m_task->abort();
    }
}

void YggdrasilStep::perform()
{
    const QString baseUrl = normalizeServerUrl(m_data->yggdrasilUrl);
    if (baseUrl.isEmpty()) {
        emit finished(AccountTaskState::STATE_FAILED_HARD, tr("Authentication server URL must use HTTPS."));
        return;
    }
    m_data->yggdrasilUrl = baseUrl;

    QString clientToken = m_data->yggdrasilToken.extra.value(QStringLiteral("clientToken")).toString();
    if (clientToken.isEmpty()) {
        clientToken = QUuid::createUuid().toString(QUuid::Id128);
        m_data->yggdrasilToken.extra[QStringLiteral("clientToken")] = clientToken;
    }

    QJsonObject payload;
    QUrl endpoint;

    if (m_isRefresh) {
        if (m_data->yggdrasilToken.token.isEmpty()) {
            emit finished(AccountTaskState::STATE_FAILED_HARD, tr("Session token is missing. Please sign in again."));
            return;
        }
        endpoint = QUrl(baseUrl + QStringLiteral("/authserver/refresh"));
        payload[QStringLiteral("accessToken")] = m_data->yggdrasilToken.token;
        payload[QStringLiteral("clientToken")] = clientToken;
        payload[QStringLiteral("requestUser")] = false;
    } else {
        endpoint = QUrl(baseUrl + QStringLiteral("/authserver/authenticate"));
        QJsonObject agent;
        agent[QStringLiteral("name")] = QStringLiteral("Minecraft");
        agent[QStringLiteral("version")] = 1;
        payload[QStringLiteral("agent")] = agent;
        payload[QStringLiteral("username")] = m_username;
        payload[QStringLiteral("password")] = m_password;
        payload[QStringLiteral("clientToken")] = clientToken;
        payload[QStringLiteral("requestUser")] = false;
    }

    // Clear password from memory immediately after serializing request body
    const QByteArray body = QJsonDocument(payload).toJson(QJsonDocument::Compact);
    m_password.fill(QLatin1Char('\0'));
    m_password.clear();

    auto headers = QList<Net::HeaderPair>{
        { "Content-Type", "application/json" },
        { "Accept", "application/json" },
    };
    auto [request, response] = Net::Request::makeByteArray(endpoint, body);
    m_request = request;
    m_request->addHeaderProxy(std::make_unique<Net::RawHeaderProxy>(headers));

    m_task.reset(new NetJob("YggdrasilStep", APPLICATION->network()));
    m_task->setAskRetry(false);
    m_task->addNetAction(m_request);
    connect(m_task.get(), &Task::finished, this, [this, response]() { onRequestDone(response); });
    m_task->start();
}

void YggdrasilStep::onRequestDone(QByteArray* response)
{
    const auto doc = response ? QJsonDocument::fromJson(*response) : QJsonDocument{};
    const QJsonObject obj = doc.isObject() ? doc.object() : QJsonObject{};

    if (m_request->error() != QNetworkReply::NoError) {
        QString serverError = obj.value(QStringLiteral("errorMessage")).toString().trimmed();
        if (serverError.isEmpty()) {
            serverError = obj.value(QStringLiteral("error")).toString().trimmed();
        }

        if (m_request->error() == QNetworkReply::HostNotFoundError || m_request->error() == QNetworkReply::ConnectionRefusedError ||
            m_request->error() == QNetworkReply::TimeoutError || m_request->error() == QNetworkReply::TemporaryNetworkFailureError ||
            m_request->error() == QNetworkReply::UnknownNetworkError) {
            emit finished(AccountTaskState::STATE_OFFLINE,
                          serverError.isEmpty() ? tr("Could not reach the authentication server.") : serverError);
            return;
        }

        if (serverError.contains(QStringLiteral("two factor"), Qt::CaseInsensitive) ||
            serverError.contains(QStringLiteral("totp"), Qt::CaseInsensitive)) {
            emit finished(AccountTaskState::STATE_FAILED_SOFT,
                          tr("Two-factor authentication (2FA) is enabled on this account. Please enter your 2FA code."));
            return;
        }

        const bool isAuthFailure = (m_request->replyStatusCode() == 401 || m_request->replyStatusCode() == 403);
        emit finished(isAuthFailure ? AccountTaskState::STATE_FAILED_HARD : AccountTaskState::STATE_FAILED_SOFT,
                      serverError.isEmpty() ? m_request->errorString() : serverError);
        return;
    }

    const QString accessToken = obj.value(QStringLiteral("accessToken")).toString();
    const QString clientToken = obj.value(QStringLiteral("clientToken")).toString();
    QJsonObject profile = obj.value(QStringLiteral("selectedProfile")).toObject();

    if (profile.isEmpty()) {
        const QJsonArray available = obj.value(QStringLiteral("availableProfiles")).toArray();
        if (!available.isEmpty()) {
            profile = available.first().toObject();
        }
    }

    const QString profileId = profile.value(QStringLiteral("id")).toString().trimmed();
    const QString profileName = profile.value(QStringLiteral("name")).toString().trimmed();

    if (accessToken.isEmpty() || profileId.isEmpty() || profileName.isEmpty()) {
        emit finished(AccountTaskState::STATE_FAILED_SOFT,
                      tr("The server did not return a valid Minecraft profile. Make sure your account has a game profile."));
        return;
    }

    const QDateTime now = QDateTime::currentDateTimeUtc();
    m_data->yggdrasilToken.token = accessToken;
    m_data->yggdrasilToken.issueInstant = now;
    m_data->yggdrasilToken.notAfter = now.addSecs(24 * 3600);
    m_data->yggdrasilToken.validity = Validity::Certain;
    if (!clientToken.isEmpty()) {
        m_data->yggdrasilToken.extra[QStringLiteral("clientToken")] = clientToken;
    }
    if (!m_username.isEmpty()) {
        m_data->yggdrasilToken.extra[QStringLiteral("userName")] = m_username;
    }

    m_data->minecraftProfile.id = profileId;
    m_data->minecraftProfile.name = profileName;
    m_data->minecraftProfile.validity = Validity::Certain;

    m_data->minecraftEntitlement.ownsMinecraft = true;
    m_data->minecraftEntitlement.canPlayMinecraft = true;
    m_data->minecraftEntitlement.validity = Validity::Certain;
    m_data->validity_ = Validity::Certain;

    emit finished(AccountTaskState::STATE_WORKING, tr("Signed in as %1").arg(profileName));
}

YggdrasilProfileStep::YggdrasilProfileStep(AccountData* data) : AuthStep(data) {}

QString YggdrasilProfileStep::describe()
{
    return tr("Loading profile skin metadata...");
}

void YggdrasilProfileStep::abort()
{
    if (m_task) {
        m_task->abort();
    }
}

void YggdrasilProfileStep::perform()
{
    const QString baseUrl = YggdrasilStep::normalizeServerUrl(m_data->yggdrasilUrl);
    if (baseUrl.isEmpty() || m_data->minecraftProfile.id.isEmpty()) {
        emit finished(AccountTaskState::STATE_WORKING, tr("Skipped skin lookup"));
        return;
    }

    const QUrl profileUrl(baseUrl + QStringLiteral("/sessionserver/session/minecraft/profile/") + m_data->minecraftProfile.id);
    auto [request, response] = Net::Request::makeByteArray(profileUrl);
    m_request = request;

    m_task.reset(new NetJob("YggdrasilProfileStep", APPLICATION->network()));
    m_task->setAskRetry(false);
    m_task->addNetAction(m_request);
    connect(m_task.get(), &Task::finished, this, [this, response]() { onRequestDone(response); });
    m_task->start();
}

void YggdrasilProfileStep::onRequestDone(QByteArray* response)
{
    if (m_request->error() == QNetworkReply::NoError && response) {
        const auto doc = QJsonDocument::fromJson(*response);
        if (doc.isObject()) {
            const QJsonArray props = doc.object().value(QStringLiteral("properties")).toArray();
            for (const QJsonValue& val : props) {
                const QJsonObject prop = val.toObject();
                if (prop.value(QStringLiteral("name")).toString() == QStringLiteral("textures")) {
                    const QByteArray decoded = QByteArray::fromBase64(prop.value(QStringLiteral("value")).toString().toLatin1());
                    const auto texDoc = QJsonDocument::fromJson(decoded);
                    if (texDoc.isObject()) {
                        const QJsonObject skinObj =
                            texDoc.object().value(QStringLiteral("textures")).toObject().value(QStringLiteral("SKIN")).toObject();
                        QString skinUrl = skinObj.value(QStringLiteral("url")).toString().trimmed();
                        if (skinUrl.startsWith(QStringLiteral("http://"))) {
                            skinUrl.replace(0, 7, QStringLiteral("https://"));
                        }
                        if (skinUrl.startsWith(QStringLiteral("https://"))) {
                            m_data->minecraftProfile.skin.url = skinUrl;
                            const QString model = skinObj.value(QStringLiteral("metadata")).toObject().value(QStringLiteral("model")).toString();
                            m_data->minecraftProfile.skin.variant = model.isEmpty() ? QStringLiteral("classic") : model;
                        }
                    }
                    break;
                }
            }
        }
    }

    // Never fail authentication solely because skin metadata could not be fetched
    emit finished(AccountTaskState::STATE_WORKING, tr("Loaded profile metadata"));
}

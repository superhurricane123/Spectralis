// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Authors: Orochimarufan <orochimarufan.x3@gmail.com>
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "MinecraftAccount.h"

#include <QColor>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringList>
#include <QUrl>
#include <QUuid>

#include <QDebug>

#include "Application.h"
#include "FileSystem.h"
#include "minecraft/auth/AccountData.h"
#include "minecraft/auth/AuthFlow.h"
#include "minecraft/auth/steps/YggdrasilStep.h"

MinecraftAccount::MinecraftAccount(QObject* parent) : QObject(parent)
{
    data.internalId = QUuid::createUuid().toString(QUuid::Id128);
}

MinecraftAccountPtr MinecraftAccount::loadFromJsonV3(const QJsonObject& json)
{
    MinecraftAccountPtr account(new MinecraftAccount());
    if (account->data.resumeStateFromV3(json)) {
        return account;
    }
    return nullptr;
}

MinecraftAccountPtr MinecraftAccount::createBlankMSA()
{
    MinecraftAccountPtr account(new MinecraftAccount());
    account->data.type = AccountType::MSA;
    return account;
}

MinecraftAccountPtr MinecraftAccount::createYggdrasil(const QString& serverUrl)
{
    const QString normalized = YggdrasilStep::normalizeServerUrl(serverUrl);
    if (normalized.isEmpty()) {
        return nullptr;
    }
    auto account = makeShared<MinecraftAccount>();
    account->data.type = AccountType::Yggdrasil;
    account->data.yggdrasilUrl = normalized;
    account->data.yggdrasilToken.extra[QStringLiteral("clientToken")] = QUuid::createUuid().toString(QUuid::Id128);
    return account;
}

bool MinecraftAccount::isElyBy() const
{
    if (data.type != AccountType::Yggdrasil || data.yggdrasilUrl.isEmpty()) {
        return false;
    }
    const QString host = QUrl(data.yggdrasilUrl).host().toLower();
    return host == QStringLiteral("ely.by") || host.endsWith(QStringLiteral(".ely.by"));
}

bool MinecraftAccount::isValidOfflineUsername(const QString& username)
{
    static const QRegularExpression s_validOfflineUsername(QStringLiteral("^[A-Za-z0-9_]{3,16}$"));
    return s_validOfflineUsername.match(username).hasMatch();
}

QString MinecraftAccount::generateRandomOfflineUsername()
{
    static const QStringList kAdjectives = {
        QStringLiteral("Frost"),  QStringLiteral("Prism"),  QStringLiteral("Pixel"),  QStringLiteral("Shadow"),
        QStringLiteral("Nova"),   QStringLiteral("Cobalt"), QStringLiteral("Amber"),  QStringLiteral("Solar"),
        QStringLiteral("Lunar"),  QStringLiteral("Cyber"),  QStringLiteral("Iron"),   QStringLiteral("Emerald"),
        QStringLiteral("Crimson"), QStringLiteral("Azure"), QStringLiteral("Swift"),  QStringLiteral("Mystic"),
        QStringLiteral("Echo"),   QStringLiteral("Astro"),  QStringLiteral("Voxel"),  QStringLiteral("Hyper"),
    };
    static const QStringList kNouns = {
        QStringLiteral("Fox"),    QStringLiteral("Wolf"),   QStringLiteral("Hawk"),   QStringLiteral("Miner"),
        QStringLiteral("Craft"),  QStringLiteral("Knight"), QStringLiteral("Spark"),  QStringLiteral("Ghost"),
        QStringLiteral("Blade"),  QStringLiteral("Forge"),  QStringLiteral("Drifter"), QStringLiteral("Ranger"),
        QStringLiteral("Golem"),  QStringLiteral("Comet"),  QStringLiteral("Panda"),  QStringLiteral("Raven"),
        QStringLiteral("Viper"),  QStringLiteral("Titan"),  QStringLiteral("Scout"),  QStringLiteral("Cube"),
    };

    auto* rng = QRandomGenerator::global();
    for (int attempt = 0; attempt < 16; ++attempt) {
        const QString& adj = kAdjectives.at(rng->bounded(kAdjectives.size()));
        const QString& noun = kNouns.at(rng->bounded(kNouns.size()));
        const int num = rng->bounded(10, 999);
        const bool useUnderscore = (rng->bounded(3) == 0);
        QString candidate = useUnderscore ? QStringLiteral("%1_%2%3").arg(adj, noun).arg(num)
                                          : QStringLiteral("%1%2%3").arg(adj, noun).arg(num);
        if (candidate.size() > 16) {
            candidate = QStringLiteral("%1%2%3").arg(adj, noun).arg(rng->bounded(10, 99));
        }
        if (candidate.size() > 16) {
            candidate = candidate.left(16);
        }
        if (isValidOfflineUsername(candidate)) {
            return candidate;
        }
    }
    return QStringLiteral("Player_%1").arg(rng->bounded(1000, 9999));
}

MinecraftAccountPtr MinecraftAccount::createOffline(const QString& username)
{
    if (!isValidOfflineUsername(username)) {
        qWarning() << "Rejected invalid offline username";
        return nullptr;
    }
    auto account = makeShared<MinecraftAccount>();
    account->data.type = AccountType::Offline;
    account->data.yggdrasilToken.token = "0";
    account->data.yggdrasilToken.validity = Validity::Certain;
    account->data.yggdrasilToken.issueInstant = QDateTime::currentDateTimeUtc();
    account->data.yggdrasilToken.extra["userName"] = username;
    account->data.yggdrasilToken.extra["clientToken"] = QUuid::createUuid().toString(QUuid::Id128);
    account->data.minecraftProfile.id = uuidFromUsername(username).toString(QUuid::Id128);
    account->data.minecraftProfile.name = username;
    account->data.minecraftProfile.validity = Validity::Certain;
    account->data.validity_ = Validity::Certain;
    account->data.accountState = AccountState::Online;
    return account;
}

void MinecraftAccount::setOfflineUsername(const QString& username)
{
    if (data.type != AccountType::Offline || !isValidOfflineUsername(username)) {
        return;
    }
    data.yggdrasilToken.extra["userName"] = username;
    data.minecraftProfile.id = uuidFromUsername(username).toString(QUuid::Id128);
    data.minecraftProfile.name = username;
    data.minecraftProfile.validity = Validity::Certain;
    data.validity_ = Validity::Certain;
    data.accountState = AccountState::Online;
    emit changed();
}

QJsonObject MinecraftAccount::saveToJson() const
{
    return data.saveState();
}

AccountState MinecraftAccount::accountState() const
{
    return data.accountState;
}

namespace {
QString skinCacheFilePath(const QString& profileId)
{
    if (profileId.isEmpty()) {
        return {};
    }
    static const QRegularExpression s_safeId(QStringLiteral("^[A-Za-z0-9_-]{3,64}$"));
    if (!s_safeId.match(profileId).hasMatch()) {
        return {};
    }
    QString baseDir;
    if (APPLICATION) {
        baseDir = FS::PathCombine(APPLICATION->dataRoot(), QStringLiteral("skins"), QStringLiteral("cache"));
    } else {
        baseDir = FS::PathCombine(QDir::currentPath(), QStringLiteral("skins"), QStringLiteral("cache"));
    }
    return FS::PathCombine(baseDir, profileId + QStringLiteral(".png"));
}

QPixmap roundPixmap(const QPixmap& src, int width, int height)
{
    QPixmap out(width, height);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPainterPath clip;
    const qreal radius = qMax<qreal>(3.0, qMin(width, height) * 0.22);
    clip.addRoundedRect(QRectF(0, 0, width, height), radius, radius);
    p.setClipPath(clip);
    p.drawPixmap(0, 0, width, height, src);
    return out;
}
}  // namespace

QPixmap MinecraftAccount::getFace(int width, int height) const
{
    QByteArray pngBytes = data.minecraftProfile.skin.data;
    const QString cachePath = skinCacheFilePath(data.profileId());

    if (!pngBytes.isEmpty()) {
        if (!cachePath.isEmpty() && !QFileInfo::exists(cachePath)) {
            FS::ensureFolderPathExists(QFileInfo(cachePath).absolutePath());
            QSaveFile sf(cachePath);
            if (sf.open(QIODevice::WriteOnly)) {
                sf.write(pngBytes);
                sf.commit();
            }
        }
    } else if (!cachePath.isEmpty() && QFileInfo::exists(cachePath)) {
        QFile f(cachePath);
        if (f.open(QIODevice::ReadOnly)) {
            pngBytes = f.readAll();
        }
    }

    QPixmap skinTexture;
    if (pngBytes.isEmpty() || !skinTexture.loadFromData(pngBytes, "PNG")) {
        return QPixmap();
    }

    const QPixmap baseFace = skinTexture.copy(8, 8, 8, 8).scaled(width, height, Qt::IgnoreAspectRatio, Qt::FastTransformation);
    QPixmap composed(width, height);
    composed.fill(Qt::transparent);
    {
        QPainter painter(&composed);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
        painter.drawPixmap(0, 0, baseFace);
        if (skinTexture.width() >= 48 && skinTexture.height() >= 16) {
            const QPixmap hatLayer =
                skinTexture.copy(40, 8, 8, 8).scaled(width, height, Qt::IgnoreAspectRatio, Qt::FastTransformation);
            painter.drawPixmap(0, 0, hatLayer);
        }
    }
    return roundPixmap(composed, width, height);
}

QPixmap MinecraftAccount::getAvatarPixmap(int size) const
{
    const int s = qMax(16, size);
    QPixmap face = getFace(s, s);
    if (!face.isNull()) {
        return face;
    }

    QPixmap avatar(s, s);
    avatar.fill(Qt::transparent);
    QPainter p(&avatar);
    p.setRenderHint(QPainter::Antialiasing, true);

    static const QList<QColor> kPalette = {
        QColor(QStringLiteral("#2563EB")), QColor(QStringLiteral("#0D9488")), QColor(QStringLiteral("#7C3AED")),
        QColor(QStringLiteral("#D97706")), QColor(QStringLiteral("#059669")), QColor(QStringLiteral("#DB2777")),
    };
    const QString name = data.profileName();
    const size_t h = qHash(name.toLower());
    const QColor bg = (data.type == AccountType::Offline)
                          ? QColor(QStringLiteral("#2E3440"))
                          : kPalette.at(static_cast<qsizetype>(h % static_cast<size_t>(kPalette.size())));

    const qreal radius = qMax<qreal>(4.0, s * 0.24);
    QPainterPath bgPath;
    bgPath.addRoundedRect(QRectF(0.5, 0.5, s - 1.0, s - 1.0), radius, radius);
    p.fillPath(bgPath, bg);
    p.setPen(QPen(QColor(255, 255, 255, 36), 1.0));
    p.drawPath(bgPath);

    const QString initial = name.isEmpty() ? QStringLiteral("?") : name.left(1).toUpper();
    QFont font = p.font();
    font.setBold(true);
    font.setPixelSize(qMax(10, static_cast<int>(s * 0.48)));
    p.setFont(font);
    p.setPen(QColor(QStringLiteral("#ECF0F1")));
    p.drawText(QRectF(0, 0, s, s), Qt::AlignCenter, initial);
    return avatar;
}

void MinecraftAccount::ensureSkinCached()
{
    if (m_skinFetchInFlight || data.type == AccountType::Offline || !data.minecraftProfile.skin.data.isEmpty()) {
        return;
    }
    const QString cachePath = skinCacheFilePath(data.profileId());
    if (!cachePath.isEmpty() && QFileInfo::exists(cachePath)) {
        QFile f(cachePath);
        if (f.open(QIODevice::ReadOnly)) {
            const QByteArray bytes = f.readAll();
            if (!bytes.isEmpty()) {
                data.minecraftProfile.skin.data = bytes;
                emit changed();
                return;
            }
        }
    }

    const QUrl skinUrl(data.minecraftProfile.skin.url);
    if (!skinUrl.isValid() || skinUrl.scheme().toLower() != QStringLiteral("https") || !APPLICATION || !APPLICATION->network()) {
        return;
    }

    m_skinFetchInFlight = true;
    QNetworkReply* reply = APPLICATION->network()->get(QNetworkRequest(skinUrl));
    connect(reply, &QNetworkReply::finished, this, [this, reply, cachePath]() {
        m_skinFetchInFlight = false;
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            return;
        }
        const QByteArray bytes = reply->readAll();
        if (bytes.isEmpty()) {
            return;
        }
        QPixmap check;
        if (!check.loadFromData(bytes, "PNG")) {
            return;
        }
        data.minecraftProfile.skin.data = bytes;
        if (!cachePath.isEmpty()) {
            FS::ensureFolderPathExists(QFileInfo(cachePath).absolutePath());
            QSaveFile sf(cachePath);
            if (sf.open(QIODevice::WriteOnly)) {
                sf.write(bytes);
                sf.commit();
            }
        }
        emit changed();
    });
}

shared_qobject_ptr<AuthFlow> MinecraftAccount::login(bool useDeviceCode)
{
    Q_ASSERT(m_currentTask.get() == nullptr);

    m_currentTask.reset(new AuthFlow(&data, useDeviceCode ? AuthFlow::Action::DeviceCode : AuthFlow::Action::Login));
    connect(m_currentTask.get(), &Task::succeeded, this, &MinecraftAccount::authSucceeded);
    connect(m_currentTask.get(), &Task::failed, this, &MinecraftAccount::authFailed);
    connect(m_currentTask.get(), &Task::aborted, this, [this] { authFailed(tr("Aborted")); });
    emit activityChanged(true);
    return m_currentTask;
}

shared_qobject_ptr<AuthFlow> MinecraftAccount::loginYggdrasil(const QString& username, const QString& password)
{
    Q_ASSERT(m_currentTask.get() == nullptr);

    m_currentTask.reset(new AuthFlow(&data, username, password));
    connect(m_currentTask.get(), &Task::succeeded, this, &MinecraftAccount::authSucceeded);
    connect(m_currentTask.get(), &Task::failed, this, &MinecraftAccount::authFailed);
    connect(m_currentTask.get(), &Task::aborted, this, [this] { authFailed(tr("Aborted")); });
    emit activityChanged(true);
    return m_currentTask;
}

shared_qobject_ptr<AuthFlow> MinecraftAccount::refresh()
{
    if (m_currentTask) {
        return m_currentTask;
    }

    m_currentTask.reset(new AuthFlow(&data, AuthFlow::Action::Refresh));

    connect(m_currentTask.get(), &Task::succeeded, this, &MinecraftAccount::authSucceeded);
    connect(m_currentTask.get(), &Task::failed, this, &MinecraftAccount::authFailed);
    connect(m_currentTask.get(), &Task::aborted, this, [this] { authFailed(tr("Aborted")); });
    emit activityChanged(true);
    return m_currentTask;
}

shared_qobject_ptr<AuthFlow> MinecraftAccount::currentTask()
{
    return m_currentTask;
}

void MinecraftAccount::authSucceeded()
{
    m_currentTask.reset();
    emit changed();
    emit activityChanged(false);
}

void MinecraftAccount::authFailed(QString reason)
{
    switch (m_currentTask->taskState()) {
        case AccountTaskState::STATE_OFFLINE:
        case AccountTaskState::STATE_DISABLED: {
            // NOTE: user will need to fix this themselves.
        }
        case AccountTaskState::STATE_FAILED_SOFT: {
            // NOTE: this doesn't do much. There was an error of some sort.
        } break;
        case AccountTaskState::STATE_FAILED_HARD: {
            if (accountType() == AccountType::MSA) {
                data.msaToken.token = QString();
                data.msaToken.refresh_token = QString();
                data.msaToken.validity = Validity::None;
                data.validity_ = Validity::None;
            } else {
                data.yggdrasilToken.token = QString();
                data.yggdrasilToken.validity = Validity::None;
                data.validity_ = Validity::None;
            }
            emit changed();
        } break;
        case AccountTaskState::STATE_FAILED_GONE: {
            data.validity_ = Validity::None;
            emit changed();
        } break;
        case AccountTaskState::STATE_WORKING: {
            data.accountState = AccountState::Unchecked;
        } break;
        case AccountTaskState::STATE_CREATED:
        case AccountTaskState::STATE_SUCCEEDED: {
            // Not reachable here, as they are not failures.
        }
    }
    m_currentTask.reset();
    emit activityChanged(false);
}

QString MinecraftAccount::displayName() const
{
    if (const QList validStates{ AccountState::Unchecked, AccountState::Working, AccountState::Offline, AccountState::Online }; !validStates.contains(accountState())) {
        return QString("⚠ %1").arg(profileName());
    }
    return profileName();
}

bool MinecraftAccount::isActive() const
{
    return !m_currentTask.isNull();
}

bool MinecraftAccount::shouldRefresh() const
{
    /*
     * Never refresh accounts that are being used by the game, it breaks the game session.
     * Always refresh accounts that have not been refreshed yet during this session.
     * Don't refresh broken accounts.
     * Refresh accounts that would expire in the next 12 hours (fresh token validity is 24 hours).
     */
    if (accountType() == AccountType::Offline) {
        return false;
    }
    if (isInUse()) {
        return false;
    }
    switch (data.validity_) {
        case Validity::Certain: {
            break;
        }
        case Validity::None: {
            return false;
        }
        case Validity::Assumed: {
            return true;
        }
    }
    auto now = QDateTime::currentDateTimeUtc();
    auto issuedTimestamp = data.yggdrasilToken.issueInstant;
    auto expiresTimestamp = data.yggdrasilToken.notAfter;

    if (!expiresTimestamp.isValid()) {
        expiresTimestamp = issuedTimestamp.addSecs(24 * 3600);
    }
    if (now.secsTo(expiresTimestamp) < (12 * 3600)) {
        return true;
    }
    return false;
}

void MinecraftAccount::fillSession(AuthSessionPtr session)
{
    // volatile auth token
    session->access_token = data.accessToken();
    // profile name
    session->player_name = data.profileName();
    // profile ID
    session->uuid = data.profileId();
    if (session->uuid.isEmpty())
        session->uuid = uuidFromUsername(session->player_name).toString(QUuid::Id128);
    // 'msa', 'mojang', or 'offline', depending on account type
    session->user_type = typeString();
    session->yggdrasil_url = (accountType() == AccountType::Yggdrasil) ? data.yggdrasilUrl : QString();
    session->authlib_injector_path.clear();
    if (accountType() == AccountType::Offline) {
        if (session->access_token.isEmpty()) {
            session->access_token = "0";
        }
        session->session = "-";
    } else if (!session->access_token.isEmpty()) {
        session->session = "token:" + data.accessToken() + ":" + data.profileId();
    } else {
        session->session = "-";
    }
}

void MinecraftAccount::decrementUses()
{
    Usable::decrementUses();
    if (!isInUse()) {
        emit changed();
        // FIXME: we now need a better way to identify accounts...
        qWarning() << "Profile" << data.profileId() << "is no longer in use.";
    }
}

void MinecraftAccount::incrementUses()
{
    bool wasInUse = isInUse();
    Usable::incrementUses();
    if (!wasInUse) {
        emit changed();
        // FIXME: we now need a better way to identify accounts...
        qWarning() << "Profile" << data.profileId() << "is now in use.";
    }
}

QUuid MinecraftAccount::uuidFromUsername(QString username)
{
    auto input = QString("OfflinePlayer:%1").arg(username).toUtf8();

    // basically a reimplementation of Java's UUID#nameUUIDFromBytes
    QByteArray digest = QCryptographicHash::hash(input, QCryptographicHash::Md5);

    auto bOr = [](QByteArray& array, qsizetype index, uint8_t value) { array[index] |= value; };
    auto bAnd = [](QByteArray& array, qsizetype index, uint8_t value) { array[index] &= value; };
    bAnd(digest, 6, 0x0f);  // clear version
    bOr(digest, 6, 0x30);   // set to version 3
    bAnd(digest, 8, 0x3f);  // clear variant
    bOr(digest, 8, 0x80);   // set to IETF variant

    return QUuid::fromRfc4122(digest);
}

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

#include "PrepareAuthlibInjector.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QUrl>

#include "Application.h"
#include "FileSystem.h"
#include "net/ChecksumValidator.h"

namespace {
const QString kLatestMetadataUrl = QStringLiteral("https://authlib-injector.yushi.moe/artifact/latest.json");
}

QString PrepareAuthlibInjector::cacheDirectory()
{
    if (APPLICATION) {
        return FS::PathCombine(APPLICATION->dataRoot(), QStringLiteral("authlib-injector"));
    }
    return QDir::current().filePath(QStringLiteral("authlib-injector"));
}

QString PrepareAuthlibInjector::cachedJarPath()
{
    return FS::PathCombine(cacheDirectory(), QStringLiteral("authlib-injector.jar"));
}

bool PrepareAuthlibInjector::verifyFileSha256(const QString& filePath, const QString& expectedHexSha256)
{
    const QString expected = expectedHexSha256.trimmed().toLower();
    if (expected.size() != 64) {
        return false;
    }
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file)) {
        return false;
    }
    return QString::fromLatin1(hash.result().toHex()) == expected;
}

PrepareAuthlibInjector::PrepareAuthlibInjector(LaunchTask* parent, AuthSessionPtr session)
    : LaunchStep(parent), m_session(std::move(session))
{}

bool PrepareAuthlibInjector::abort()
{
    if (m_metaJob) {
        m_metaJob->abort();
    }
    if (m_downloadJob) {
        m_downloadJob->abort();
    }
    emitAborted();
    return true;
}

bool PrepareAuthlibInjector::tryUseVerifiedLocalCache()
{
    const QString jarPath = cachedJarPath();
    const QString metaPath = FS::PathCombine(cacheDirectory(), QStringLiteral("metadata.json"));
    if (!QFileInfo::exists(jarPath) || !QFileInfo::exists(metaPath)) {
        return false;
    }

    QFile metaFile(metaPath);
    if (!metaFile.open(QIODevice::ReadOnly)) {
        return false;
    }
    const auto doc = QJsonDocument::fromJson(metaFile.readAll());
    if (!doc.isObject()) {
        return false;
    }
    const QString savedSha = doc.object().value(QStringLiteral("sha256")).toString();
    if (!verifyFileSha256(jarPath, savedSha)) {
        return false;
    }

    m_session->authlib_injector_path = jarPath;
    return true;
}

void PrepareAuthlibInjector::saveMetadataCache(const QString& version, const QString& sha256) const
{
    QJsonObject obj;
    obj[QStringLiteral("version")] = version;
    obj[QStringLiteral("sha256")] = sha256.toLower();

    QSaveFile file(FS::PathCombine(cacheDirectory(), QStringLiteral("metadata.json")));
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
        file.commit();
    }
}

void PrepareAuthlibInjector::executeTask()
{
    if (!m_session || m_session->yggdrasil_url.isEmpty() || m_session->launchMode == LaunchMode::Offline) {
        emitSucceeded();
        return;
    }

    FS::ensureFolderPathExists(cacheDirectory());

    setStatus(tr("Checking authlib-injector..."));
    emit logLine(tr("Preparing authlib-injector for custom authentication server..."), MessageLevel::Launcher);

    auto [request, response] = Net::Request::makeByteArray(QUrl(kLatestMetadataUrl));
    m_metaRequest = request;

    m_metaJob.reset(new NetJob("AuthlibInjectorMeta", APPLICATION->network()));
    m_metaJob->setAskRetry(false);
    m_metaJob->addNetAction(m_metaRequest);
    connect(m_metaJob.get(), &Task::finished, this, [this, response]() { onMetadataFinished(response); });
    m_metaJob->start();
}

void PrepareAuthlibInjector::onMetadataFinished(QByteArray* response)
{
    if (m_metaRequest->error() != QNetworkReply::NoError || !response) {
        if (tryUseVerifiedLocalCache()) {
            emit logLine(tr("Using cached SHA256-verified authlib-injector."), MessageLevel::Launcher);
            emitSucceeded();
            return;
        }
        emitFailed(tr("Failed to fetch authlib-injector metadata: %1").arg(m_metaRequest->errorString()));
        return;
    }

    const auto doc = QJsonDocument::fromJson(*response);
    if (!doc.isObject()) {
        if (tryUseVerifiedLocalCache()) {
            emitSucceeded();
            return;
        }
        emitFailed(tr("Invalid authlib-injector metadata response."));
        return;
    }

    const QJsonObject root = doc.object();
    m_expectedVersion = root.value(QStringLiteral("version")).toString();
    const QString downloadUrlStr = root.value(QStringLiteral("download_url")).toString().trimmed();
    m_expectedSha256 = root.value(QStringLiteral("checksums")).toObject().value(QStringLiteral("sha256")).toString().trimmed().toLower();

    const QUrl downloadUrl(downloadUrlStr);
    if (!downloadUrl.isValid() || downloadUrl.scheme().toLower() != QStringLiteral("https") || m_expectedSha256.size() != 64) {
        emitFailed(tr("authlib-injector metadata is missing a valid HTTPS download URL or SHA256 checksum."));
        return;
    }

    const QString jarPath = cachedJarPath();
    if (verifyFileSha256(jarPath, m_expectedSha256)) {
        m_session->authlib_injector_path = jarPath;
        saveMetadataCache(m_expectedVersion, m_expectedSha256);
        emit logLine(tr("authlib-injector %1 is up to date (SHA256 verified).").arg(m_expectedVersion), MessageLevel::Launcher);
        emitSucceeded();
        return;
    }

    setStatus(tr("Downloading authlib-injector %1...").arg(m_expectedVersion));
    emit logLine(tr("Downloading authlib-injector %1 over HTTPS (SHA256 verified)...").arg(m_expectedVersion), MessageLevel::Launcher);

    auto dl = Net::Request::makeFile(downloadUrl, jarPath);
    dl->addValidator(new Net::ChecksumValidator(QCryptographicHash::Sha256, QByteArray::fromHex(m_expectedSha256.toLatin1())));

    m_downloadJob.reset(new NetJob("DownloadAuthlibInjector", APPLICATION->network()));
    m_downloadJob->setAskRetry(false);
    m_downloadJob->addNetAction(dl);
    connect(m_downloadJob.get(), &Task::finished, this, &PrepareAuthlibInjector::onDownloadFinished);
    m_downloadJob->start();
}

void PrepareAuthlibInjector::onDownloadFinished()
{
    const QString jarPath = cachedJarPath();
    if (!m_downloadJob || !m_downloadJob->wasSuccessful() || !verifyFileSha256(jarPath, m_expectedSha256)) {
        QFile::remove(jarPath);
        emitFailed(tr("Failed to download or verify SHA256 checksum for authlib-injector."));
        return;
    }

    saveMetadataCache(m_expectedVersion, m_expectedSha256);
    m_session->authlib_injector_path = jarPath;
    emit logLine(tr("authlib-injector %1 downloaded and verified.").arg(m_expectedVersion), MessageLevel::Launcher);
    emitSucceeded();
}

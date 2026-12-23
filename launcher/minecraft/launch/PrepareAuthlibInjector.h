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

#pragma once

#include <QByteArray>
#include <QString>

#include "launch/LaunchStep.h"
#include "minecraft/auth/AuthSession.h"
#include "net/NetJob.h"
#include "net/Request.h"

class PrepareAuthlibInjector : public LaunchStep {
    Q_OBJECT

   public:
    static QString cacheDirectory();
    static QString cachedJarPath();
    static bool verifyFileSha256(const QString& filePath, const QString& expectedHexSha256);

    explicit PrepareAuthlibInjector(LaunchTask* parent, AuthSessionPtr session);
    ~PrepareAuthlibInjector() override = default;

    void executeTask() override;
    bool canAbort() const override { return true; }
    bool abort() override;

   private slots:
    void onMetadataFinished(QByteArray* response);
    void onDownloadFinished();

   private:
    bool tryUseVerifiedLocalCache();
    void saveMetadataCache(const QString& version, const QString& sha256) const;

    AuthSessionPtr m_session;
    QString m_expectedVersion;
    QString m_expectedSha256;
    Net::Request::Ptr m_metaRequest;
    NetJob::Ptr m_metaJob;
    NetJob::Ptr m_downloadJob;
};

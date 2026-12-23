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

#include "minecraft/auth/AuthStep.h"
#include "net/NetJob.h"
#include "net/Request.h"

class YggdrasilStep : public AuthStep {
    Q_OBJECT

   public:
    static QString normalizeServerUrl(const QString& rawUrl);
    static bool isValidServerUrl(const QString& rawUrl);

    explicit YggdrasilStep(AccountData* data, const QString& username = {}, const QString& password = {}, bool isRefresh = false);
    ~YggdrasilStep() noexcept override = default;

    void perform() override;
    void abort() override;
    QString describe() override;

   private slots:
    void onRequestDone(QByteArray* response);

   private:
    QString m_username;
    QString m_password;
    bool m_isRefresh = false;
    Net::Request::Ptr m_request;
    NetJob::Ptr m_task;
};

class YggdrasilProfileStep : public AuthStep {
    Q_OBJECT

   public:
    explicit YggdrasilProfileStep(AccountData* data);
    ~YggdrasilProfileStep() noexcept override = default;

    void perform() override;
    void abort() override;
    QString describe() override;

   private slots:
    void onRequestDone(QByteArray* response);

   private:
    Net::Request::Ptr m_request;
    NetJob::Ptr m_task;
};

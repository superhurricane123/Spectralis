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

#include <atomic>

#include <QDateTime>
#include <QList>
#include <QMutex>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>

class SpectralisDefender : public QObject {
    Q_OBJECT

   public:
    enum class Severity {
        Trusted,
        Unverified,
        HighRisk,
    };

    struct Verdict {
        bool suspicious = false;
        Severity severity = Severity::Trusted;
        QString host;
        QString reason;
    };

    struct Alert {
        QDateTime timestamp;
        QString method;
        QString host;
        QString safeUrl;
        QString reason;
        Severity severity = Severity::Unverified;
    };

    static SpectralisDefender& instance();

    static Verdict inspectUrl(const QUrl& url, const QString& method = {});
    static Verdict inspectCommand(const QString& command);
    static bool isTrustedHost(const QString& host);

    void recordAlert(const QString& method, const QUrl& url, const Verdict& verdict);
    QList<Alert> alerts() const;
    int alertCount() const;
    void clearAlerts();

    bool isEnabled() const;
    void setEnabled(bool enabled);

   signals:
    void alertsChanged(int count);
    void enabledChanged(bool enabled);

   private:
    explicit SpectralisDefender(QObject* parent = nullptr);

    std::atomic<bool> m_enabled{ true };
    mutable QMutex m_mutex;
    QList<Alert> m_alerts;
};

class DefenderNetworkAccessManager : public QNetworkAccessManager {
    Q_OBJECT

   public:
    explicit DefenderNetworkAccessManager(QObject* parent = nullptr);

   protected:
    QNetworkReply* createRequest(Operation op, const QNetworkRequest& request, QIODevice* outgoingData = nullptr) override;
};

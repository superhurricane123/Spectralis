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
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <optional>

class QLocalSocket;

struct DiscordActivity {
    QString details;
    QString state;
    qint64 startTimestamp = 0;
};

class DiscordRPC : public QObject {
    Q_OBJECT

   public:
    enum class OpCode : quint32 {
        Handshake = 0,
        Frame = 1,
        Close = 2,
        Ping = 3,
        Pong = 4,
    };

    explicit DiscordRPC(QObject* parent = nullptr);
    ~DiscordRPC() override;

    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }

    void setClientId(const QString& clientId);
    QString clientId() const { return m_clientId; }

    void setPlayingInstance(const QString& instanceName, const QString& versionAndLoader);
    void clearActivity();
    void disconnectSilently();

    static bool isValidClientId(const QString& clientId);
    static QByteArray encodeFrame(OpCode op, const QJsonObject& payload);
    static bool decodeFrameHeader(const QByteArray& bytes, quint32& outOp, quint32& outLen);
    static QJsonObject buildHandshakePayload(const QString& clientId);
    static QJsonObject buildSetActivityPayload(qint64 pid, const std::optional<DiscordActivity>& activity, const QString& nonce);
    static QStringList candidateSocketPaths();

   private:
    void tryNextSocket();
    void sendRawFrame(OpCode op, const QJsonObject& payload);
    void sendActivityFrame(const std::optional<DiscordActivity>& activity);
    void onConnected();
    void onReadyRead();
    void onError();

    bool m_enabled = false;
    bool m_ready = false;
    bool m_connecting = false;
    QString m_clientId;
    QStringList m_candidates;
    qsizetype m_candidateIndex = 0;
    QByteArray m_readBuffer;
    std::optional<DiscordActivity> m_pendingActivity;
    QLocalSocket* m_socket = nullptr;
};

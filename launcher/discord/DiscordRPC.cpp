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
#include "DiscordRPC.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QRegularExpression>
#include <QUuid>
#include <QtEndian>
#include <tuple>

namespace {
constexpr quint32 kMaxFrameLength = 1024 * 1024;
}  // namespace

DiscordRPC::DiscordRPC(QObject* parent) : QObject(parent)
{
    m_socket = new QLocalSocket(this);
    connect(m_socket, &QLocalSocket::connected, this, &DiscordRPC::onConnected);
    connect(m_socket, &QLocalSocket::readyRead, this, &DiscordRPC::onReadyRead);
    connect(m_socket, &QLocalSocket::errorOccurred, this, [this](QLocalSocket::LocalSocketError) { onError(); });
    connect(m_socket, &QLocalSocket::disconnected, this, [this] {
        m_ready = false;
        m_readBuffer.clear();
    });
}

DiscordRPC::~DiscordRPC()
{
    disconnectSilently();
}

bool DiscordRPC::isValidClientId(const QString& clientId)
{
    static const QRegularExpression idRe(QStringLiteral("^[0-9]{17,20}$"));
    return idRe.match(clientId.trimmed()).hasMatch();
}

QByteArray DiscordRPC::encodeFrame(OpCode op, const QJsonObject& payload)
{
    const QByteArray json = QJsonDocument(payload).toJson(QJsonDocument::Compact);
    QByteArray frame;
    frame.resize(8 + json.size());
    qToLittleEndian<quint32>(static_cast<quint32>(op), frame.data());
    qToLittleEndian<quint32>(static_cast<quint32>(json.size()), frame.data() + 4);
    if (!json.isEmpty()) {
        std::copy(json.cbegin(), json.cend(), frame.begin() + 8);
    }
    return frame;
}

bool DiscordRPC::decodeFrameHeader(const QByteArray& bytes, quint32& outOp, quint32& outLen)
{
    if (bytes.size() < 8) {
        return false;
    }
    outOp = qFromLittleEndian<quint32>(bytes.constData());
    outLen = qFromLittleEndian<quint32>(bytes.constData() + 4);
    return outLen <= kMaxFrameLength;
}

QJsonObject DiscordRPC::buildHandshakePayload(const QString& clientId)
{
    return QJsonObject{
        { QStringLiteral("v"), 1 },
        { QStringLiteral("client_id"), clientId.trimmed() },
    };
}

QJsonObject DiscordRPC::buildSetActivityPayload(qint64 pid, const std::optional<DiscordActivity>& activity, const QString& nonce)
{
    QJsonObject args{
        { QStringLiteral("pid"), pid },
    };
    if (activity.has_value()) {
        QJsonObject actObj;
        if (!activity->details.isEmpty()) {
            actObj.insert(QStringLiteral("details"), activity->details.left(128));
        }
        if (!activity->state.isEmpty()) {
            actObj.insert(QStringLiteral("state"), activity->state.left(128));
        }
        if (activity->startTimestamp > 0) {
            actObj.insert(QStringLiteral("timestamps"), QJsonObject{ { QStringLiteral("start"), activity->startTimestamp } });
        }
        args.insert(QStringLiteral("activity"), actObj);
    }
    return QJsonObject{
        { QStringLiteral("cmd"), QStringLiteral("SET_ACTIVITY") },
        { QStringLiteral("args"), args },
        { QStringLiteral("nonce"), nonce },
    };
}

QStringList DiscordRPC::candidateSocketPaths()
{
    QStringList paths;
#ifdef Q_OS_WIN
    for (int i = 0; i < 10; ++i) {
        paths.append(QStringLiteral("discord-ipc-%1").arg(i));
    }
#else
    QStringList dirs;
    const QString xdg = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (!xdg.isEmpty()) {
        dirs.append(xdg);
        dirs.append(QDir(xdg).filePath(QStringLiteral("app/com.discordapp.Discord")));
        dirs.append(QDir(xdg).filePath(QStringLiteral("snap.discord")));
    }
    const QString tmpDir = qEnvironmentVariable("TMPDIR");
    if (!tmpDir.isEmpty() && !dirs.contains(tmpDir)) {
        dirs.append(tmpDir);
    }
    if (!dirs.contains(QStringLiteral("/tmp"))) {
        dirs.append(QStringLiteral("/tmp"));
    }
    for (const QString& dir : dirs) {
        for (int i = 0; i < 10; ++i) {
            paths.append(QDir(dir).filePath(QStringLiteral("discord-ipc-%1").arg(i)));
        }
    }
#endif
    return paths;
}

void DiscordRPC::setEnabled(bool enabled)
{
    if (m_enabled == enabled) {
        return;
    }
    m_enabled = enabled;
    if (!m_enabled) {
        clearActivity();
    } else if (m_pendingActivity.has_value() && isValidClientId(m_clientId) && !m_ready && !m_connecting) {
        m_candidates = candidateSocketPaths();
        m_candidateIndex = 0;
        tryNextSocket();
    }
}

void DiscordRPC::setClientId(const QString& clientId)
{
    const QString trimmed = clientId.trimmed();
    if (m_clientId == trimmed) {
        return;
    }
    m_clientId = trimmed;
    if (m_ready || m_connecting) {
        disconnectSilently();
    }
}

void DiscordRPC::setPlayingInstance(const QString& instanceName, const QString& versionAndLoader)
{
    DiscordActivity activity;
    activity.details = tr("Playing %1").arg(instanceName.trimmed());
    activity.state = versionAndLoader.trimmed();
    activity.startTimestamp = QDateTime::currentSecsSinceEpoch();
    m_pendingActivity = activity;

    if (!m_enabled || !isValidClientId(m_clientId)) {
        return;
    }
    if (m_ready && m_socket && m_socket->state() == QLocalSocket::ConnectedState) {
        sendActivityFrame(m_pendingActivity);
        return;
    }
    if (!m_connecting) {
        m_candidates = candidateSocketPaths();
        m_candidateIndex = 0;
        tryNextSocket();
    }
}

void DiscordRPC::clearActivity()
{
    m_pendingActivity.reset();
    if (m_ready && m_socket && m_socket->state() == QLocalSocket::ConnectedState) {
        sendActivityFrame(std::nullopt);
        m_socket->flush();
    }
    disconnectSilently();
}

void DiscordRPC::disconnectSilently()
{
    m_connecting = false;
    m_ready = false;
    m_readBuffer.clear();
    m_candidateIndex = 0;
    if (m_socket && m_socket->state() != QLocalSocket::UnconnectedState) {
        m_socket->abort();
    }
}

void DiscordRPC::tryNextSocket()
{
    if (!m_enabled || !m_pendingActivity.has_value() || !isValidClientId(m_clientId)) {
        m_connecting = false;
        return;
    }
    if (m_candidateIndex >= m_candidates.size()) {
        // Discord is not running — fail silently with zero retries and zero CPU overhead
        m_connecting = false;
        m_ready = false;
        return;
    }
    m_connecting = true;
    const QString path = m_candidates[m_candidateIndex++];
    m_socket->connectToServer(path, QIODevice::ReadWrite);
}

void DiscordRPC::sendRawFrame(OpCode op, const QJsonObject& payload)
{
    if (!m_socket || m_socket->state() != QLocalSocket::ConnectedState) {
        return;
    }
    const QByteArray bytes = encodeFrame(op, payload);
    std::ignore = m_socket->write(bytes);
}

void DiscordRPC::sendActivityFrame(const std::optional<DiscordActivity>& activity)
{
    const QString nonce = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QJsonObject payload = buildSetActivityPayload(QCoreApplication::applicationPid(), activity, nonce);
    sendRawFrame(OpCode::Frame, payload);
}

void DiscordRPC::onConnected()
{
    m_connecting = false;
    m_readBuffer.clear();
    sendRawFrame(OpCode::Handshake, buildHandshakePayload(m_clientId));
}

void DiscordRPC::onReadyRead()
{
    if (!m_socket) {
        return;
    }
    m_readBuffer.append(m_socket->readAll());

    while (m_readBuffer.size() >= 8) {
        quint32 op = 0;
        quint32 len = 0;
        if (!decodeFrameHeader(m_readBuffer, op, len)) {
            disconnectSilently();
            return;
        }
        if (m_readBuffer.size() < 8 + static_cast<qsizetype>(len)) {
            return;
        }
        const QByteArray payloadBytes = m_readBuffer.mid(8, static_cast<qsizetype>(len));
        m_readBuffer.remove(0, 8 + static_cast<qsizetype>(len));

        const QJsonDocument doc = QJsonDocument::fromJson(payloadBytes);
        const QJsonObject obj = doc.object();

        if (op == static_cast<quint32>(OpCode::Ping)) {
            sendRawFrame(OpCode::Pong, obj);
            continue;
        }
        if (op == static_cast<quint32>(OpCode::Close)) {
            disconnectSilently();
            return;
        }
        if (op == static_cast<quint32>(OpCode::Frame)) {
            const QString evt = obj.value(QStringLiteral("evt")).toString();
            if (evt == QStringLiteral("READY")) {
                m_ready = true;
                if (m_pendingActivity.has_value()) {
                    sendActivityFrame(m_pendingActivity);
                }
            }
        }
    }
}

void DiscordRPC::onError()
{
    if (!m_ready && m_connecting) {
        m_socket->abort();
        tryNextSocket();
        return;
    }
    disconnectSilently();
}

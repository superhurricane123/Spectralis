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
#include "WorldBackup.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <algorithm>

#include "archive/ArchiveWriter.h"

bool WorldBackup::isValidServerAddress(const QString& address)
{
    const QString trimmed = address.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 260) {
        return false;
    }
    if (trimmed.startsWith(QLatin1Char('-'))) {
        return false;
    }

    // Reject whitespace and shell/path metacharacters
    static const QRegularExpression forbiddenRe(QStringLiteral("[\\s\\\\/;\"'`$&|<>]"));
    if (forbiddenRe.match(trimmed).hasMatch()) {
        return false;
    }

    QString host = trimmed;
    int port = -1;

    if (trimmed.startsWith(QLatin1Char('['))) {
        const qsizetype closeIdx = trimmed.indexOf(QLatin1Char(']'));
        if (closeIdx <= 1) {
            return false;
        }
        host = trimmed.mid(1, closeIdx - 1);
        if (closeIdx + 1 < trimmed.size()) {
            if (trimmed[closeIdx + 1] != QLatin1Char(':')) {
                return false;
            }
            bool ok = false;
            port = trimmed.mid(closeIdx + 2).toInt(&ok);
            if (!ok || port < 1 || port > 65535) {
                return false;
            }
        }
        static const QRegularExpression ipv6Re(QStringLiteral("^[0-9A-Fa-f:.]+$"));
        return ipv6Re.match(host).hasMatch();
    }

    const qsizetype colonIdx = trimmed.lastIndexOf(QLatin1Char(':'));
    if (colonIdx > 0 && trimmed.indexOf(QLatin1Char(':')) == colonIdx) {
        host = trimmed.left(colonIdx);
        bool ok = false;
        port = trimmed.mid(colonIdx + 1).toInt(&ok);
        if (!ok || port < 1 || port > 65535) {
            return false;
        }
    } else if (trimmed.contains(QLatin1Char(':'))) {
        return false;
    }

    static const QRegularExpression hostRe(QStringLiteral("^[A-Za-z0-9._-]+$"));
    if (!hostRe.match(host).hasMatch() || host.startsWith(QLatin1Char('.')) || host.endsWith(QLatin1Char('.'))) {
        return false;
    }
    return true;
}

int WorldBackup::pruneOldBackups(const QString& backupsDir, int maxKeep)
{
    const int keep = qMax(1, maxKeep);
    const QDir dir(backupsDir);
    if (!dir.exists()) {
        return 0;
    }

    QFileInfoList files = dir.entryInfoList({ QStringLiteral("world-backup-*.zip") }, QDir::Files | QDir::Readable);
    std::sort(files.begin(), files.end(), [](const QFileInfo& a, const QFileInfo& b) {
        if (a.fileName() != b.fileName()) {
            return a.fileName() > b.fileName();
        }
        return a.lastModified() > b.lastModified();
    });

    int removed = 0;
    for (qsizetype i = keep; i < files.size(); ++i) {
        if (QFile::remove(files[i].absoluteFilePath())) {
            ++removed;
        }
    }
    return removed;
}

Result<QString> WorldBackup::backupInstanceWorlds(const QString& instanceRoot, const QString& gameRoot, int maxBackups)
{
    if (instanceRoot.isEmpty() || gameRoot.isEmpty()) {
        return QString();
    }

    const QFileInfo gameRootInfo(gameRoot);
    const QString gameCanonical = gameRootInfo.canonicalFilePath();
    if (gameCanonical.isEmpty()) {
        return QString();
    }

    const QDir gameDir(gameRoot);
    const QString optionsPath = gameDir.filePath(QStringLiteral("options.txt"));
    const bool hasOptions = QFileInfo(optionsPath).isFile();

    const QDir savesDir(gameDir.filePath(QStringLiteral("saves")));
    QStringList saveFiles;
    if (savesDir.exists()) {
        QDirIterator it(savesDir.absolutePath(), QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString filePath = it.next();
            const QString canonical = QFileInfo(filePath).canonicalFilePath();
            if (canonical.isEmpty() || !canonical.startsWith(gameCanonical + QLatin1Char('/'))) {
                continue;
            }
            saveFiles.append(canonical);
        }
    }

    if (saveFiles.isEmpty() && !hasOptions) {
        return QString();
    }

    const QString backupsDir = QDir(instanceRoot).filePath(QStringLiteral("backups"));
    if (!QDir().mkpath(backupsDir)) {
        return std::unexpected(QCoreApplication::translate("WorldBackup", "Could not create backups directory: %1").arg(backupsDir));
    }

    const QString stamp = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
    const QString prefix = QStringLiteral("world-backup-%1-").arg(stamp);
    int nextSuffix = 0;
    const QStringList existingSameStamp = QDir(backupsDir).entryList({ prefix + QStringLiteral("*.zip") }, QDir::Files);
    for (const QString& name : existingSameStamp) {
        QString numPart = name.mid(prefix.size());
        if (numPart.endsWith(QStringLiteral(".zip"), Qt::CaseInsensitive)) {
            numPart.chop(4);
        }
        bool ok = false;
        const int val = numPart.toInt(&ok);
        if (ok && val >= nextSuffix) {
            nextSuffix = val + 1;
        }
    }
    QString zipPath = QDir(backupsDir).filePath(QStringLiteral("%1%2.zip").arg(prefix).arg(nextSuffix, 3, 10, QLatin1Char('0')));

    MMCZip::ArchiveWriter writer(zipPath);
    if (const auto openRes = writer.open(); !openRes) {
        return std::unexpected(openRes.error());
    }

    if (hasOptions) {
        const QString optCanonical = QFileInfo(optionsPath).canonicalFilePath();
        if (!optCanonical.isEmpty() && optCanonical.startsWith(gameCanonical + QLatin1Char('/'))) {
            if (const auto addRes = writer.addFile(optCanonical, QStringLiteral("options.txt")); !addRes) {
                std::ignore = writer.close();
                QFile::remove(zipPath);
                return std::unexpected(addRes.error());
            }
        }
    }

    for (const QString& absFile : saveFiles) {
        const QString relPath = QDir(gameCanonical).relativeFilePath(absFile);
        if (relPath.isEmpty() || relPath.startsWith(QStringLiteral(".."))) {
            continue;
        }
        if (const auto addRes = writer.addFile(absFile, relPath); !addRes) {
            std::ignore = writer.close();
            QFile::remove(zipPath);
            return std::unexpected(addRes.error());
        }
    }

    if (const auto closeRes = writer.close(); !closeRes) {
        QFile::remove(zipPath);
        return std::unexpected(closeRes.error());
    }

    pruneOldBackups(backupsDir, std::clamp(maxBackups, 3, 5));
    return zipPath;
}

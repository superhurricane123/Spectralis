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

#include "QuickFriendExport.h"

#include <QDir>
#include <QtMath>
#include <algorithm>

namespace QuickFriendExport {

QStringList contentPrefixes()
{
    static const QStringList kPrefixes = {
        QStringLiteral("mods/"),         QStringLiteral("coremods/"),    QStringLiteral("resourcepacks/"),
        QStringLiteral("texturepacks/"), QStringLiteral("shaderpacks/"),
    };
    return kPrefixes;
}

QStringList contentExtensions()
{
    static const QStringList kExts = {
        QStringLiteral("jar"),
        QStringLiteral("litemod"),
        QStringLiteral("zip"),
    };
    return kExts;
}

QStringList configDirectories()
{
    static const QStringList kDirs = {
        QStringLiteral("config"),
        QStringLiteral("defaultconfigs"),
    };
    return kDirs;
}

static QString normalizeRel(const QString& rel)
{
    return QDir::fromNativeSeparators(rel).trimmed();
}

bool isSafeRelativePath(const QString& rel)
{
    const QString norm = normalizeRel(rel);
    if (norm.isEmpty()) {
        return false;
    }
    if (QDir::isAbsolutePath(norm) || norm.startsWith(QLatin1Char('/')) || norm.startsWith(QLatin1Char('\\'))) {
        return false;
    }
    // Reject Windows drive-letter paths (e.g. "C:/foo" or "C:foo")
    if (norm.size() >= 2 && norm[1] == QLatin1Char(':')) {
        return false;
    }
    const QStringList parts = norm.split(QLatin1Char('/'), Qt::KeepEmptyParts);
    for (const QString& part : parts) {
        if (part == QStringLiteral("..")) {
            return false;
        }
    }
    return true;
}

bool isConfigOverride(const QString& rel)
{
    const QString norm = normalizeRel(rel);
    if (!isSafeRelativePath(norm)) {
        return false;
    }
    if (norm == QStringLiteral("options.txt")) {
        return true;
    }
    return norm.startsWith(QStringLiteral("config/")) || norm.startsWith(QStringLiteral("defaultconfigs/"));
}

bool isLinkableContent(const QString& rel)
{
    const QString norm = normalizeRel(rel);
    if (!isSafeRelativePath(norm)) {
        return false;
    }
    const QStringList prefixes = contentPrefixes();
    const bool underPrefix = std::any_of(prefixes.cbegin(), prefixes.cend(), [&norm](const QString& p) { return norm.startsWith(p); });
    if (!underPrefix) {
        return false;
    }
    const QStringList exts = contentExtensions();
    return std::any_of(exts.cbegin(), exts.cend(), [&norm](const QString& ext) {
        return norm.endsWith(QLatin1Char('.') + ext) || norm.endsWith(QLatin1Char('.') + ext + QStringLiteral(".disabled"));
    });
}

bool shouldExclude(const QString& rel, const QSet<QString>& skippedLocal)
{
    const QString norm = normalizeRel(rel);
    if (!isSafeRelativePath(norm)) {
        return true;
    }
    if (isConfigOverride(norm)) {
        return false;
    }
    if (isLinkableContent(norm)) {
        return skippedLocal.contains(norm);
    }
    return true;
}

qint64 estimateMrpackSize(int linkedCount, qint64 configBytes, qint64 includedLocalBytes)
{
    const qint64 safeLinked = qMax(0, linkedCount);
    const qint64 safeConfig = qMax<qint64>(0, configBytes);
    const qint64 safeLocal = qMax<qint64>(0, includedLocalBytes);
    return 512 + safeLinked * 400 + qRound64(static_cast<double>(safeConfig) * 0.35) + safeLocal;
}

}  // namespace QuickFriendExport

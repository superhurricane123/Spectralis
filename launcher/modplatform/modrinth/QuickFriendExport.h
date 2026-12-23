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

#include <QSet>
#include <QString>
#include <QStringList>

namespace QuickFriendExport {

QStringList contentPrefixes();
QStringList contentExtensions();
QStringList configDirectories();

bool isSafeRelativePath(const QString& rel);
bool isConfigOverride(const QString& rel);
bool isLinkableContent(const QString& rel);
bool shouldExclude(const QString& rel, const QSet<QString>& skippedLocal);
qint64 estimateMrpackSize(int linkedCount, qint64 configBytes, qint64 includedLocalBytes);

}  // namespace QuickFriendExport

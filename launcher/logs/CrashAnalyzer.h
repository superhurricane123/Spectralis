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

#include <QDateTime>
#include <QList>
#include <QString>

struct CrashRule {
    QString id;
    QString pattern;
    QString title;
    QString advice;
    QString severity = QStringLiteral("critical");
};

struct CrashDiagnosis {
    bool detected = false;
    QString ruleId;
    QString title;
    QString details;
    QString advice;
    QString matchedLine;
    QString crashReportPath;
    QString severity = QStringLiteral("critical");
};

class CrashAnalyzer {
   public:
    static QList<CrashRule> loadCustomRules(const QString& jsonFilePath);
    static int javaMajorFromClassFileVersion(int classFileVersion);
    static CrashDiagnosis analyzeText(const QString& logText,
                                      const QString& crashReportText = QString(),
                                      const QList<CrashRule>& extraRules = {});
    static CrashDiagnosis analyzeInstanceCrash(const QString& logText,
                                               const QString& gameRoot,
                                               const QDateTime& sinceUtc = QDateTime(),
                                               const QString& customRulesJsonPath = QString());
};

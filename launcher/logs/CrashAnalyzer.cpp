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
#include "CrashAnalyzer.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>

#include "logs/AnonymizeLog.h"

namespace {
constexpr qint64 kMaxLogTailBytes = 128 * 1024;
constexpr int kMaxLogTailLines = 500;
constexpr qint64 kMaxCrashReportBytes = 64 * 1024;
constexpr qint64 kMaxMatchedLineLength = 260;

QString extractTailText(const QString& text, int maxLines, qint64 maxBytes)
{
    if (text.isEmpty()) {
        return {};
    }
    QString trimmed = text;
    if (trimmed.size() > maxBytes) {
        trimmed = trimmed.right(static_cast<qsizetype>(maxBytes));
    }
    const QStringList lines = trimmed.split(QLatin1Char('\n'));
    if (lines.size() <= maxLines) {
        return trimmed;
    }
    return lines.mid(lines.size() - maxLines).join(QLatin1Char('\n'));
}

QString sanitizeMatchedLine(QString line)
{
    line = line.simplified();
    anonymizeLog(line);
    if (line.size() > kMaxMatchedLineLength) {
        line = line.left(kMaxMatchedLineLength - 3) + QStringLiteral("...");
    }
    return line;
}

QString findMatchingLine(const QString& haystack, const QRegularExpression& re)
{
    const QStringList lines = haystack.split(QLatin1Char('\n'));
    for (auto it = lines.crbegin(); it != lines.crend(); ++it) {
        if (re.match(*it).hasMatch()) {
            return sanitizeMatchedLine(*it);
        }
    }
    const auto match = re.match(haystack);
    if (match.hasMatch()) {
        return sanitizeMatchedLine(match.captured(0));
    }
    return {};
}

QString findLatestCrashReportText(const QString& gameRoot, const QDateTime& sinceUtc, QString* outPath)
{
    if (gameRoot.isEmpty()) {
        return {};
    }
    const QDir reportsDir(QDir(gameRoot).filePath(QStringLiteral("crash-reports")));
    if (!reportsDir.exists()) {
        return {};
    }
    const QString reportsCanonical = QFileInfo(reportsDir.absolutePath()).canonicalFilePath();
    if (reportsCanonical.isEmpty()) {
        return {};
    }

    const QDateTime cutoff = sinceUtc.isValid() ? sinceUtc.addSecs(-2) : QDateTime::currentDateTimeUtc().addSecs(-180);
    const QFileInfoList files = reportsDir.entryInfoList({ QStringLiteral("crash-*.txt") }, QDir::Files | QDir::Readable, QDir::Time);

    for (const QFileInfo& info : files) {
        const QString canonical = info.canonicalFilePath();
        if (canonical.isEmpty() || !canonical.startsWith(reportsCanonical + QLatin1Char('/'))) {
            continue;
        }
        if (info.lastModified().toUTC() < cutoff) {
            break;
        }
        QFile file(canonical);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            continue;
        }
        const QByteArray bytes = file.read(kMaxCrashReportBytes);
        if (outPath) {
            *outPath = canonical;
        }
        return QString::fromUtf8(bytes);
    }
    return {};
}

QString detectMissingKnownLibrary(const QString& combined)
{
    struct KnownLib {
        const char* token;
        const char* displayName;
    };
    static constexpr KnownLib kKnownLibs[] = {
        { "net/fabricmc/fabric/api", "Fabric API" },
        { "software/bernie/geckolib", "GeckoLib" },
        { "dev/architectury", "Architectury API" },
        { "me/shedaniel/cloth", "Cloth Config" },
        { "kotlin/", "Fabric Language Kotlin" },
        { "vazkii/patchouli", "Patchouli" },
    };
    static const QRegularExpression missingClassRe(QStringLiteral("(NoClassDefFoundError|ClassNotFoundException)"),
                                                   QRegularExpression::CaseInsensitiveOption);
    if (!missingClassRe.match(combined).hasMatch()) {
        return {};
    }
    for (const auto& lib : kKnownLibs) {
        if (combined.contains(QLatin1String(lib.token), Qt::CaseInsensitive)) {
            return QString::fromLatin1(lib.displayName);
        }
    }
    return {};
}

}  // namespace

int CrashAnalyzer::javaMajorFromClassFileVersion(int classFileVersion)
{
    if (classFileVersion >= 45 && classFileVersion <= 100) {
        return classFileVersion - 44;
    }
    return 0;
}

QList<CrashRule> CrashAnalyzer::loadCustomRules(const QString& jsonFilePath)
{
    QList<CrashRule> rules;
    if (jsonFilePath.isEmpty()) {
        return rules;
    }
    QFile file(jsonFilePath);
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return rules;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.read(256 * 1024));
    if (!doc.isArray()) {
        return rules;
    }
    for (const QJsonValue& val : doc.array()) {
        if (!val.isObject()) {
            continue;
        }
        const QJsonObject obj = val.toObject();
        CrashRule rule;
        rule.id = obj.value(QStringLiteral("id")).toString().trimmed();
        rule.pattern = obj.value(QStringLiteral("pattern")).toString();
        rule.title = obj.value(QStringLiteral("title")).toString().trimmed();
        rule.advice = obj.value(QStringLiteral("advice")).toString().trimmed();
        rule.severity = obj.value(QStringLiteral("severity")).toString(QStringLiteral("critical")).trimmed().toLower();
        if (rule.severity != QStringLiteral("warning")) {
            rule.severity = QStringLiteral("critical");
        }
        if (rule.id.isEmpty() || rule.pattern.isEmpty() || rule.title.isEmpty()) {
            continue;
        }
        const QRegularExpression re(rule.pattern, QRegularExpression::CaseInsensitiveOption);
        if (!re.isValid()) {
            continue;
        }
        rules.append(rule);
    }
    return rules;
}

CrashDiagnosis CrashAnalyzer::analyzeText(const QString& logText, const QString& crashReportText, const QList<CrashRule>& extraRules)
{
    const QString logTail = extractTailText(logText, kMaxLogTailLines, kMaxLogTailBytes);
    const QString combined = crashReportText.isEmpty() ? logTail : (crashReportText + QLatin1Char('\n') + logTail);

    CrashDiagnosis diag;
    if (combined.trimmed().isEmpty()) {
        diag.detected = true;
        diag.ruleId = QStringLiteral("unknown_crash");
        diag.title = QCoreApplication::translate("CrashAnalyzer", "Minecraft Crashed Unexpectedly");
        diag.advice =
            QCoreApplication::translate("CrashAnalyzer", "No crash details were captured. Try uploading the log to inspect the error.");
        return diag;
    }

    // 1. Incompatible Java version
    {
        static const QRegularExpression javaRe(
            QStringLiteral("(UnsupportedClassVersionError|Unsupported major\\.minor version\\s+\\d+|requires Java\\s+\\d+)"),
            QRegularExpression::CaseInsensitiveOption);
        if (javaRe.match(combined).hasMatch()) {
            int requiredJava = 0;
            static const QRegularExpression classVerRe(QStringLiteral("class file version\\s+(\\d+)\\.\\d+"),
                                                       QRegularExpression::CaseInsensitiveOption);
            static const QRegularExpression majorMinorRe(QStringLiteral("Unsupported major\\.minor version\\s+(\\d+)\\.\\d+"),
                                                         QRegularExpression::CaseInsensitiveOption);
            static const QRegularExpression reqJavaRe(QStringLiteral("requires Java\\s+(\\d+)"), QRegularExpression::CaseInsensitiveOption);

            if (const auto m = classVerRe.match(combined); m.hasMatch()) {
                requiredJava = javaMajorFromClassFileVersion(m.captured(1).toInt());
            } else if (const auto m2 = majorMinorRe.match(combined); m2.hasMatch()) {
                requiredJava = javaMajorFromClassFileVersion(m2.captured(1).toInt());
            } else if (const auto m3 = reqJavaRe.match(combined); m3.hasMatch()) {
                requiredJava = m3.captured(1).toInt();
            }

            diag.detected = true;
            diag.ruleId = QStringLiteral("java_version");
            diag.severity = QStringLiteral("critical");
            if (requiredJava >= 8) {
                diag.title =
                    QCoreApplication::translate("CrashAnalyzer", "Incompatible Java Version (Requires Java %1)").arg(requiredJava);
                diag.advice = QCoreApplication::translate(
                                  "CrashAnalyzer",
                                  "This Minecraft version or one of its mods needs Java %1. Open Edit Instance -> Settings -> Java and "
                                  "select a Java %1 runtime.")
                                  .arg(requiredJava);
            } else {
                diag.title = QCoreApplication::translate("CrashAnalyzer", "Incompatible Java Version");
                diag.advice = QCoreApplication::translate(
                    "CrashAnalyzer",
                    "The selected Java version is incompatible with this instance. Open Edit Instance -> Settings -> Java and pick the "
                    "matching Java version.");
            }
            diag.matchedLine = findMatchingLine(combined, javaRe);
            return diag;
        }
    }

    // 2. Out of memory (RAM)
    {
        static const QRegularExpression oomRe(
            QStringLiteral("(java\\.lang\\.OutOfMemoryError|Java heap space|GC overhead limit exceeded|Direct buffer memory|"
                           "Cannot allocate memory|Native memory allocation \\(malloc\\) failed)"),
            QRegularExpression::CaseInsensitiveOption);
        if (oomRe.match(combined).hasMatch()) {
            diag.detected = true;
            diag.ruleId = QStringLiteral("out_of_memory");
            diag.severity = QStringLiteral("critical");
            diag.title = QCoreApplication::translate("CrashAnalyzer", "Not Enough Memory (Out of RAM)");
            diag.advice = QCoreApplication::translate(
                "CrashAnalyzer",
                "Minecraft ran out of allocated memory. Increase Maximum Memory Allocation in Edit Instance -> Settings -> Java (for "
                "example 4096-6144 MB for modpacks) and close heavy background apps.");
            diag.matchedLine = findMatchingLine(combined, oomRe);
            return diag;
        }
    }

    // 3. Missing mod dependency
    {
        static const QRegularExpression missingModRe(
            QStringLiteral("(Could not find required mod:\\s*([^\\s,;]+)|Mod '[^']+'[^\\n]*requires[^\\n]*of mod '([^']+)'|"
                           "Missing or unsupported mandatory dependencies:|MissingModsException|Mod\\s+([^\\s]+)\\s+requires\\s+([^\\s]+))"),
            QRegularExpression::CaseInsensitiveOption);
        const auto m = missingModRe.match(combined);
        const QString knownLib = detectMissingKnownLibrary(combined);
        if (m.hasMatch() || !knownLib.isEmpty()) {
            QString depName = knownLib;
            if (depName.isEmpty() && m.hasMatch()) {
                if (!m.captured(2).isEmpty()) {
                    depName = m.captured(2);
                } else if (!m.captured(3).isEmpty()) {
                    depName = m.captured(3);
                } else if (!m.captured(5).isEmpty()) {
                    depName = m.captured(5);
                }
            }
            diag.detected = true;
            diag.ruleId = QStringLiteral("missing_dependency");
            diag.severity = QStringLiteral("critical");
            if (!depName.isEmpty()) {
                diag.title = QCoreApplication::translate("CrashAnalyzer", "Missing Mod Dependency: %1").arg(depName);
            } else {
                diag.title = QCoreApplication::translate("CrashAnalyzer", "Missing Mod Dependency");
            }
            diag.advice = QCoreApplication::translate(
                "CrashAnalyzer",
                "A required library or dependency mod is missing. Open Edit Instance -> Mods -> Download Mods and install the missing "
                "dependency for your Minecraft version and mod loader.");
            if (m.hasMatch()) {
                diag.matchedLine = findMatchingLine(combined, missingModRe);
            } else {
                static const QRegularExpression clsRe(QStringLiteral("(NoClassDefFoundError|ClassNotFoundException)"),
                                                      QRegularExpression::CaseInsensitiveOption);
                diag.matchedLine = findMatchingLine(combined, clsRe);
            }
            return diag;
        }
    }

    // 4. Mod conflict or duplicate mod
    {
        static const QRegularExpression conflictRe(
            QStringLiteral("(Duplicate mods found|Found duplicate mod|Mod ID '[^']+' is already loaded|Incompatible mod set|"
                           "Incompatible mods found|breaks any version of|MixinApplyError|MixinTransformerError|ModResolutionException)"),
            QRegularExpression::CaseInsensitiveOption);
        if (conflictRe.match(combined).hasMatch()) {
            diag.detected = true;
            diag.ruleId = QStringLiteral("mod_conflict");
            diag.severity = QStringLiteral("critical");
            diag.title = QCoreApplication::translate("CrashAnalyzer", "Mod Conflict or Duplicate Mod");
            diag.advice = QCoreApplication::translate(
                "CrashAnalyzer",
                "Two or more mods conflict or the same mod is installed twice. Open Edit Instance -> Mods, remove duplicate files, or "
                "disable recently added mods one by one to find the culprit.");
            diag.matchedLine = findMatchingLine(combined, conflictRe);
            return diag;
        }
    }

    // 5. Graphics driver / OpenGL error
    {
        static const QRegularExpression glRe(
            QStringLiteral("(GLFW error|does not appear to support OpenGL|Pixel format not accelerated|LWJGLException|"
                           "Failed to create window|No OpenGL context found|atio6axx\\.dll|nvoglv64\\.dll|ig\\d+icd64\\.dll|"
                           "igxelpicd64\\.dll|radeonsi|iris_dri)"),
            QRegularExpression::CaseInsensitiveOption);
        if (glRe.match(combined).hasMatch()) {
            diag.detected = true;
            diag.ruleId = QStringLiteral("opengl_driver");
            diag.severity = QStringLiteral("critical");
            diag.title = QCoreApplication::translate("CrashAnalyzer", "Graphics Driver or OpenGL Error");
            diag.advice = QCoreApplication::translate(
                "CrashAnalyzer",
                "Your graphics driver reported an OpenGL or display error. Update your GPU drivers (NVIDIA, AMD, or Intel), make sure "
                "Minecraft uses the dedicated GPU, or disable incompatible shader packs.");
            diag.matchedLine = findMatchingLine(combined, glRe);
            return diag;
        }
    }

    // 6. Corrupted mod jar or config file
    {
        static const QRegularExpression corruptRe(
            QStringLiteral("(java\\.util\\.zip\\.ZipException|Invalid CEN header|error in opening zip file|JsonSyntaxException|"
                           "com\\.electronwill\\.nightconfig\\.[^\\s]*ParsingException)"),
            QRegularExpression::CaseInsensitiveOption);
        if (corruptRe.match(combined).hasMatch()) {
            diag.detected = true;
            diag.ruleId = QStringLiteral("corrupted_file");
            diag.severity = QStringLiteral("warning");
            diag.title = QCoreApplication::translate("CrashAnalyzer", "Corrupted Mod or Config File");
            diag.advice = QCoreApplication::translate(
                "CrashAnalyzer",
                "A mod archive or config file could not be read. Re-download the corrupted mod file or delete the broken config file "
                "shown in the log.");
            diag.matchedLine = findMatchingLine(combined, corruptRe);
            return diag;
        }
    }

    // 7. Extensible custom JSON rules
    for (const CrashRule& rule : extraRules) {
        const QRegularExpression re(rule.pattern, QRegularExpression::CaseInsensitiveOption);
        if (!re.isValid()) {
            continue;
        }
        if (re.match(combined).hasMatch()) {
            diag.detected = true;
            diag.ruleId = rule.id;
            diag.severity = rule.severity;
            diag.title = rule.title;
            diag.advice = rule.advice;
            diag.matchedLine = findMatchingLine(combined, re);
            return diag;
        }
    }

    // 8. Generic crash fallback
    static const QRegularExpression fatalLineRe(QStringLiteral("(FATAL|Exception in thread|Caused by:|Error:)"));
    diag.detected = true;
    diag.ruleId = QStringLiteral("unknown_crash");
    diag.severity = QStringLiteral("warning");
    diag.title = QCoreApplication::translate("CrashAnalyzer", "Minecraft Crashed Unexpectedly");
    diag.advice = QCoreApplication::translate(
        "CrashAnalyzer",
        "The game exited with an error that did not match a known pattern. Check the highlighted line in the log or upload the safe "
        "anonymized log for troubleshooting.");
    diag.matchedLine = findMatchingLine(combined, fatalLineRe);
    return diag;
}

CrashDiagnosis CrashAnalyzer::analyzeInstanceCrash(const QString& logText,
                                                   const QString& gameRoot,
                                                   const QDateTime& sinceUtc,
                                                   const QString& customRulesJsonPath)
{
    QString crashReportPath;
    const QString reportText = findLatestCrashReportText(gameRoot, sinceUtc, &crashReportPath);
    const QList<CrashRule> extraRules = loadCustomRules(customRulesJsonPath);
    CrashDiagnosis diag = analyzeText(logText, reportText, extraRules);
    diag.crashReportPath = crashReportPath;
    return diag;
}

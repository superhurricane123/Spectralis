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

#include "ExternalLauncherScanner.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

#include "FileSystem.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "security/SpectralisDefender.h"
#include "settings/INISettingsObject.h"
#include "settings/SettingsObject.h"

namespace {
QString normalizeLoaderType(const QString& raw)
{
    const QString lower = raw.trimmed().toLower();
    if (lower.contains(QStringLiteral("neoforge"))) {
        return QStringLiteral("neoforge");
    }
    if (lower.contains(QStringLiteral("fabric"))) {
        return QStringLiteral("fabric");
    }
    if (lower.contains(QStringLiteral("quilt"))) {
        return QStringLiteral("quilt");
    }
    if (lower.contains(QStringLiteral("forge"))) {
        return QStringLiteral("forge");
    }
    return {};
}

QString loaderUidForType(const QString& loaderType)
{
    if (loaderType == QStringLiteral("fabric")) {
        return QStringLiteral("net.fabricmc.fabric-loader");
    }
    if (loaderType == QStringLiteral("forge")) {
        return QStringLiteral("net.minecraftforge");
    }
    if (loaderType == QStringLiteral("neoforge")) {
        return QStringLiteral("net.neoforged");
    }
    if (loaderType == QStringLiteral("quilt")) {
        return QStringLiteral("org.quiltmc.quilt-loader");
    }
    return {};
}

QString readJsonText(const QString& filePath, QJsonObject* outObj)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const auto doc = QJsonDocument::fromJson(file.readAll());
    if (doc.isObject() && outObj) {
        *outObj = doc.object();
    }
    return QStringLiteral("ok");
}

QString inspectMmcCfgWarnings(const QString& cfgPath)
{
    QSettings cfg(cfgPath, QSettings::IniFormat);
    QStringList warnings;

    const QStringList cmdKeys = {
        QStringLiteral("PreLaunchCommand"),
        QStringLiteral("WrapperCommand"),
        QStringLiteral("PostExitCommand"),
        QStringLiteral("PreLoadCommand"),
    };
    for (const QString& key : cmdKeys) {
        const QString cmd = cfg.value(key).toString().trimmed();
        if (!cmd.isEmpty()) {
            const auto verdict = SpectralisDefender::inspectCommand(cmd);
            if (verdict.suspicious) {
                warnings.append(verdict.reason);
            }
        }
    }

    const QString packUrlStr = cfg.value(QStringLiteral("ManagedPackURL")).toString().trimmed();
    if (!packUrlStr.isEmpty()) {
        const auto verdict = SpectralisDefender::inspectUrl(QUrl(packUrlStr));
        if (verdict.suspicious) {
            warnings.append(verdict.reason);
        }
    }

    return warnings.join(QStringLiteral("; "));
}

bool parseMultiMCInstance(const QString& dirPath, const QString& launcherName, ExternalInstanceInfo& out)
{
    const QDir dir(dirPath);
    const QString cfgPath = dir.filePath(QStringLiteral("instance.cfg"));
    if (!QFileInfo::exists(cfgPath)) {
        return false;
    }

    QSettings cfg(cfgPath, QSettings::IniFormat);
    out.launcherName = launcherName;
    out.format = ExternalInstanceInfo::Format::MultiMCStyle;
    out.sourcePath = dir.absolutePath();
    out.name = cfg.value(QStringLiteral("name")).toString().trimmed();
    if (out.name.isEmpty()) {
        out.name = dir.dirName();
    }
    out.warningNote = inspectMmcCfgWarnings(cfgPath);

    QJsonObject packObj;
    if (!readJsonText(dir.filePath(QStringLiteral("mmc-pack.json")), &packObj).isEmpty()) {
        const QJsonArray components = packObj.value(QStringLiteral("components")).toArray();
        for (const QJsonValue& val : components) {
            const QJsonObject comp = val.toObject();
            const QString uid = comp.value(QStringLiteral("uid")).toString();
            const QString ver = comp.value(QStringLiteral("version")).toString();
            if (uid == QStringLiteral("net.minecraft")) {
                out.mcVersion = ver;
            } else if (uid == QStringLiteral("net.fabricmc.fabric-loader")) {
                out.loaderType = QStringLiteral("fabric");
                out.loaderVersion = ver;
            } else if (uid == QStringLiteral("net.neoforged")) {
                out.loaderType = QStringLiteral("neoforge");
                out.loaderVersion = ver;
            } else if (uid == QStringLiteral("net.minecraftforge")) {
                out.loaderType = QStringLiteral("forge");
                out.loaderVersion = ver;
            } else if (uid == QStringLiteral("org.quiltmc.quilt-loader")) {
                out.loaderType = QStringLiteral("quilt");
                out.loaderVersion = ver;
            }
        }
    }
    return true;
}

bool parseCurseForgeInstance(const QString& dirPath, const QString& launcherName, ExternalInstanceInfo& out)
{
    const QDir dir(dirPath);
    QJsonObject obj;
    if (readJsonText(dir.filePath(QStringLiteral("minecraftinstance.json")), &obj).isEmpty()) {
        return false;
    }

    out.launcherName = launcherName;
    out.format = ExternalInstanceInfo::Format::CurseForgeApp;
    out.sourcePath = dir.absolutePath();
    out.name = obj.value(QStringLiteral("name")).toString().trimmed();
    if (out.name.isEmpty()) {
        out.name = dir.dirName();
    }
    out.mcVersion = obj.value(QStringLiteral("gameVersion")).toString().trimmed();

    const QJsonObject baseLoader = obj.value(QStringLiteral("baseModLoader")).toObject();
    if (!baseLoader.isEmpty()) {
        if (out.mcVersion.isEmpty()) {
            out.mcVersion = baseLoader.value(QStringLiteral("minecraftVersion")).toString().trimmed();
        }
        const QString loaderName = baseLoader.value(QStringLiteral("name")).toString().trimmed();
        out.loaderType = normalizeLoaderType(loaderName);
        const int dash = loaderName.indexOf(QLatin1Char('-'));
        if (dash >= 0) {
            out.loaderVersion = loaderName.mid(dash + 1).trimmed();
        } else {
            out.loaderVersion = baseLoader.value(QStringLiteral("forgeVersion")).toString().trimmed();
        }
    }
    return true;
}

bool parseModrinthProfile(const QString& dirPath, const QString& launcherName, ExternalInstanceInfo& out)
{
    const QDir dir(dirPath);
    QJsonObject obj;
    const bool hasProfileJson = !readJsonText(dir.filePath(QStringLiteral("profile.json")), &obj).isEmpty();
    const bool hasGameFiles = dir.exists(QStringLiteral("mods")) || dir.exists(QStringLiteral("saves")) ||
                              dir.exists(QStringLiteral("config")) || dir.exists(QStringLiteral("options.txt"));
    if (!hasProfileJson && !hasGameFiles) {
        return false;
    }

    out.launcherName = launcherName;
    out.format = ExternalInstanceInfo::Format::ModrinthApp;
    out.sourcePath = dir.absolutePath();

    if (hasProfileJson) {
        const QJsonObject meta = obj.value(QStringLiteral("metadata")).toObject();
        out.name = meta.value(QStringLiteral("name")).toString().trimmed();
        if (out.name.isEmpty()) {
            out.name = obj.value(QStringLiteral("name")).toString().trimmed();
        }
        out.mcVersion = meta.value(QStringLiteral("game_version")).toString().trimmed();
        if (out.mcVersion.isEmpty()) {
            out.mcVersion = obj.value(QStringLiteral("game_version")).toString().trimmed();
        }
        const QString loader = meta.value(QStringLiteral("loader")).toString(obj.value(QStringLiteral("loader")).toString());
        out.loaderType = normalizeLoaderType(loader);
        out.loaderVersion =
            meta.value(QStringLiteral("loader_version")).toString(obj.value(QStringLiteral("loader_version")).toString()).trimmed();
    }

    if (out.name.isEmpty()) {
        out.name = dir.dirName();
    }
    return true;
}

bool parseATLauncherInstance(const QString& dirPath, const QString& launcherName, ExternalInstanceInfo& out)
{
    const QDir dir(dirPath);
    QJsonObject obj;
    if (readJsonText(dir.filePath(QStringLiteral("instance.json")), &obj).isEmpty()) {
        return false;
    }

    const QJsonObject launcher = obj.value(QStringLiteral("launcher")).toObject();
    out.launcherName = launcherName;
    out.format = ExternalInstanceInfo::Format::ATLauncher;
    out.sourcePath = dir.absolutePath();
    out.name = launcher.value(QStringLiteral("name")).toString().trimmed();
    if (out.name.isEmpty()) {
        out.name = dir.dirName();
    }
    out.mcVersion = obj.value(QStringLiteral("id")).toString().trimmed();

    const QJsonObject loaderObj = launcher.value(QStringLiteral("loaderVersion")).toObject();
    if (!loaderObj.isEmpty()) {
        out.loaderType = normalizeLoaderType(loaderObj.value(QStringLiteral("type")).toString());
        out.loaderVersion = loaderObj.value(QStringLiteral("version")).toString().trimmed();
    }
    return true;
}

bool parseGDLauncherInstance(const QString& dirPath, const QString& launcherName, ExternalInstanceInfo& out)
{
    const QDir dir(dirPath);
    QJsonObject obj;
    if (readJsonText(dir.filePath(QStringLiteral("config.json")), &obj).isEmpty()) {
        return false;
    }
    const QJsonObject loader = obj.value(QStringLiteral("loader")).toObject();
    if (loader.isEmpty() && !dir.exists(QStringLiteral("mods")) && !dir.exists(QStringLiteral("saves"))) {
        return false;
    }

    out.launcherName = launcherName;
    out.format = ExternalInstanceInfo::Format::GDLauncher;
    out.sourcePath = dir.absolutePath();
    out.name = dir.dirName();
    out.mcVersion = loader.value(QStringLiteral("mcVersion")).toString().trimmed();
    out.loaderType = normalizeLoaderType(loader.value(QStringLiteral("loaderType")).toString());
    out.loaderVersion = loader.value(QStringLiteral("loaderVersion")).toString().trimmed();
    return true;
}

QString extractMcVersionFromString(const QString& raw)
{
    static const QRegularExpression s_ver(QStringLiteral("\\b(1\\.[0-9]{1,2}(?:\\.[0-9]{1,2})?)\\b"));
    const auto m = s_ver.match(raw);
    return m.hasMatch() ? m.captured(1) : QString();
}

void scanVanillaOrTLauncher(const QString& dotMcPath, QList<ExternalInstanceInfo>& results, QSet<QString>& seenPaths)
{
    const QDir dir(dotMcPath);
    if (!dir.exists()) {
        return;
    }

    const QString launcherLabel =
        QFileInfo::exists(dir.filePath(QStringLiteral("TLauncherProfiles.json")))
            ? QStringLiteral("TLauncher / Minecraft")
            : QStringLiteral("Official Minecraft");

    // Check launcher_profiles.json for custom gameDir profiles first
    QJsonObject profilesDoc;
    if (!readJsonText(dir.filePath(QStringLiteral("launcher_profiles.json")), &profilesDoc).isEmpty()) {
        const QJsonObject profiles = profilesDoc.value(QStringLiteral("profiles")).toObject();
        for (auto it = profiles.begin(); it != profiles.end(); ++it) {
            const QJsonObject prof = it.value().toObject();
            const QString gameDir = prof.value(QStringLiteral("gameDir")).toString().trimmed();
            if (gameDir.isEmpty()) {
                continue;
            }
            const QString canon = QFileInfo(gameDir).canonicalFilePath();
            if (canon.isEmpty() || !QDir(canon).exists() || seenPaths.contains(canon)) {
                continue;
            }
            const QDir gd(canon);
            if (!gd.exists(QStringLiteral("mods")) && !gd.exists(QStringLiteral("saves")) && !gd.exists(QStringLiteral("config"))) {
                continue;
            }
            seenPaths.insert(canon);
            ExternalInstanceInfo info;
            info.launcherName = launcherLabel;
            info.format = ExternalInstanceInfo::Format::VanillaDotMc;
            info.sourcePath = canon;
            info.name = prof.value(QStringLiteral("name")).toString().trimmed();
            if (info.name.isEmpty()) {
                info.name = gd.dirName();
            }
            const QString lastVer = prof.value(QStringLiteral("lastVersionId")).toString();
            info.mcVersion = extractMcVersionFromString(lastVer);
            info.loaderType = normalizeLoaderType(lastVer);
            results.append(info);
        }
    }

    // Also offer root .minecraft if it contains user content (mods, saves, resourcepacks, shaderpacks)
    const QString canonRoot = QFileInfo(dotMcPath).canonicalFilePath();
    if (!canonRoot.isEmpty() && !seenPaths.contains(canonRoot) &&
        (dir.exists(QStringLiteral("mods")) || dir.exists(QStringLiteral("saves")) ||
         dir.exists(QStringLiteral("resourcepacks")) || dir.exists(QStringLiteral("shaderpacks")))) {
        seenPaths.insert(canonRoot);
        ExternalInstanceInfo info;
        info.launcherName = launcherLabel;
        info.format = ExternalInstanceInfo::Format::VanillaDotMc;
        info.sourcePath = canonRoot;
        info.name = QStringLiteral("Imported Minecraft (.minecraft)");
        results.append(info);
    }
}

bool safeCopyTree(const QString& srcRoot, const QString& dstRoot, const QSet<QString>& skipTopLevel = {})
{
    const QString canonSrcRoot = QFileInfo(srcRoot).canonicalFilePath();
    if (canonSrcRoot.isEmpty()) {
        return false;
    }

    QDir().mkpath(dstRoot);
    const QDir srcDir(canonSrcRoot);
    const QDir dstDir(dstRoot);

    QDirIterator it(canonSrcRoot, QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const QFileInfo fi = it.fileInfo();

        // Security: skip symbolic links that resolve outside the source root
        if (fi.isSymLink()) {
            const QString targetCanon = QFileInfo(fi.symLinkTarget()).canonicalFilePath();
            if (targetCanon.isEmpty() || !targetCanon.startsWith(canonSrcRoot)) {
                continue;
            }
        }

        const QString rel = srcDir.relativeFilePath(fi.absoluteFilePath());
        if (rel.isEmpty() || rel.startsWith(QStringLiteral(".."))) {
            continue;
        }

        const QString firstSeg = rel.section(QLatin1Char('/'), 0, 0).toLower();
        if (skipTopLevel.contains(firstSeg)) {
            continue;
        }

        const QString targetPath = dstDir.filePath(rel);
        if (fi.isDir()) {
            QDir().mkpath(targetPath);
        } else if (fi.isFile()) {
            QDir().mkpath(QFileInfo(targetPath).absolutePath());
            if (QFile::exists(targetPath)) {
                QFile::remove(targetPath);
            }
            if (!QFile::copy(fi.absoluteFilePath(), targetPath)) {
                // Non-fatal for locked/temp files (e.g. session.lock), continue cleanly
                continue;
            }
        }
    }
    return true;
}

QString allocateUniqueInstanceFolder(const QString& targetInstancesRoot, const QString& desiredName)
{
    QString base = FS::DirNameFromString(desiredName, QStringList{ targetInstancesRoot });
    if (base.isEmpty() || base == QStringLiteral(".") || base == QStringLiteral("..")) {
        base = QStringLiteral("Imported_Instance");
    }

    QDir root(targetInstancesRoot);
    if (!root.exists(base)) {
        return base;
    }
    for (int i = 2; i < 1000; ++i) {
        const QString candidate = QStringLiteral("%1_%2").arg(base).arg(i);
        if (!root.exists(candidate)) {
            return candidate;
        }
    }
    return base + QStringLiteral("_copy");
}
}  // namespace

QString ExternalInstanceInfo::displayVersion() const
{
    QString loaderPretty;
    if (loaderType == QStringLiteral("fabric")) {
        loaderPretty = QStringLiteral("Fabric");
    } else if (loaderType == QStringLiteral("forge")) {
        loaderPretty = QStringLiteral("Forge");
    } else if (loaderType == QStringLiteral("neoforge")) {
        loaderPretty = QStringLiteral("NeoForge");
    } else if (loaderType == QStringLiteral("quilt")) {
        loaderPretty = QStringLiteral("Quilt");
    }

    if (!mcVersion.isEmpty() && !loaderPretty.isEmpty()) {
        return QStringLiteral("%1 • %2").arg(mcVersion, loaderPretty);
    }
    if (!mcVersion.isEmpty()) {
        return mcVersion;
    }
    if (!loaderPretty.isEmpty()) {
        return loaderPretty;
    }
    return QObject::tr("Auto / Custom");
}

QList<ExternalInstanceInfo> ExternalLauncherScanner::scanKnownLaunchers()
{
    QList<ExternalInstanceInfo> results;
    QSet<QString> seenPaths;

    auto addFromSubdirs = [&](const QString& parentDir, const QString& launcherName, ExternalInstanceInfo::Format expectedFormat) {
        const QDir dir(parentDir);
        if (!dir.exists()) {
            return;
        }
        const auto entries = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo& fi : entries) {
            const QString canon = fi.canonicalFilePath();
            if (canon.isEmpty() || seenPaths.contains(canon)) {
                continue;
            }
            ExternalInstanceInfo info;
            bool parsed = false;
            switch (expectedFormat) {
                case ExternalInstanceInfo::Format::MultiMCStyle:
                    parsed = parseMultiMCInstance(canon, launcherName, info);
                    break;
                case ExternalInstanceInfo::Format::ModrinthApp:
                    parsed = parseModrinthProfile(canon, launcherName, info);
                    break;
                case ExternalInstanceInfo::Format::CurseForgeApp:
                    parsed = parseCurseForgeInstance(canon, launcherName, info);
                    break;
                case ExternalInstanceInfo::Format::ATLauncher:
                    parsed = parseATLauncherInstance(canon, launcherName, info);
                    break;
                case ExternalInstanceInfo::Format::GDLauncher:
                    parsed = parseGDLauncherInstance(canon, launcherName, info);
                    break;
                default:
                    break;
            }
            if (parsed) {
                seenPaths.insert(canon);
                results.append(info);
            }
        }
    };

    const QString home = QDir::homePath();
#ifdef Q_OS_WIN
    const QString appData = qEnvironmentVariable("APPDATA");
    const QString localAppData = qEnvironmentVariable("LOCALAPPDATA");
    if (!appData.isEmpty()) {
        addFromSubdirs(FS::PathCombine(appData, QStringLiteral("PrismLauncher"), QStringLiteral("instances")),
                       QStringLiteral("Prism Launcher"), ExternalInstanceInfo::Format::MultiMCStyle);
        addFromSubdirs(FS::PathCombine(appData, QStringLiteral("PolyMC"), QStringLiteral("instances")),
                       QStringLiteral("PolyMC"), ExternalInstanceInfo::Format::MultiMCStyle);
        addFromSubdirs(FS::PathCombine(appData, QStringLiteral("ModrinthApp"), QStringLiteral("profiles")),
                       QStringLiteral("Modrinth App"), ExternalInstanceInfo::Format::ModrinthApp);
        addFromSubdirs(FS::PathCombine(appData, QStringLiteral("com.modrinth.theseus"), QStringLiteral("profiles")),
                       QStringLiteral("Modrinth App"), ExternalInstanceInfo::Format::ModrinthApp);
        addFromSubdirs(FS::PathCombine(appData, QStringLiteral("ATLauncher"), QStringLiteral("instances")),
                       QStringLiteral("ATLauncher"), ExternalInstanceInfo::Format::ATLauncher);
        addFromSubdirs(FS::PathCombine(appData, QStringLiteral("gdlauncher_next"), QStringLiteral("instances")),
                       QStringLiteral("GDLauncher"), ExternalInstanceInfo::Format::GDLauncher);
        addFromSubdirs(FS::PathCombine(appData, QStringLiteral("gdlauncher_carbon"), QStringLiteral("instances")),
                       QStringLiteral("GDLauncher"), ExternalInstanceInfo::Format::GDLauncher);
        scanVanillaOrTLauncher(FS::PathCombine(appData, QStringLiteral(".minecraft")), results, seenPaths);
    }
    if (!localAppData.isEmpty()) {
        addFromSubdirs(FS::PathCombine(localAppData, QStringLiteral("Programs"), QStringLiteral("MultiMC"), QStringLiteral("instances")),
                       QStringLiteral("MultiMC"), ExternalInstanceInfo::Format::MultiMCStyle);
    }
    addFromSubdirs(FS::PathCombine(home, QStringLiteral("curseforge"), QStringLiteral("minecraft"), QStringLiteral("Instances")),
                   QStringLiteral("CurseForge"), ExternalInstanceInfo::Format::CurseForgeApp);
    addFromSubdirs(FS::PathCombine(home, QStringLiteral("MultiMC"), QStringLiteral("instances")),
                   QStringLiteral("MultiMC"), ExternalInstanceInfo::Format::MultiMCStyle);
#else
    const QString dataHome = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    const QString configHome = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);

    addFromSubdirs(FS::PathCombine(dataHome, QStringLiteral("PrismLauncher"), QStringLiteral("instances")),
                   QStringLiteral("Prism Launcher"), ExternalInstanceInfo::Format::MultiMCStyle);
    addFromSubdirs(FS::PathCombine(home, QStringLiteral(".var/app/org.prismlauncher.PrismLauncher/data/PrismLauncher/instances")),
                   QStringLiteral("Prism Launcher (Flatpak)"), ExternalInstanceInfo::Format::MultiMCStyle);
    addFromSubdirs(FS::PathCombine(dataHome, QStringLiteral("PolyMC"), QStringLiteral("instances")),
                   QStringLiteral("PolyMC"), ExternalInstanceInfo::Format::MultiMCStyle);
    addFromSubdirs(FS::PathCombine(dataHome, QStringLiteral("multimc"), QStringLiteral("instances")),
                   QStringLiteral("MultiMC"), ExternalInstanceInfo::Format::MultiMCStyle);
    addFromSubdirs(FS::PathCombine(configHome, QStringLiteral("ModrinthApp"), QStringLiteral("profiles")),
                   QStringLiteral("Modrinth App"), ExternalInstanceInfo::Format::ModrinthApp);
    addFromSubdirs(FS::PathCombine(dataHome, QStringLiteral("ModrinthApp"), QStringLiteral("profiles")),
                   QStringLiteral("Modrinth App"), ExternalInstanceInfo::Format::ModrinthApp);
    addFromSubdirs(FS::PathCombine(home, QStringLiteral(".var/app/com.modrinth.ModrinthApp/data/ModrinthApp/profiles")),
                   QStringLiteral("Modrinth App (Flatpak)"), ExternalInstanceInfo::Format::ModrinthApp);
    addFromSubdirs(FS::PathCombine(home, QStringLiteral("curseforge"), QStringLiteral("minecraft"), QStringLiteral("Instances")),
                   QStringLiteral("CurseForge"), ExternalInstanceInfo::Format::CurseForgeApp);
    addFromSubdirs(FS::PathCombine(dataHome, QStringLiteral("ATLauncher"), QStringLiteral("instances")),
                   QStringLiteral("ATLauncher"), ExternalInstanceInfo::Format::ATLauncher);
    addFromSubdirs(FS::PathCombine(configHome, QStringLiteral("gdlauncher_next"), QStringLiteral("instances")),
                   QStringLiteral("GDLauncher"), ExternalInstanceInfo::Format::GDLauncher);
    addFromSubdirs(FS::PathCombine(configHome, QStringLiteral("gdlauncher_carbon"), QStringLiteral("instances")),
                   QStringLiteral("GDLauncher"), ExternalInstanceInfo::Format::GDLauncher);
    scanVanillaOrTLauncher(FS::PathCombine(home, QStringLiteral(".minecraft")), results, seenPaths);
#endif

    return results;
}

QList<ExternalInstanceInfo> ExternalLauncherScanner::scanCustomDirectory(const QString& dirPath, const QString& launcherLabel)
{
    QList<ExternalInstanceInfo> results;
    const QDir dir(dirPath);
    if (!dir.exists()) {
        return results;
    }

    const QString label = launcherLabel.isEmpty() ? QStringLiteral("Custom Folder") : launcherLabel;

    auto tryParseSingle = [&](const QString& path, const QString& lbl) -> bool {
        ExternalInstanceInfo info;
        if (parseMultiMCInstance(path, lbl, info) || parseCurseForgeInstance(path, lbl, info) ||
            parseATLauncherInstance(path, lbl, info) || parseGDLauncherInstance(path, lbl, info)) {
            results.append(info);
            return true;
        }
        return false;
    };

    // 1. Check if the chosen folder is itself a single instance
    if (tryParseSingle(dir.absolutePath(), label)) {
        return results;
    }

    // 2. If user selected launcher root (containing "instances" or "profiles"), descend automatically
    QDir scanDir = dir;
    if (dir.exists(QStringLiteral("instances"))) {
        scanDir = QDir(dir.filePath(QStringLiteral("instances")));
    } else if (dir.exists(QStringLiteral("Instances"))) {
        scanDir = QDir(dir.filePath(QStringLiteral("Instances")));
    } else if (dir.exists(QStringLiteral("profiles"))) {
        scanDir = QDir(dir.filePath(QStringLiteral("profiles")));
    }

    // 3. Scan immediate subdirectories for any known instance format
    const auto entries = scanDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo& fi : entries) {
        const QString p = fi.canonicalFilePath();
        if (p.isEmpty()) {
            continue;
        }
        if (!tryParseSingle(p, label)) {
            ExternalInstanceInfo mr;
            if (parseModrinthProfile(p, label, mr)) {
                results.append(mr);
            }
        }
    }

    // 4. Fallback: if user selected a raw .minecraft / profile folder directly
    if (results.isEmpty()) {
        QSet<QString> seen;
        scanVanillaOrTLauncher(dir.absolutePath(), results, seen);
        if (results.isEmpty() && (dir.exists(QStringLiteral("mods")) || dir.exists(QStringLiteral("saves")) ||
                                  dir.exists(QStringLiteral("config")) || dir.exists(QStringLiteral("resourcepacks")))) {
            ExternalInstanceInfo info;
            info.launcherName = label;
            info.format = ExternalInstanceInfo::Format::VanillaDotMc;
            info.sourcePath = dir.absolutePath();
            info.name = dir.dirName();
            results.append(info);
        }
    }

    return results;
}

ExternalImportResult ExternalLauncherScanner::importInstance(const ExternalInstanceInfo& info,
                                                             const QString& targetInstancesRoot,
                                                             SettingsObject* globalSettings,
                                                             const std::function<void(const QString&)>& statusCallback)
{
    ExternalImportResult result;
    result.instanceName = info.name;

    if (targetInstancesRoot.isEmpty() || !QDir(info.sourcePath).exists()) {
        result.errorMessage = QObject::tr("Source or destination folder does not exist.");
        return result;
    }

    FS::ensureFolderPathExists(targetInstancesRoot);
    const QString folderId = allocateUniqueInstanceFolder(targetInstancesRoot, info.name);
    const QString destPath = FS::PathCombine(targetInstancesRoot, folderId);

    if (!QDir().mkpath(destPath)) {
        result.errorMessage = QObject::tr("Could not create destination folder: %1").arg(destPath);
        return result;
    }

    if (statusCallback) {
        statusCallback(QObject::tr("Copying \"%1\"...").arg(info.name));
    }

    if (info.format == ExternalInstanceInfo::Format::MultiMCStyle) {
        // Direct MultiMC / Prism / PolyMC structure copy
        static const QSet<QString> s_skipMmc = { QStringLiteral("crash-reports"), QStringLiteral("logs") };
        if (!safeCopyTree(info.sourcePath, destPath, s_skipMmc)) {
            result.errorMessage = QObject::tr("Failed to copy files from %1").arg(info.sourcePath);
            return result;
        }
        // Ensure instance name is preserved cleanly in instance.cfg
        QSettings cfg(FS::PathCombine(destPath, QStringLiteral("instance.cfg")), QSettings::IniFormat);
        if (cfg.value(QStringLiteral("name")).toString().trimmed().isEmpty()) {
            cfg.setValue(QStringLiteral("name"), info.name);
        }
        if (cfg.value(QStringLiteral("InstanceType")).toString().trimmed().isEmpty()) {
            cfg.setValue(QStringLiteral("InstanceType"), QStringLiteral("OneSix"));
        }
        cfg.sync();

        result.success = true;
        result.instanceId = folderId;
        return result;
    }

    // Non-MultiMC launchers (Modrinth, CurseForge, ATLauncher, GDLauncher, Official/TLauncher):
    // Copy user game data cleanly into <dest>/minecraft while skipping huge launcher caches.
    const QString mcDest = FS::PathCombine(destPath, QStringLiteral("minecraft"));
    QDir().mkpath(mcDest);

    static const QSet<QString> s_skipForeign = {
        QStringLiteral("assets"),        QStringLiteral("libraries"),     QStringLiteral("versions"),
        QStringLiteral("runtime"),       QStringLiteral("logs"),          QStringLiteral("crash-reports"),
        QStringLiteral("webcache"),      QStringLiteral("webcache2"),     QStringLiteral("launcher_profiles.json"),
        QStringLiteral("launcher_accounts.json"), QStringLiteral("launcher_settings.json"),
        QStringLiteral("tlauncherprofiles.json"), QStringLiteral("minecraftinstance.json"),
        QStringLiteral("profile.json"),  QStringLiteral("instance.json"), QStringLiteral("config.json"),
    };

    if (!safeCopyTree(info.sourcePath, mcDest, s_skipForeign)) {
        result.errorMessage = QObject::tr("Failed to copy game files from %1").arg(info.sourcePath);
        return result;
    }

    // Build native Spectralis instance.cfg + mmc-pack.json
    const QString instanceConfigPath = FS::PathCombine(destPath, QStringLiteral("instance.cfg"));
    auto settingsObj = std::make_unique<INISettingsObject>(instanceConfigPath);
    if (globalSettings) {
        auto inst = std::make_unique<MinecraftInstance>(globalSettings, std::move(settingsObj), destPath);
        SettingsObject::Lock const lock(inst->settings());
        inst->settings()->set("InstanceType", "OneSix");
        inst->setName(info.name);
        inst->setIconKey(QStringLiteral("default"));

        auto* components = inst->getPackProfile();
        components->buildingFromScratch();
        const QString mcVer = info.mcVersion.isEmpty() ? QStringLiteral("1.21.4") : info.mcVersion;
        components->setComponentVersion(QStringLiteral("net.minecraft"), mcVer, true);

        const QString loaderUid = loaderUidForType(info.loaderType);
        if (!loaderUid.isEmpty() && !info.loaderVersion.isEmpty()) {
            components->setComponentVersion(loaderUid, info.loaderVersion, true);
        }
        components->saveNow();
    } else {
        QSettings cfg(instanceConfigPath, QSettings::IniFormat);
        cfg.setValue(QStringLiteral("InstanceType"), QStringLiteral("OneSix"));
        cfg.setValue(QStringLiteral("name"), info.name);
        cfg.sync();
    }

    result.success = true;
    result.instanceId = folderId;
    return result;
}

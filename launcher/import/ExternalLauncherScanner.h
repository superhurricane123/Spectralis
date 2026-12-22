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

#include <QList>
#include <QString>

#include <functional>

class SettingsObject;

struct ExternalInstanceInfo {
    enum class Format {
        MultiMCStyle,   // Prism Launcher, PolyMC, MultiMC (instance.cfg + mmc-pack.json)
        ModrinthApp,    // Modrinth App profile directory
        CurseForgeApp,  // CurseForge minecraftinstance.json
        ATLauncher,     // ATLauncher instance.json
        GDLauncher,     // GDLauncher config.json
        VanillaDotMc,   // Official Minecraft / TLauncher / SKLauncher .minecraft or gameDir
    };

    QString launcherName;
    Format format = Format::VanillaDotMc;
    QString name;
    QString sourcePath;
    QString mcVersion;
    QString loaderType;     // "", "fabric", "forge", "neoforge", "quilt"
    QString loaderVersion;
    QString warningNote;    // Non-blocking Spectralis Defender orange warning, if any

    QString displayVersion() const;
};

struct ExternalImportResult {
    bool success = false;
    QString instanceId;
    QString instanceName;
    QString errorMessage;
};

class ExternalLauncherScanner {
   public:
    static QList<ExternalInstanceInfo> scanKnownLaunchers();
    static QList<ExternalInstanceInfo> scanCustomDirectory(const QString& dirPath, const QString& launcherLabel = {});

    static ExternalImportResult importInstance(const ExternalInstanceInfo& info,
                                               const QString& targetInstancesRoot,
                                               SettingsObject* globalSettings,
                                               const std::function<void(const QString&)>& statusCallback = nullptr);
};

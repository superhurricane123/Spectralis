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

#include <QDialog>
#include <QList>
#include <QString>
#include <QUrl>
#include <memory>
#include <optional>
#include <vector>

#include "net/NetJob.h"

class MinecraftInstance;
class QLabel;
class QListWidget;
class QProgressBar;
class QPushButton;

struct OptimizationModCandidate {
    QString slug;
    QString name;
    QString description;
    QString versionNumber;
    QString fileName;
    QUrl downloadUrl;
    QString sha512;
    QString sha1;
    qint64 fileSize = 0;
    bool alreadyInstalled = false;
    bool available = false;
};

class OptimizationPackDialog : public QDialog {
    Q_OBJECT

   public:
    explicit OptimizationPackDialog(MinecraftInstance* instance, QWidget* parent = nullptr);
    ~OptimizationPackDialog() override = default;

    int installedCount() const { return m_installedCount; }

    static QList<OptimizationModCandidate> catalogForLoader(const QString& loader);
    static QUrl buildModrinthVersionsUrl(const QString& slug, const QString& mcVersion, const QString& loader);
    static std::optional<OptimizationModCandidate> parseBestVersionFromJson(const OptimizationModCandidate& base,
                                                                            const QByteArray& jsonBytes);
    static bool isSafeModFilename(const QString& fileName);

   private:
    void resolveInstanceTarget();
    void startFetch();
    void populateList();
    void updateInstallButton();
    void setAllChecked(bool checked);
    void installSelected();

    MinecraftInstance* m_instance = nullptr;
    QString m_mcVersion;
    QString m_loader;
    QString m_loaderDisplay;

    QLabel* m_headerBadge = nullptr;
    QLabel* m_statusLabel = nullptr;
    QProgressBar* m_progressBar = nullptr;
    QListWidget* m_listWidget = nullptr;
    QPushButton* m_selectAllBtn = nullptr;
    QPushButton* m_selectNoneBtn = nullptr;
    QPushButton* m_cancelBtn = nullptr;
    QPushButton* m_installBtn = nullptr;

    QList<OptimizationModCandidate> m_candidates;
    NetJob::Ptr m_fetchJob;
    std::vector<std::unique_ptr<QByteArray>> m_buffers;
    bool m_installing = false;
    int m_installedCount = 0;
};

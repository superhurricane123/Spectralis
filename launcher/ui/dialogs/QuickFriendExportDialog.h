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
#include <QFutureWatcher>
#include <QList>
#include <QSet>
#include <QString>

#include "tasks/Task.h"

class MinecraftInstance;
class QLabel;
class QLineEdit;
class QListWidget;
class QProgressBar;
class QPushButton;
class QRadioButton;
class QWidget;

class QuickFriendExportDialog : public QDialog {
    Q_OBJECT

   public:
    explicit QuickFriendExportDialog(MinecraftInstance* instance, QWidget* parent = nullptr);
    ~QuickFriendExportDialog() override;

   public slots:
    void reject() override;

   private:
    struct ContentEntry {
        QString rel;
        qint64 size = 0;
        QString sha512;
    };

    struct AnalysisResult {
        QList<ContentEntry> content;
        qint64 configBytes = 0;
        int configFiles = 0;
    };

    void startAnalysis();
    void onAnalysisFinished();
    void resolveHashesWithModrinth(const QStringList& hashes);
    void showSummary();
    void updateEstimate();
    void savePack();

    MinecraftInstance* m_instance = nullptr;
    QString m_gameRoot;

    QFutureWatcher<AnalysisResult> m_analysisWatcher;
    Task::Ptr m_apiTask;
    AnalysisResult m_analysis;
    QSet<QString> m_linkedRels;
    QList<ContentEntry> m_localEntries;
    qint64 m_localBytes = 0;
    bool m_apiFailed = false;
    bool m_summaryReady = false;
    bool m_exporting = false;

    QLineEdit* m_nameEdit = nullptr;
    QLineEdit* m_versionEdit = nullptr;
    QWidget* m_busyWidget = nullptr;
    QProgressBar* m_progressBar = nullptr;
    QLabel* m_statusLabel = nullptr;
    QWidget* m_summaryWidget = nullptr;
    QLabel* m_linkedLabel = nullptr;
    QLabel* m_configLabel = nullptr;
    QLabel* m_apiWarningLabel = nullptr;
    QWidget* m_localSection = nullptr;
    QLabel* m_localLabel = nullptr;
    QListWidget* m_localList = nullptr;
    QRadioButton* m_includeLocalRadio = nullptr;
    QRadioButton* m_skipLocalRadio = nullptr;
    QLabel* m_skipWarningLabel = nullptr;
    QLabel* m_estimateLabel = nullptr;
    QPushButton* m_saveBtn = nullptr;
    QPushButton* m_cancelBtn = nullptr;
};

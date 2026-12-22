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

#include "import/ExternalLauncherScanner.h"

class QCheckBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QTreeWidget;

class LauncherMigrationDialog : public QDialog {
    Q_OBJECT

   public:
    explicit LauncherMigrationDialog(QWidget* parent = nullptr);

   private slots:
    void rescan();
    void browseCustomFolder();
    void selectAll();
    void deselectAll();
    void startImport();
    void updateImportButtonState();

   private:
    void populateTree();

    QList<ExternalInstanceInfo> m_found;
    QTreeWidget* m_tree = nullptr;
    QLabel* m_statusLabel = nullptr;
    QProgressBar* m_progressBar = nullptr;
    QCheckBox* m_groupByLauncherCheck = nullptr;
    QPushButton* m_rescanBtn = nullptr;
    QPushButton* m_browseBtn = nullptr;
    QPushButton* m_importBtn = nullptr;
    QPushButton* m_closeBtn = nullptr;
    bool m_importing = false;
};

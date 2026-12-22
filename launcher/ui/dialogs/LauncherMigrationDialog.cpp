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

#include "LauncherMigrationDialog.h"

#include <QCheckBox>
#include <QDir>
#include <QFileDialog>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSet>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QtConcurrent>

#include "Application.h"
#include "InstanceList.h"
#include "security/SpectralisDefender.h"
#include "settings/SettingsObject.h"
#include "ui/dialogs/CustomMessageBox.h"

LauncherMigrationDialog::LauncherMigrationDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Import Instances from Other Launchers"));
    setMinimumSize(760, 500);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(10);

    auto* subtitle = new QLabel(
        tr("Automatically finds instances from Prism Launcher, MultiMC, PolyMC, Modrinth App, CurseForge, ATLauncher, GDLauncher, "
           "and Official / TLauncher Minecraft. Your original launcher files are copied safely and never modified."),
        this);
    subtitle->setWordWrap(true);
    subtitle->setProperty("muted", true);
    layout->addWidget(subtitle);

    // Top controls row
    auto* controlsRow = new QHBoxLayout();
    controlsRow->setSpacing(8);

    m_rescanBtn = new QPushButton(tr("Rescan"), this);
    connect(m_rescanBtn, &QPushButton::clicked, this, &LauncherMigrationDialog::rescan);
    controlsRow->addWidget(m_rescanBtn);

    m_browseBtn = new QPushButton(tr("Browse Folder..."), this);
    connect(m_browseBtn, &QPushButton::clicked, this, &LauncherMigrationDialog::browseCustomFolder);
    controlsRow->addWidget(m_browseBtn);

    auto* selectAllBtn = new QPushButton(tr("Select All"), this);
    connect(selectAllBtn, &QPushButton::clicked, this, &LauncherMigrationDialog::selectAll);
    controlsRow->addWidget(selectAllBtn);

    auto* deselectAllBtn = new QPushButton(tr("Deselect All"), this);
    connect(deselectAllBtn, &QPushButton::clicked, this, &LauncherMigrationDialog::deselectAll);
    controlsRow->addWidget(deselectAllBtn);

    controlsRow->addStretch(1);

    m_groupByLauncherCheck = new QCheckBox(tr("Group by source launcher"), this);
    m_groupByLauncherCheck->setChecked(true);
    controlsRow->addWidget(m_groupByLauncherCheck);

    layout->addLayout(controlsRow);

    // Detected instances tree
    m_tree = new QTreeWidget(this);
    m_tree->setColumnCount(4);
    m_tree->setHeaderLabels({ tr("Instance"), tr("Launcher"), tr("Version / Loader"), tr("Notice") });
    m_tree->setRootIsDecorated(false);
    m_tree->setAlternatingRowColors(true);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Interactive);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_tree->setColumnWidth(0, 230);
    connect(m_tree, &QTreeWidget::itemChanged, this, &LauncherMigrationDialog::updateImportButtonState);
    layout->addWidget(m_tree, 1);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setProperty("muted", true);
    layout->addWidget(m_statusLabel);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setVisible(false);
    layout->addWidget(m_progressBar);

    // Bottom buttons
    auto* bottomRow = new QHBoxLayout();
    bottomRow->addStretch(1);

    m_closeBtn = new QPushButton(tr("Close"), this);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::reject);
    bottomRow->addWidget(m_closeBtn);

    m_importBtn = new QPushButton(tr("Import Selected"), this);
    m_importBtn->setProperty("accent", true);
    m_importBtn->setDefault(true);
    m_importBtn->setEnabled(false);
    connect(m_importBtn, &QPushButton::clicked, this, &LauncherMigrationDialog::startImport);
    bottomRow->addWidget(m_importBtn);

    layout->addLayout(bottomRow);

    rescan();
}

void LauncherMigrationDialog::rescan()
{
    if (m_importing) {
        return;
    }
    m_found = ExternalLauncherScanner::scanKnownLaunchers();
    populateTree();
}

void LauncherMigrationDialog::browseCustomFolder()
{
    if (m_importing) {
        return;
    }
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Select Launcher or Instance Folder"), QDir::homePath());
    if (dir.isEmpty()) {
        return;
    }

    const auto extra = ExternalLauncherScanner::scanCustomDirectory(dir);
    if (extra.isEmpty()) {
        CustomMessageBox::selectable(this, tr("No Instances Found"),
                                     tr("No compatible Minecraft instances were found in:\n%1").arg(dir), QMessageBox::Information)
            ->exec();
        return;
    }

    QSet<QString> existing;
    for (const auto& item : m_found) {
        existing.insert(item.sourcePath);
    }
    for (const auto& item : extra) {
        if (!existing.contains(item.sourcePath)) {
            m_found.append(item);
            existing.insert(item.sourcePath);
        }
    }
    populateTree();
}

void LauncherMigrationDialog::populateTree()
{
    QSignalBlocker blocker(m_tree);
    m_tree->clear();

    for (int i = 0; i < m_found.size(); ++i) {
        const auto& info = m_found.at(i);
        auto* item = new QTreeWidgetItem(m_tree);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(0, Qt::Checked);
        item->setData(0, Qt::UserRole, i);
        item->setText(0, info.name);
        item->setToolTip(0, info.sourcePath);
        item->setText(1, info.launcherName);
        item->setText(2, info.displayVersion());

        if (SpectralisDefender::instance().isEnabled() && !info.warningNote.isEmpty()) {
            item->setText(3, QStringLiteral("⚠ ") + info.warningNote);
            item->setForeground(3, QColor(QStringLiteral("#F59E0B")));
            item->setToolTip(3, tr("Spectralis Defender noticed an unusual command or URL in this instance. "
                                   "You can still import it safely if you trust it."));
        } else {
            item->setText(3, tr("Ready"));
        }
    }

    if (m_found.isEmpty()) {
        m_statusLabel->setText(
            tr("No instances detected automatically. Click \"Browse Folder...\" to pick another launcher folder manually."));
    } else {
        m_statusLabel->setText(tr("Found %n instance(s). Choose which ones to copy into Spectralis.", "", m_found.size()));
    }

    updateImportButtonState();
}

void LauncherMigrationDialog::selectAll()
{
    QSignalBlocker blocker(m_tree);
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        m_tree->topLevelItem(i)->setCheckState(0, Qt::Checked);
    }
    updateImportButtonState();
}

void LauncherMigrationDialog::deselectAll()
{
    QSignalBlocker blocker(m_tree);
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        m_tree->topLevelItem(i)->setCheckState(0, Qt::Unchecked);
    }
    updateImportButtonState();
}

void LauncherMigrationDialog::updateImportButtonState()
{
    int selectedCount = 0;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        if (m_tree->topLevelItem(i)->checkState(0) == Qt::Checked) {
            ++selectedCount;
        }
    }
    m_importBtn->setEnabled(!m_importing && selectedCount > 0);
    m_importBtn->setText(selectedCount > 0 ? tr("Import Selected (%1)").arg(selectedCount) : tr("Import Selected"));
}

void LauncherMigrationDialog::startImport()
{
    if (m_importing) {
        return;
    }

    QList<ExternalInstanceInfo> toImport;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        auto* item = m_tree->topLevelItem(i);
        if (item->checkState(0) == Qt::Checked) {
            const int idx = item->data(0, Qt::UserRole).toInt();
            if (idx >= 0 && idx < m_found.size()) {
                toImport.append(m_found.at(idx));
            }
        }
    }
    if (toImport.isEmpty()) {
        return;
    }

    m_importing = true;
    m_importBtn->setEnabled(false);
    m_rescanBtn->setEnabled(false);
    m_browseBtn->setEnabled(false);
    m_closeBtn->setEnabled(false);
    m_tree->setEnabled(false);
    m_progressBar->setVisible(true);
    m_progressBar->setRange(0, toImport.size());
    m_progressBar->setValue(0);

    const QString instancesRoot = APPLICATION->settings()->get("InstanceDir").toString();
    const bool groupByLauncher = m_groupByLauncherCheck->isChecked();
    auto* globalSettings = APPLICATION->settings();

    struct BatchResult {
        int succeeded = 0;
        QStringList errors;
        QList<QPair<QString, QString>> importedGroups;  // instanceId -> groupName
    };

    auto* watcher = new QFutureWatcher<BatchResult>(this);
    connect(watcher, &QFutureWatcher<BatchResult>::finished, this, [this, watcher, groupByLauncher]() {
        const BatchResult res = watcher->result();
        watcher->deleteLater();

        if (APPLICATION && APPLICATION->instances()) {
            APPLICATION->instances()->loadList();
            if (groupByLauncher) {
                for (const auto& pair : res.importedGroups) {
                    APPLICATION->instances()->setInstanceGroup(pair.first, pair.second);
                }
            }
        }

        m_importing = false;
        m_rescanBtn->setEnabled(true);
        m_browseBtn->setEnabled(true);
        m_closeBtn->setEnabled(true);
        m_tree->setEnabled(true);
        m_progressBar->setVisible(false);
        updateImportButtonState();

        QString summary = tr("Successfully imported %n instance(s) into Spectralis.", "", res.succeeded);
        if (!res.errors.isEmpty()) {
            summary += QStringLiteral("\n\n") + tr("Some instances could not be imported:\n") + res.errors.join(QLatin1Char('\n'));
        }
        m_statusLabel->setText(tr("Imported %n instance(s).", "", res.succeeded));

        CustomMessageBox::selectable(this, tr("Import Complete"), summary,
                                     res.errors.isEmpty() ? QMessageBox::Information : QMessageBox::Warning)
            ->exec();

        if (res.succeeded > 0 && res.errors.isEmpty()) {
            accept();
        }
    });

    auto future = QtConcurrent::run([this, toImport, instancesRoot, globalSettings]() -> BatchResult {
        BatchResult batch;
        int done = 0;
        for (const auto& info : toImport) {
            QMetaObject::invokeMethod(
                this,
                [this, name = info.name, done]() {
                    m_statusLabel->setText(tr("Copying \"%1\"...").arg(name));
                    m_progressBar->setValue(done);
                },
                Qt::QueuedConnection);

            const auto res = ExternalLauncherScanner::importInstance(info, instancesRoot, globalSettings);
            if (res.success) {
                ++batch.succeeded;
                batch.importedGroups.append({ res.instanceId, tr("Imported (%1)").arg(info.launcherName) });
            } else {
                batch.errors.append(QStringLiteral("%1: %2").arg(info.name, res.errorMessage));
            }
            ++done;
            QMetaObject::invokeMethod(this, [this, done]() { m_progressBar->setValue(done); }, Qt::QueuedConnection);
        }
        return batch;
    });

    watcher->setFuture(future);
}

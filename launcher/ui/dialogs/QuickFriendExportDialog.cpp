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

#include "QuickFriendExportDialog.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QtConcurrentRun>
#include <algorithm>

#include "BuildConfig.h"
#include "FileSystem.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/mod/Mod.h"
#include "minecraft/mod/ModFolderModel.h"
#include "modplatform/ModIndex.h"
#include "modplatform/modrinth/ModrinthAPI.h"
#include "modplatform/modrinth/ModrinthPackExportTask.h"
#include "modplatform/modrinth/QuickFriendExport.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ProgressDialog.h"

namespace {
QString formatBytes(qint64 bytes)
{
    return QLocale().formattedDataSize(qMax<qint64>(0, bytes));
}
}  // namespace

QuickFriendExportDialog::QuickFriendExportDialog(MinecraftInstance* instance, QWidget* parent)
    : QDialog(parent), m_instance(instance), m_gameRoot(instance ? instance->gameRoot() : QString())
{
    setWindowTitle(tr("Quick Export for Friends (.mrpack)"));
    setMinimumWidth(520);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(20, 20, 20, 20);
    rootLayout->setSpacing(12);

    auto* titleLabel = new QLabel(tr("Quick Export for Friends"), this);
    QFont titleFont = titleLabel->font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 3);
    titleLabel->setFont(titleFont);
    rootLayout->addWidget(titleLabel);

    auto* subtitleLabel =
        new QLabel(tr("Creates a small .mrpack: mods are saved as Modrinth links instead of copying .jar files."), this);
    subtitleLabel->setWordWrap(true);
    subtitleLabel->setStyleSheet(QStringLiteral("color: #9BA3B0;"));
    rootLayout->addWidget(subtitleLabel);

    auto* form = new QFormLayout();
    form->setSpacing(8);
    m_nameEdit = new QLineEdit(m_instance ? m_instance->name() : QString(), this);
    m_versionEdit = new QLineEdit(QStringLiteral("1.0"), this);
    form->addRow(tr("Pack name:"), m_nameEdit);
    form->addRow(tr("Version:"), m_versionEdit);
    rootLayout->addLayout(form);

    m_busyWidget = new QWidget(this);
    auto* busyLayout = new QVBoxLayout(m_busyWidget);
    busyLayout->setContentsMargins(0, 8, 0, 8);
    busyLayout->setSpacing(6);
    m_statusLabel = new QLabel(tr("Analyzing files..."), m_busyWidget);
    m_progressBar = new QProgressBar(m_busyWidget);
    m_progressBar->setRange(0, 0);
    m_progressBar->setTextVisible(false);
    busyLayout->addWidget(m_statusLabel);
    busyLayout->addWidget(m_progressBar);
    rootLayout->addWidget(m_busyWidget);

    m_summaryWidget = new QWidget(this);
    m_summaryWidget->setVisible(false);
    auto* sumLayout = new QVBoxLayout(m_summaryWidget);
    sumLayout->setContentsMargins(0, 4, 0, 4);
    sumLayout->setSpacing(8);

    m_linkedLabel = new QLabel(m_summaryWidget);
    m_configLabel = new QLabel(m_summaryWidget);
    auto* excludedNote = new QLabel(tr("Worlds, logs, crash reports, screenshots and caches are excluded automatically."), m_summaryWidget);
    excludedNote->setWordWrap(true);
    excludedNote->setStyleSheet(QStringLiteral("color: #9BA3B0;"));
    sumLayout->addWidget(m_linkedLabel);
    sumLayout->addWidget(m_configLabel);
    sumLayout->addWidget(excludedNote);

    m_apiWarningLabel = new QLabel(tr("Could not reach Modrinth — local count may be inaccurate"), m_summaryWidget);
    m_apiWarningLabel->setWordWrap(true);
    m_apiWarningLabel->setStyleSheet(QStringLiteral("color: #F59E0B;"));
    m_apiWarningLabel->setVisible(false);
    sumLayout->addWidget(m_apiWarningLabel);

    m_localSection = new QWidget(m_summaryWidget);
    auto* localLayout = new QVBoxLayout(m_localSection);
    localLayout->setContentsMargins(0, 6, 0, 0);
    localLayout->setSpacing(6);
    m_localLabel = new QLabel(m_localSection);
    m_localList = new QListWidget(m_localSection);
    m_localList->setMaximumHeight(120);
    m_includeLocalRadio = new QRadioButton(m_localSection);
    m_includeLocalRadio->setChecked(true);
    m_skipLocalRadio = new QRadioButton(tr("Skip them (friends will need to add them manually)"), m_localSection);
    m_skipWarningLabel = new QLabel(tr("Skipped local mods will not be downloaded automatically for your friends."), m_localSection);
    m_skipWarningLabel->setWordWrap(true);
    m_skipWarningLabel->setStyleSheet(QStringLiteral("color: #F59E0B;"));
    m_skipWarningLabel->setVisible(false);

    localLayout->addWidget(m_localLabel);
    localLayout->addWidget(m_localList);
    localLayout->addWidget(m_includeLocalRadio);
    localLayout->addWidget(m_skipLocalRadio);
    localLayout->addWidget(m_skipWarningLabel);
    m_localSection->setVisible(false);
    sumLayout->addWidget(m_localSection);

    m_estimateLabel = new QLabel(m_summaryWidget);
    QFont estFont = m_estimateLabel->font();
    estFont.setBold(true);
    m_estimateLabel->setFont(estFont);
    sumLayout->addWidget(m_estimateLabel);

    rootLayout->addWidget(m_summaryWidget);
    rootLayout->addStretch(1);

    auto* btnLayout = new QHBoxLayout();
    btnLayout->addStretch(1);
    m_cancelBtn = new QPushButton(tr("Cancel"), this);
    m_saveBtn = new QPushButton(tr("Save .mrpack..."), this);
    m_saveBtn->setProperty("accent", true);
    m_saveBtn->setEnabled(false);
    btnLayout->addWidget(m_cancelBtn);
    btnLayout->addWidget(m_saveBtn);
    rootLayout->addLayout(btnLayout);

    connect(m_includeLocalRadio, &QRadioButton::toggled, this, &QuickFriendExportDialog::updateEstimate);
    connect(m_skipLocalRadio, &QRadioButton::toggled, this, &QuickFriendExportDialog::updateEstimate);
    connect(m_cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_saveBtn, &QPushButton::clicked, this, &QuickFriendExportDialog::savePack);
    connect(&m_analysisWatcher, &QFutureWatcher<AnalysisResult>::finished, this, &QuickFriendExportDialog::onAnalysisFinished);

    QTimer::singleShot(0, this, &QuickFriendExportDialog::startAnalysis);
}

QuickFriendExportDialog::~QuickFriendExportDialog()
{
    if (m_apiTask) {
        m_apiTask->abort();
        m_apiTask.reset();
    }
    if (m_analysisWatcher.isRunning()) {
        m_analysisWatcher.disconnect(this);
    }
}

void QuickFriendExportDialog::reject()
{
    if (m_apiTask) {
        m_apiTask->abort();
        m_apiTask.reset();
    }
    QDialog::reject();
}

void QuickFriendExportDialog::startAnalysis()
{
    const QString rootPath = m_gameRoot;
    auto future = QtConcurrent::run([rootPath]() -> AnalysisResult {
        AnalysisResult result;
        const QDir rootDir(rootPath);
        const QString canonicalRoot = QFileInfo(rootPath).canonicalFilePath();
        if (canonicalRoot.isEmpty()) {
            return result;
        }
        const QString canonicalPrefix = canonicalRoot.endsWith(QLatin1Char('/')) ? canonicalRoot : canonicalRoot + QLatin1Char('/');

        auto isInsideRoot = [&canonicalPrefix](const QFileInfo& info) -> bool {
            if (info.isSymLink()) {
                return false;
            }
            const QString canon = info.canonicalFilePath();
            return !canon.isEmpty() && canon.startsWith(canonicalPrefix);
        };

        // 1. Safe config overrides: options.txt, config/, defaultconfigs/
        const QFileInfo optionsInfo(rootDir.filePath(QStringLiteral("options.txt")));
        if (optionsInfo.exists() && optionsInfo.isFile() && isInsideRoot(optionsInfo)) {
            result.configFiles += 1;
            result.configBytes += optionsInfo.size();
        }
        for (const QString& cfgDirName : QuickFriendExport::configDirectories()) {
            const QString dirPath = rootDir.filePath(cfgDirName);
            if (!QFileInfo(dirPath).isDir()) {
                continue;
            }
            QDirIterator it(dirPath, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                it.next();
                const QFileInfo fi = it.fileInfo();
                if (!isInsideRoot(fi)) {
                    continue;
                }
                const QString rel = rootDir.relativeFilePath(fi.absoluteFilePath());
                if (QuickFriendExport::isConfigOverride(rel)) {
                    result.configFiles += 1;
                    result.configBytes += fi.size();
                }
            }
        }

        // 2. Linkable content folders: stream-hash with SHA512
        for (const QString& prefix : QuickFriendExport::contentPrefixes()) {
            QString folder = prefix;
            if (folder.endsWith(QLatin1Char('/'))) {
                folder.chop(1);
            }
            const QString dirPath = rootDir.filePath(folder);
            if (!QFileInfo(dirPath).isDir()) {
                continue;
            }
            QDirIterator it(dirPath, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                it.next();
                const QFileInfo fi = it.fileInfo();
                if (!isInsideRoot(fi)) {
                    continue;
                }
                const QString rel = QDir::fromNativeSeparators(rootDir.relativeFilePath(fi.absoluteFilePath()));
                if (!QuickFriendExport::isLinkableContent(rel)) {
                    continue;
                }
                QFile file(fi.absoluteFilePath());
                if (!file.open(QIODevice::ReadOnly)) {
                    continue;
                }
                QCryptographicHash hasher(QCryptographicHash::Sha512);
                if (!hasher.addData(&file)) {
                    continue;
                }
                ContentEntry entry;
                entry.rel = rel;
                entry.size = fi.size();
                entry.sha512 = QString::fromLatin1(hasher.result().toHex());
                result.content.append(entry);
            }
        }
        return result;
    });

    m_analysisWatcher.setFuture(future);
}

void QuickFriendExportDialog::onAnalysisFinished()
{
    m_analysis = m_analysisWatcher.result();
    m_linkedRels.clear();

    const QDir rootDir(m_gameRoot);
    QSet<QString> indexedLinked;
    if (m_instance && m_instance->loaderModList()) {
        const auto allMods = m_instance->loaderModList()->allMods();
        for (Mod* mod : allMods) {
            if (!mod || !mod->metadata()) {
                continue;
            }
            const QUrl& url = mod->metadata()->url;
            if (!url.isEmpty() && BuildConfig.MODRINTH_MRPACK_HOSTS.contains(url.host())) {
                const QString rel = QDir::fromNativeSeparators(rootDir.relativeFilePath(mod->fileinfo().absoluteFilePath()));
                indexedLinked.insert(rel);
            }
        }
    }

    QStringList pendingHashes;
    for (const ContentEntry& entry : m_analysis.content) {
        if (indexedLinked.contains(entry.rel)) {
            m_linkedRels.insert(entry.rel);
        } else if (!entry.sha512.isEmpty()) {
            pendingHashes.append(entry.sha512);
        }
    }

    if (pendingHashes.isEmpty()) {
        showSummary();
    } else {
        m_statusLabel->setText(tr("Checking mods on Modrinth..."));
        resolveHashesWithModrinth(pendingHashes);
    }
}

void QuickFriendExportDialog::resolveHashesWithModrinth(const QStringList& hashes)
{
    auto [versionsTask, response] = ModrinthAPI::currentVersions(hashes, QStringLiteral("sha512"));
    m_apiTask = versionsTask;

    connect(versionsTask.get(), &Task::succeeded, this, [this, response] {
        const QByteArray payload = response ? *response : QByteArray();
        m_apiTask.reset();

        QJsonParseError parseErr{};
        const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseErr);
        if (parseErr.error == QJsonParseError::NoError && doc.isObject()) {
            const QJsonObject rootObj = doc.object();
            for (const ContentEntry& entry : m_analysis.content) {
                if (m_linkedRels.contains(entry.rel)) {
                    continue;
                }
                const QJsonObject verObj = rootObj.value(entry.sha512).toObject();
                if (verObj.isEmpty()) {
                    continue;
                }
                const QJsonArray filesArr = verObj.value(QStringLiteral("files")).toArray();
                const bool matched = std::any_of(filesArr.cbegin(), filesArr.cend(), [&entry](const QJsonValue& v) {
                    return v.toObject().value(QStringLiteral("hashes")).toObject().value(QStringLiteral("sha512")).toString() ==
                           entry.sha512;
                });
                if (matched) {
                    m_linkedRels.insert(entry.rel);
                }
            }
        } else {
            m_apiFailed = true;
        }
        showSummary();
    });

    connect(versionsTask.get(), &Task::failed, this, [this](QString) {
        m_apiTask.reset();
        m_apiFailed = true;
        showSummary();
    });

    connect(versionsTask.get(), &Task::aborted, this, [this] { m_apiTask.reset(); });

    versionsTask->start();
}

void QuickFriendExportDialog::showSummary()
{
    m_localEntries.clear();
    m_localBytes = 0;

    for (const ContentEntry& entry : m_analysis.content) {
        if (!m_linkedRels.contains(entry.rel)) {
            m_localEntries.append(entry);
            m_localBytes += entry.size;
        }
    }

    m_linkedLabel->setText(tr("Linked from Modrinth: %1").arg(static_cast<int>(m_linkedRels.size())));
    m_configLabel->setText(tr("Config files included (config, options.txt): %1").arg(m_analysis.configFiles));
    m_apiWarningLabel->setVisible(m_apiFailed);

    if (!m_localEntries.isEmpty()) {
        m_localSection->setVisible(true);
        m_localLabel->setText(tr("Local files not found on Modrinth: %1").arg(static_cast<int>(m_localEntries.size())));
        m_localList->clear();
        for (const ContentEntry& entry : m_localEntries) {
            m_localList->addItem(QStringLiteral("%1 (%2)").arg(QFileInfo(entry.rel).fileName(), formatBytes(entry.size)));
        }
        m_includeLocalRadio->setText(tr("Include them in the pack (+%1)").arg(formatBytes(m_localBytes)));
        if (m_apiFailed) {
            m_includeLocalRadio->setChecked(true);
            m_skipLocalRadio->setEnabled(false);
        } else {
            m_skipLocalRadio->setEnabled(true);
        }
    } else {
        m_localSection->setVisible(false);
    }

    m_busyWidget->setVisible(false);
    m_summaryWidget->setVisible(true);
    m_summaryReady = true;
    m_saveBtn->setEnabled(true);
    updateEstimate();
    adjustSize();
}

void QuickFriendExportDialog::updateEstimate()
{
    const bool skipLocal = m_localSection->isVisible() && m_skipLocalRadio->isChecked();
    m_skipWarningLabel->setVisible(skipLocal);
    const qint64 includedLocal = skipLocal ? 0 : m_localBytes;
    const qint64 est =
        QuickFriendExport::estimateMrpackSize(static_cast<int>(m_linkedRels.size()), m_analysis.configBytes, includedLocal);
    m_estimateLabel->setText(tr("Estimated file size: ≈ %1").arg(formatBytes(est)));
}

void QuickFriendExportDialog::savePack()
{
    if (!m_instance || !m_summaryReady || m_exporting) {
        return;
    }
    m_exporting = true;
    m_saveBtn->setEnabled(false);

    const QString name = m_nameEdit->text().trimmed().isEmpty() ? m_instance->name() : m_nameEdit->text().trimmed();
    const QString version = m_versionEdit->text().trimmed().isEmpty() ? QStringLiteral("1.0") : m_versionEdit->text().trimmed();
    const QString filename = FS::RemoveInvalidFilenameChars(name);

    QString output = QFileDialog::getSaveFileName(this, tr("Export %1").arg(name), FS::PathCombine(QDir::homePath(), filename + ".mrpack"),
                                                  tr("Modrinth pack") + " (*.mrpack *.zip)", nullptr);
    if (output.isEmpty()) {
        m_exporting = false;
        m_saveBtn->setEnabled(true);
        return;
    }
    if (!(output.endsWith(QStringLiteral(".zip")) || output.endsWith(QStringLiteral(".mrpack")))) {
        output.append(QStringLiteral(".mrpack"));
    }

    QSet<QString> skippedLocal;
    if (m_localSection->isVisible() && m_skipLocalRadio->isChecked()) {
        for (const ContentEntry& entry : m_localEntries) {
            skippedLocal.insert(entry.rel);
        }
    }

    const QDir rootDir(m_gameRoot);
    auto filter = [rootDir, skippedLocal](const QFileInfo& fi) -> bool {
        if (fi.isSymLink()) {
            return true;
        }
        const QString rel = QDir::fromNativeSeparators(rootDir.relativeFilePath(fi.absoluteFilePath()));
        return QuickFriendExport::shouldExclude(rel, skippedLocal);
    };

    auto* task = new ModrinthPackExportTask(name, version, QString(), true, m_instance, output, filter);
    connect(task, &Task::failed, this, [this](const QString& reason) {
        CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Warning)->exec();
    });
    connect(task, &Task::finished, task, &Task::deleteLater);

    ProgressDialog progress(this);
    const int res = progress.execWithTask(task);
    m_exporting = false;
    m_saveBtn->setEnabled(true);

    if (res == QDialog::Accepted) {
        CustomMessageBox::selectable(this, tr("Quick Export for Friends"), tr("Saved to %1").arg(output), QMessageBox::Information)->exec();
        accept();
    }
}

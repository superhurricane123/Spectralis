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
#include "OptimizationPackDialog.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <algorithm>
#include <tuple>

#include "Application.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "minecraft/mod/ModFolderModel.h"
#include "net/ChecksumValidator.h"
#include "net/Request.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ProgressDialog.h"

namespace {
QString formatFileSize(qint64 bytes)
{
    if (bytes <= 0) {
        return {};
    }
    if (bytes < 1024 * 1024) {
        return QStringLiteral("%1 KB").arg(qMax<qint64>(1, bytes / 1024));
    }
    return QStringLiteral("%1 MB").arg(QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0), 'f', 2));
}

bool isModAlreadyInstalledInDir(const QString& modsDirPath, const QString& slug)
{
    const QDir dir(modsDirPath);
    if (!dir.exists()) {
        return false;
    }
    const QString lowerSlug = slug.toLower();
    const QString compactSlug = QString(lowerSlug).remove(QLatin1Char('-'));
    const QStringList files = dir.entryList({ QStringLiteral("*.jar"), QStringLiteral("*.jar.disabled") }, QDir::Files);
    for (const QString& file : files) {
        const QString lowerFile = file.toLower();
        if (lowerFile.startsWith(lowerSlug + QLatin1Char('-')) || lowerFile.startsWith(lowerSlug + QLatin1Char('_')) ||
            lowerFile.startsWith(compactSlug + QLatin1Char('-')) || lowerFile.startsWith(compactSlug + QLatin1Char('_'))) {
            return true;
        }
    }
    return false;
}
}  // namespace

QList<OptimizationModCandidate> OptimizationPackDialog::catalogForLoader(const QString& loader)
{
    const QString l = loader.trimmed().toLower();
    auto trDesc = [](const char* s) { return QCoreApplication::translate("OptimizationPackDialog", s); };

    if (l == QStringLiteral("fabric") || l == QStringLiteral("quilt")) {
        return {
            { QStringLiteral("sodium"), QStringLiteral("Sodium"), trDesc("Modern rendering engine for huge FPS gains") },
            { QStringLiteral("lithium"), QStringLiteral("Lithium"), trDesc("Server/tick, physics, and AI optimizations") },
            { QStringLiteral("ferrite-core"), QStringLiteral("FerriteCore"), trDesc("Significantly reduces RAM usage") },
            { QStringLiteral("entityculling"), QStringLiteral("Entity Culling"),
              trDesc("Skips rendering hidden entities and block entities") },
            { QStringLiteral("immediatelyfast"), QStringLiteral("ImmediatelyFast"),
              trDesc("Faster HUD, text, particles, and entity rendering") },
        };
    }

    if (l == QStringLiteral("neoforge")) {
        return {
            { QStringLiteral("sodium"), QStringLiteral("Sodium"), trDesc("Modern rendering engine for huge FPS gains") },
            { QStringLiteral("embeddium"), QStringLiteral("Embeddium"), trDesc("High-FPS rendering optimization") },
            { QStringLiteral("ferrite-core"), QStringLiteral("FerriteCore"), trDesc("Significantly reduces RAM usage") },
            { QStringLiteral("entityculling"), QStringLiteral("Entity Culling"),
              trDesc("Skips rendering hidden entities and block entities") },
            { QStringLiteral("immediatelyfast"), QStringLiteral("ImmediatelyFast"),
              trDesc("Faster HUD, text, particles, and entity rendering") },
            { QStringLiteral("modernfix"), QStringLiteral("ModernFix"), trDesc("Faster startup and lower memory usage") },
        };
    }

    if (l == QStringLiteral("forge")) {
        return {
            { QStringLiteral("embeddium"), QStringLiteral("Embeddium"), trDesc("High-FPS rendering optimization for Forge") },
            { QStringLiteral("ferrite-core"), QStringLiteral("FerriteCore"), trDesc("Significantly reduces RAM usage") },
            { QStringLiteral("entityculling"), QStringLiteral("Entity Culling"),
              trDesc("Skips rendering hidden entities and block entities") },
            { QStringLiteral("immediatelyfast"), QStringLiteral("ImmediatelyFast"),
              trDesc("Faster HUD, text, particles, and entity rendering") },
            { QStringLiteral("modernfix"), QStringLiteral("ModernFix"), trDesc("Faster startup and lower memory usage") },
        };
    }

    return {};
}

QUrl OptimizationPackDialog::buildModrinthVersionsUrl(const QString& slug, const QString& mcVersion, const QString& loader)
{
    QUrl url(QStringLiteral("https://api.modrinth.com/v2/project/%1/version").arg(slug.trimmed()));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("loaders"), QStringLiteral("[\"%1\"]").arg(loader.trimmed().toLower()));
    query.addQueryItem(QStringLiteral("game_versions"), QStringLiteral("[\"%1\"]").arg(mcVersion.trimmed()));
    url.setQuery(query);
    return url;
}

bool OptimizationPackDialog::isSafeModFilename(const QString& fileName)
{
    if (fileName.isEmpty() || fileName.startsWith(QLatin1Char('.')) || fileName.contains(QStringLiteral(".."))) {
        return false;
    }
    if (!fileName.endsWith(QStringLiteral(".jar"), Qt::CaseInsensitive)) {
        return false;
    }
    static const QRegularExpression safeRe(QStringLiteral("^[A-Za-z0-9._+-]{1,180}$"));
    return safeRe.match(fileName).hasMatch();
}

std::optional<OptimizationModCandidate> OptimizationPackDialog::parseBestVersionFromJson(const OptimizationModCandidate& base,
                                                                                         const QByteArray& jsonBytes)
{
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
    if (!doc.isArray()) {
        return std::nullopt;
    }
    const QJsonArray versions = doc.array();
    if (versions.isEmpty()) {
        return std::nullopt;
    }

    auto tryPick = [&base](const QJsonObject& versionObj) -> std::optional<OptimizationModCandidate> {
        const QJsonArray files = versionObj.value(QStringLiteral("files")).toArray();
        QJsonObject chosenFile;
        for (const QJsonValue& fv : files) {
            const QJsonObject fObj = fv.toObject();
            const QString fname = fObj.value(QStringLiteral("filename")).toString();
            if (!isSafeModFilename(fname)) {
                continue;
            }
            if (fObj.value(QStringLiteral("primary")).toBool()) {
                chosenFile = fObj;
                break;
            }
            if (chosenFile.isEmpty()) {
                chosenFile = fObj;
            }
        }
        if (chosenFile.isEmpty()) {
            return std::nullopt;
        }

        const QUrl dlUrl(chosenFile.value(QStringLiteral("url")).toString());
        if (!dlUrl.isValid() || dlUrl.scheme().compare(QStringLiteral("https"), Qt::CaseInsensitive) != 0) {
            return std::nullopt;
        }

        const QJsonObject hashes = chosenFile.value(QStringLiteral("hashes")).toObject();
        const QString sha512 = hashes.value(QStringLiteral("sha512")).toString().trimmed();
        const QString sha1 = hashes.value(QStringLiteral("sha1")).toString().trimmed();
        if (sha512.isEmpty() && sha1.isEmpty()) {
            return std::nullopt;
        }

        OptimizationModCandidate out = base;
        out.versionNumber = versionObj.value(QStringLiteral("version_number")).toString().trimmed();
        out.fileName = chosenFile.value(QStringLiteral("filename")).toString().trimmed();
        out.downloadUrl = dlUrl;
        out.sha512 = sha512;
        out.sha1 = sha1;
        out.fileSize = chosenFile.value(QStringLiteral("size")).toInteger();
        out.available = true;
        return out;
    };

    // Pass 1: prefer stable release versions
    for (const QJsonValue& vv : versions) {
        const QJsonObject vObj = vv.toObject();
        if (vObj.value(QStringLiteral("version_type")).toString().compare(QStringLiteral("release"), Qt::CaseInsensitive) == 0) {
            if (auto picked = tryPick(vObj)) {
                return picked;
            }
        }
    }

    // Pass 2: fallback to beta/alpha if no stable release exists for this MC version
    for (const QJsonValue& vv : versions) {
        if (auto picked = tryPick(vv.toObject())) {
            return picked;
        }
    }

    return std::nullopt;
}

OptimizationPackDialog::OptimizationPackDialog(MinecraftInstance* instance, QWidget* parent) : QDialog(parent), m_instance(instance)
{
    setWindowTitle(tr("Add Optimization Mods"));
    setWindowIcon(QIcon::fromTheme(QStringLiteral("star")));
    setMinimumSize(600, 440);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(16, 16, 16, 16);
    mainLayout->setSpacing(10);

    auto* headerLayout = new QHBoxLayout();
    auto* titleLabel = new QLabel(tr("Add Optimization Mods"), this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSizeF(titleFont.pointSizeF() + 3.0);
    titleFont.setWeight(QFont::Bold);
    titleLabel->setFont(titleFont);
    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch(1);

    m_headerBadge = new QLabel(this);
    m_headerBadge->setObjectName(QStringLiteral("instanceCountPill"));
    headerLayout->addWidget(m_headerBadge);
    mainLayout->addLayout(headerLayout);

    m_statusLabel = new QLabel(tr("Checking Modrinth for compatible optimization mods..."), this);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setProperty("muted", true);
    mainLayout->addWidget(m_statusLabel);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 0);
    m_progressBar->setFixedHeight(6);
    m_progressBar->setTextVisible(false);
    mainLayout->addWidget(m_progressBar);

    m_listWidget = new QListWidget(this);
    m_listWidget->setSelectionMode(QAbstractItemView::NoSelection);
    m_listWidget->setAlternatingRowColors(true);
    m_listWidget->setSpacing(2);
    mainLayout->addWidget(m_listWidget, 1);

    auto* buttonsLayout = new QHBoxLayout();
    buttonsLayout->setSpacing(8);

    m_selectAllBtn = new QPushButton(tr("Select All"), this);
    m_selectNoneBtn = new QPushButton(tr("Select None"), this);
    m_selectAllBtn->setEnabled(false);
    m_selectNoneBtn->setEnabled(false);
    buttonsLayout->addWidget(m_selectAllBtn);
    buttonsLayout->addWidget(m_selectNoneBtn);
    buttonsLayout->addStretch(1);

    m_cancelBtn = new QPushButton(tr("Cancel"), this);
    m_installBtn = new QPushButton(tr("Install Selected"), this);
    m_installBtn->setProperty("accent", true);
    m_installBtn->setDefault(true);
    m_installBtn->setEnabled(false);
    buttonsLayout->addWidget(m_cancelBtn);
    buttonsLayout->addWidget(m_installBtn);
    mainLayout->addLayout(buttonsLayout);

    connect(m_selectAllBtn, &QPushButton::clicked, this, [this] { setAllChecked(true); });
    connect(m_selectNoneBtn, &QPushButton::clicked, this, [this] { setAllChecked(false); });
    connect(m_cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_installBtn, &QPushButton::clicked, this, &OptimizationPackDialog::installSelected);
    connect(m_listWidget, &QListWidget::itemChanged, this, [this](QListWidgetItem*) { updateInstallButton(); });

    resolveInstanceTarget();
    startFetch();
}

void OptimizationPackDialog::resolveInstanceTarget()
{
    if (!m_instance) {
        return;
    }
    auto profile = m_instance->getPackProfile();
    if (!profile) {
        return;
    }
    m_mcVersion = profile->getComponentVersion(QStringLiteral("net.minecraft"));
    if (m_mcVersion.isEmpty()) {
        std::ignore = profile->reload(Net::Mode::Offline);
        m_mcVersion = profile->getComponentVersion(QStringLiteral("net.minecraft"));
    }

    if (!profile->getComponentVersion(QStringLiteral("net.fabricmc.fabric-loader")).isEmpty()) {
        m_loader = QStringLiteral("fabric");
        m_loaderDisplay = QStringLiteral("Fabric");
    } else if (!profile->getComponentVersion(QStringLiteral("org.quiltmc.quilt-loader")).isEmpty()) {
        m_loader = QStringLiteral("quilt");
        m_loaderDisplay = QStringLiteral("Quilt");
    } else if (!profile->getComponentVersion(QStringLiteral("net.neoforged")).isEmpty()) {
        m_loader = QStringLiteral("neoforge");
        m_loaderDisplay = QStringLiteral("NeoForge");
    } else if (!profile->getComponentVersion(QStringLiteral("net.minecraftforge")).isEmpty()) {
        m_loader = QStringLiteral("forge");
        m_loaderDisplay = QStringLiteral("Forge");
    }

    if (!m_mcVersion.isEmpty() && !m_loaderDisplay.isEmpty()) {
        m_headerBadge->setText(QStringLiteral("%1 • %2").arg(m_mcVersion, m_loaderDisplay));
    } else {
        m_headerBadge->setText(m_mcVersion.isEmpty() ? tr("Unknown") : m_mcVersion);
    }
}

void OptimizationPackDialog::startFetch()
{
    const auto catalog = catalogForLoader(m_loader);
    if (m_mcVersion.isEmpty() || catalog.isEmpty()) {
        m_progressBar->setVisible(false);
        m_statusLabel->setText(tr("A supported mod loader (Fabric, Quilt, Forge, or NeoForge) is required for optimization mods."));
        return;
    }

    m_buffers.clear();
    m_buffers.reserve(static_cast<size_t>(catalog.size()));
    m_fetchJob = makeShared<NetJob>(QStringLiteral("Modrinth Optimization Lookup"), APPLICATION->network());
    m_fetchJob->setAskRetry(false);

    struct QueryEntry {
        OptimizationModCandidate base;
        QByteArray* buffer;
    };
    auto entries = std::make_shared<QList<QueryEntry>>();

    for (const auto& base : catalog) {
        const QUrl url = buildModrinthVersionsUrl(base.slug, m_mcVersion, m_loader);
        auto [req, buf] = Net::Request::makeByteArray(url, Net::Request::Option::AddAPIHeaders);
        m_buffers.emplace_back(buf);
        entries->append({ base, buf });
        std::ignore = m_fetchJob->addNetAction(req);
    }

    connect(m_fetchJob.get(), &Task::finished, this, [this, entries] {
        m_candidates.clear();
        const QString modsDir = m_instance ? m_instance->modsRoot() : QString();
        bool hasSodium = false;

        for (const auto& entry : *entries) {
            if (!entry.buffer || entry.buffer->isEmpty()) {
                continue;
            }
            if (auto parsed = parseBestVersionFromJson(entry.base, *entry.buffer)) {
                parsed->alreadyInstalled = isModAlreadyInstalledInDir(modsDir, parsed->slug);
                if (parsed->slug == QStringLiteral("sodium")) {
                    hasSodium = true;
                }
                m_candidates.append(*parsed);
            }
        }

        // Avoid offering both Sodium and Embeddium together on NeoForge
        if (hasSodium) {
            m_candidates.erase(std::remove_if(m_candidates.begin(), m_candidates.end(),
                                              [](const OptimizationModCandidate& c) { return c.slug == QStringLiteral("embeddium"); }),
                               m_candidates.end());
        }

        m_fetchJob.reset();
        m_buffers.clear();
        populateList();
    });

    m_fetchJob->start();
}

void OptimizationPackDialog::populateList()
{
    m_progressBar->setVisible(false);
    m_listWidget->blockSignals(true);
    m_listWidget->clear();

    if (m_candidates.isEmpty()) {
        m_statusLabel->setText(tr("No compatible optimization mods were found for Minecraft %1 (%2).").arg(m_mcVersion, m_loaderDisplay));
        m_listWidget->blockSignals(false);
        updateInstallButton();
        return;
    }

    m_statusLabel->setText(
        tr("Found %n compatible optimization mod(s). Select which ones to install:", "", static_cast<int>(m_candidates.size())));

    for (qsizetype i = 0; i < m_candidates.size(); ++i) {
        const auto& mod = m_candidates[i];
        QString label = QStringLiteral("%1 (%2)").arg(mod.name, mod.versionNumber);
        const QString sizeStr = formatFileSize(mod.fileSize);
        if (!sizeStr.isEmpty()) {
            label += QStringLiteral(" • %1").arg(sizeStr);
        }
        if (mod.alreadyInstalled) {
            label += QStringLiteral("  [%1]").arg(tr("Already installed"));
        }
        label += QStringLiteral("\n%1").arg(mod.description);

        auto* item = new QListWidgetItem(label, m_listWidget);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        item->setData(Qt::UserRole, static_cast<int>(i));
        item->setCheckState(mod.alreadyInstalled ? Qt::Unchecked : Qt::Checked);
        item->setToolTip(mod.fileName);
    }

    m_listWidget->blockSignals(false);
    m_selectAllBtn->setEnabled(true);
    m_selectNoneBtn->setEnabled(true);
    updateInstallButton();
}

void OptimizationPackDialog::setAllChecked(bool checked)
{
    m_listWidget->blockSignals(true);
    for (int i = 0; i < m_listWidget->count(); ++i) {
        if (auto* item = m_listWidget->item(i)) {
            item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
        }
    }
    m_listWidget->blockSignals(false);
    updateInstallButton();
}

void OptimizationPackDialog::updateInstallButton()
{
    int selected = 0;
    for (int i = 0; i < m_listWidget->count(); ++i) {
        if (auto* item = m_listWidget->item(i); item && item->checkState() == Qt::Checked) {
            ++selected;
        }
    }
    m_installBtn->setEnabled(!m_installing && selected > 0);
    m_installBtn->setText(selected > 0 ? tr("Install Selected (%1)").arg(selected) : tr("Install Selected"));
}

void OptimizationPackDialog::installSelected()
{
    if (m_installing || !m_instance) {
        return;
    }

    QList<OptimizationModCandidate> toInstall;
    for (int i = 0; i < m_listWidget->count(); ++i) {
        auto* item = m_listWidget->item(i);
        if (!item || item->checkState() != Qt::Checked) {
            continue;
        }
        const int idx = item->data(Qt::UserRole).toInt();
        if (idx >= 0 && idx < m_candidates.size()) {
            toInstall.append(m_candidates[idx]);
        }
    }
    if (toInstall.isEmpty()) {
        return;
    }

    m_installing = true;
    m_installBtn->setEnabled(false);
    m_selectAllBtn->setEnabled(false);
    m_selectNoneBtn->setEnabled(false);
    m_cancelBtn->setEnabled(false);

    const QString modsRoot = m_instance->modsRoot();
    if (!QDir().mkpath(modsRoot)) {
        CustomMessageBox::selectable(this, tr("Error"), tr("Could not create the mods directory."), QMessageBox::Critical)->exec();
        m_installing = false;
        m_cancelBtn->setEnabled(true);
        m_selectAllBtn->setEnabled(true);
        m_selectNoneBtn->setEnabled(true);
        updateInstallButton();
        return;
    }

    auto dlJob = makeShared<NetJob>(tr("Installing Optimization Mods"), APPLICATION->network());
    for (const auto& mod : toInstall) {
        if (!isSafeModFilename(mod.fileName)) {
            continue;
        }
        const QString destPath = QDir(modsRoot).filePath(mod.fileName);
        auto req = Net::Request::makeFile(mod.downloadUrl, destPath, Net::Request::Option::AddAPIHeaders);
        if (!mod.sha512.isEmpty()) {
            req->addValidator(new Net::ChecksumValidator(QCryptographicHash::Sha512, mod.sha512));
        } else if (!mod.sha1.isEmpty()) {
            req->addValidator(new Net::ChecksumValidator(QCryptographicHash::Sha1, mod.sha1));
        }
        std::ignore = dlJob->addNetAction(req);
    }

    ProgressDialog progress(this);
    const auto status = progress.execWithTask(dlJob.get());
    m_installing = false;
    m_cancelBtn->setEnabled(true);
    m_selectAllBtn->setEnabled(true);
    m_selectNoneBtn->setEnabled(true);

    if (status == QDialog::Accepted && dlJob->wasSuccessful()) {
        m_installedCount = static_cast<int>(toInstall.size());
        if (auto* modList = m_instance->loaderModList()) {
            modList->update();
        }
        accept();
        return;
    }

    if (!dlJob->failReason().isEmpty()) {
        CustomMessageBox::selectable(this, tr("Error"), dlJob->failReason(), QMessageBox::Warning)->exec();
    }
    updateInstallButton();
}

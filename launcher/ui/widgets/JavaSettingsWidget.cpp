// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (c) 2022 Jamie Mansfield <jmansfield@cadixdev.org>
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (C) 2024 TheKodeToad <TheKodeToad@proton.me>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "JavaSettingsWidget.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSlider>
#include <QStyleOptionSlider>
#include <algorithm>
#include "Application.h"
#include "BaseVersionList.h"
#include "BuildConfig.h"
#include "FileSystem.h"
#include "HardwareInfo.h"
#include "JavaCommon.h"
#include "Json.h"
#include "java/JavaInstallList.h"
#include "java/JavaUtils.h"
#include "minecraft/MinecraftInstance.h"
#include "settings/Setting.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/VersionSelectDialog.h"
#include "ui/java/InstallJavaDialog.h"

#include "ui_JavaSettingsWidget.h"

class RamZoneSlider final : public QSlider {
   public:
    RamZoneSlider(uint64_t totalRamMiB, uint64_t safeMaxMiB, QWidget* parent = nullptr)
        : QSlider(Qt::Horizontal, parent), m_totalRamMiB(totalRamMiB), m_safeMaxMiB(safeMaxMiB)
    {
        setFixedHeight(26);
        setCursor(Qt::PointingHandCursor);
    }

   protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const int trackH = 8;
        const int marginX = 9;
        const int trackW = qMax(10, width() - marginX * 2);
        const int trackY = height() / 2 - trackH / 2;
        const QRectF trackRect(marginX, trackY, trackW, trackH);

        const int minV = minimum();
        const int maxV = qMax(minV + 1, maximum());
        auto toX = [&](double v) {
            const double ratio = std::clamp((v - minV) / static_cast<double>(maxV - minV), 0.0, 1.0);
            return marginX + ratio * trackW;
        };

        QPainterPath trackClip;
        trackClip.addRoundedRect(trackRect, trackH / 2.0, trackH / 2.0);
        p.save();
        p.setClipPath(trackClip);

        const double safeX = toX(static_cast<double>(m_safeMaxMiB));
        const double warnEndX = (m_totalRamMiB > 0) ? toX(static_cast<double>(m_totalRamMiB) * 0.90) : (marginX + trackW);

        // Background safety zones: Safe (emerald), Caution (amber), Danger (red)
        p.fillRect(QRectF(marginX, trackY, qMax(0.0, safeX - marginX), trackH), QColor(27, 217, 106, 78));
        if (warnEndX > safeX) {
            p.fillRect(QRectF(safeX, trackY, warnEndX - safeX, trackH), QColor(245, 158, 11, 90));
        }
        if (marginX + trackW > warnEndX) {
            p.fillRect(QRectF(warnEndX, trackY, (marginX + trackW) - warnEndX, trackH), QColor(239, 68, 68, 105));
        }

        // Active value fill
        const double valX = toX(static_cast<double>(value()));
        QColor activeColor(0x1B, 0xD9, 0x6A);
        if (m_totalRamMiB > 0 && static_cast<uint64_t>(value()) >= m_totalRamMiB) {
            activeColor = QColor(0xEF, 0x44, 0x44);
        } else if (m_totalRamMiB > 0 && static_cast<uint64_t>(value()) > m_safeMaxMiB) {
            activeColor = QColor(0xF5, 0x9E, 0x0B);
        }
        p.fillRect(QRectF(marginX, trackY, qMax(0.0, valX - marginX), trackH), activeColor);
        p.restore();

        // Subtle track border
        p.setPen(QPen(palette().color(QPalette::Mid), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(trackRect, trackH / 2.0, trackH / 2.0);

        // Circular handle
        const bool isLight = palette().color(QPalette::Window).lightness() > 128;
        p.setPen(QPen(isLight ? QColor(0xFF, 0xFF, 0xFF) : QColor(0x0D, 0x11, 0x16), 2.0));
        p.setBrush(activeColor);
        p.drawEllipse(QPointF(valX, height() / 2.0), 8.0, 8.0);
    }

   private:
    uint64_t m_totalRamMiB = 0;
    uint64_t m_safeMaxMiB = 4096;
};

QString JavaSettingsWidget::jvmPresetFlags(const QString& presetId)
{
    if (presetId == QStringLiteral("aikar")) {
        return QStringLiteral(
            "-XX:+UseG1GC -XX:+ParallelRefProcEnabled -XX:MaxGCPauseMillis=200 -XX:+UnlockExperimentalVMOptions "
            "-XX:+DisableExplicitGC -XX:+AlwaysPreTouch -XX:G1NewSizePercent=30 -XX:G1MaxNewSizePercent=40 "
            "-XX:G1HeapRegionSize=8M -XX:G1ReservePercent=20 -XX:G1HeapWastePercent=5 -XX:G1MixedGCCountTarget=4 "
            "-XX:InitiatingHeapOccupancyPercent=15 -XX:G1MixedGCLiveThresholdPercent=90 -XX:G1RSetUpdatingPauseTimePercent=5 "
            "-XX:SurvivorRatio=32 -XX:+PerfDisableSharedMem -XX:MaxTenuringThreshold=1");
    }
    if (presetId == QStringLiteral("zgc")) {
        return QStringLiteral("-XX:+UseZGC -XX:+ZGenerational");
    }
    if (presetId == QStringLiteral("shenandoah")) {
        return QStringLiteral("-XX:+UseShenandoahGC -XX:+AlwaysPreTouch");
    }
    return {};
}

QString JavaSettingsWidget::detectJvmPreset(const QString& args)
{
    const QString normalized = args.simplified();
    if (normalized.isEmpty()) {
        return QStringLiteral("default");
    }
    for (const QString& preset : { QStringLiteral("aikar"), QStringLiteral("zgc"), QStringLiteral("shenandoah") }) {
        if (normalized == jvmPresetFlags(preset).simplified()) {
            return preset;
        }
    }
    return QStringLiteral("custom");
}

uint64_t JavaSettingsWidget::computeSafeMaxRamMiB(uint64_t totalRamMiB)
{
    if (totalRamMiB == 0) {
        return 4096;
    }
    const uint64_t cap75 = (totalRamMiB * 75) / 100;
    const uint64_t leave2G = (totalRamMiB > 2048) ? (totalRamMiB - 2048) : (totalRamMiB / 2);
    return std::min(cap75, leave2G);
}

JavaSettingsWidget::RamSafetyLevel JavaSettingsWidget::evaluateRamSafety(uint64_t allocatedMiB, uint64_t totalRamMiB)
{
    if (totalRamMiB == 0) {
        return RamSafetyLevel::Safe;
    }
    if (allocatedMiB >= totalRamMiB) {
        return RamSafetyLevel::Danger;
    }
    if (allocatedMiB > computeSafeMaxRamMiB(totalRamMiB)) {
        return RamSafetyLevel::Warning;
    }
    return RamSafetyLevel::Safe;
}

JavaSettingsWidget::JavaSettingsWidget(MinecraftInstance* instance, QWidget* parent)
    : QWidget(parent), m_instance(instance), m_ui(new Ui::JavaSettingsWidget)
{
    m_ui->setupUi(this);

    if (m_instance == nullptr) {
        m_ui->javaDownloadBtn->hide();
        if (BuildConfig.JAVA_DOWNLOADER_ENABLED) {
            connect(m_ui->autodetectJavaCheckBox, &QCheckBox::checkStateChanged, this, [this](bool state) {
                m_ui->autodownloadJavaCheckBox->setEnabled(state);
                if (!state) {
                    m_ui->autodownloadJavaCheckBox->setChecked(false);
                }
            });
        } else {
            m_ui->autodownloadJavaCheckBox->hide();
        }
        connect(m_ui->autodetectJavaCheckBox, &QCheckBox::checkStateChanged, this,
                [this](bool state) { m_ui->pinnedJavaGroupBox->setEnabled(state); });
        setupPinnedJavaRows();
    } else {
        m_ui->javaDownloadBtn->setVisible(BuildConfig.JAVA_DOWNLOADER_ENABLED);
        m_ui->skipWizardCheckBox->hide();
        m_ui->autodetectJavaCheckBox->hide();
        m_ui->autodownloadJavaCheckBox->hide();
        m_ui->pinnedJavaGroupBox->hide();

        m_ui->javaInstallationGroupBox->setCheckable(true);
        m_ui->memoryGroupBox->setCheckable(true);
        m_ui->javaArgumentsGroupBox->setCheckable(true);

        SettingsObject* settings = m_instance->settings();

        connect(settings->getSetting("OverrideJavaLocation").get(), &Setting::SettingChanged, m_ui->javaInstallationGroupBox,
                [this, settings] { m_ui->javaInstallationGroupBox->setChecked(settings->get("OverrideJavaLocation").toBool()); });
        connect(settings->getSetting("JavaPath").get(), &Setting::SettingChanged, m_ui->javaInstallationGroupBox,
                [this, settings] { m_ui->javaPathTextBox->setText(settings->get("JavaPath").toString()); });

        connect(m_ui->javaDownloadBtn, &QPushButton::clicked, this, [this] {
            auto* javaDialog = new Java::InstallDialog({}, m_instance, this);
            javaDialog->exec();
        });
        connect(m_ui->javaPathTextBox, &QLineEdit::textChanged, this, [this](const QString& newValue) {
            if (m_instance->settings()->get("JavaPath").toString() != newValue) {
                m_instance->settings()->set("AutomaticJava", false);
            }
        });
    }

    connect(m_ui->javaTestBtn, &QPushButton::clicked, this, &JavaSettingsWidget::onJavaTest);
    connect(m_ui->javaDetectBtn, &QPushButton::clicked, this, &JavaSettingsWidget::onJavaAutodetect);
    connect(m_ui->javaBrowseBtn, &QPushButton::clicked, this, &JavaSettingsWidget::onJavaBrowse);

    connect(m_ui->maxMemSpinBox, &QSpinBox::valueChanged, this, &JavaSettingsWidget::updateThresholds);
    connect(m_ui->minMemSpinBox, &QSpinBox::valueChanged, this, &JavaSettingsWidget::updateThresholds);

    m_ui->labelSystemRamInfo->setProperty("muted", true);
    m_ui->labelJvmPresetDesc->setProperty("muted", true);

    m_ui->jvmPresetComboBox->addItem(tr("Standard (Default)"), QStringLiteral("default"));
    m_ui->jvmPresetComboBox->addItem(tr("Aikar's Flags"), QStringLiteral("aikar"));
    m_ui->jvmPresetComboBox->addItem(tr("Generational ZGC (Java 21+)"), QStringLiteral("zgc"));
    m_ui->jvmPresetComboBox->addItem(tr("Shenandoah GC"), QStringLiteral("shenandoah"));
    m_ui->jvmPresetComboBox->addItem(tr("Custom"), QStringLiteral("custom"));
    connect(m_ui->jvmPresetComboBox, &QComboBox::currentIndexChanged, this, &JavaSettingsWidget::onJvmPresetChanged);
    connect(m_ui->jvmArgsTextBox, &QPlainTextEdit::textChanged, this, &JavaSettingsWidget::onJvmArgsManuallyEdited);

    setupSmartRamSlider();
    loadSettings();
    updateThresholds();
}

JavaSettingsWidget::~JavaSettingsWidget()
{
    delete m_ui;
}

void JavaSettingsWidget::setupPinnedJavaRows()
{
    auto* layout = m_ui->pinnedJavaGridLayout;
    layout->setColumnStretch(1, 1);

    int row = 0;
    for (int major : JavaUtils::pinnableMajors) {
        auto* label = new QLabel(tr("Java %1:").arg(major), m_ui->pinnedJavaGroupBox);
        auto* edit = new QLineEdit(m_ui->pinnedJavaGroupBox);
        edit->setToolTip(tr("Path to the Java %1 executable to use for instances that require it. "
                            "Leave empty to use the automatically detected one.")
                             .arg(major));
        label->setBuddy(edit);

        auto* browseBtn = new QPushButton(tr("Browse"), m_ui->pinnedJavaGroupBox);
        browseBtn->setToolTip(tr("Pick the Java %1 executable from the file system.").arg(major));
        connect(browseBtn, &QPushButton::clicked, this, [this, major] { onJavaBrowseMajor(major); });

        auto* detectBtn = new QPushButton(tr("Detect"), m_ui->pinnedJavaGroupBox);
        detectBtn->setToolTip(tr("Pick a detected Java %1 installation.").arg(major));
        connect(detectBtn, &QPushButton::clicked, this, [this, major] { onJavaDetectMajor(major); });

        layout->addWidget(label, row, 0);
        layout->addWidget(edit, row, 1);
        layout->addWidget(browseBtn, row, 2);
        layout->addWidget(detectBtn, row, 3);
        m_pinnedJavaEdits.insert(major, edit);
        row++;
    }
}

void JavaSettingsWidget::warnAboutUnresolvablePinnedPaths() const
{
    QStringList bad;
    for (auto [major, edit] : m_pinnedJavaEdits.asKeyValueRange()) {
        auto path = edit->text().trimmed();
        if (!path.isEmpty() && FS::ResolveExecutable(path).isNull()) {
            bad.append(tr("Java %1: %2").arg(major).arg(path));
        }
    }
    if (bad.isEmpty()) {
        return;
    }
    CustomMessageBox::selectable(m_ui->pinnedJavaGroupBox, tr("Pinned Java Installations"),
                                 tr("The following pinned Java paths could not be found on your system. They were saved anyway, "
                                    "but instances needing those versions will fall back to the usual detection.\n\n%1")
                                     .arg(bad.join('\n')),
                                 QMessageBox::Warning, QMessageBox::Ok, QMessageBox::Ok)
        ->exec();
}

void JavaSettingsWidget::setupSmartRamSlider()
{
    const uint64_t sysMiB = HardwareInfo::totalRamMiB();
    const uint64_t safeMaxMiB = computeSafeMaxRamMiB(sysMiB);
    const int sliderMax = qMax<int>(4096, static_cast<int>(std::min<uint64_t>(sysMiB > 0 ? sysMiB : 16384, 65536)));

    m_ramSlider = new RamZoneSlider(sysMiB, safeMaxMiB, m_ui->memoryGroupBox);
    m_ramSlider->setMinimum(512);
    m_ramSlider->setMaximum(sliderMax);
    m_ramSlider->setSingleStep(128);
    m_ramSlider->setPageStep(512);

    connect(m_ramSlider, &QSlider::valueChanged, this, [this](int val) {
        const int snapped = qBound(512, ((val + 64) / 128) * 128, m_ramSlider->maximum());
        if (m_ui->maxMemSpinBox->value() != snapped) {
            m_ui->maxMemSpinBox->setValue(snapped);
        }
    });

    m_ui->ramSliderContainer->addWidget(m_ramSlider);

    auto* captionsLayout = new QHBoxLayout();
    auto* minLbl = new QLabel(QStringLiteral("0.5 GB"), m_ui->memoryGroupBox);
    auto* safeLbl = new QLabel(tr("Safe ≤ %1 GB").arg(static_cast<double>(safeMaxMiB) / 1024.0, 0, 'f', 1), m_ui->memoryGroupBox);
    auto* maxLbl = new QLabel(QStringLiteral("%1 GB").arg(static_cast<double>(sliderMax) / 1024.0, 0, 'f', 1), m_ui->memoryGroupBox);
    minLbl->setProperty("muted", true);
    safeLbl->setProperty("muted", true);
    maxLbl->setProperty("muted", true);
    captionsLayout->addWidget(minLbl);
    captionsLayout->addStretch(1);
    captionsLayout->addWidget(safeLbl);
    captionsLayout->addStretch(1);
    captionsLayout->addWidget(maxLbl);
    m_ui->ramSliderContainer->addLayout(captionsLayout);

    if (sysMiB > 0) {
        m_ui->labelSystemRamInfo->setText(tr("System RAM: %1 GB • Recommended safe maximum: %2 GB (keeps 2 GB+ and ≥25% for OS)")
                                              .arg(static_cast<double>(sysMiB) / 1024.0, 0, 'f', 1)
                                              .arg(static_cast<double>(safeMaxMiB) / 1024.0, 0, 'f', 1));
    } else {
        m_ui->labelSystemRamInfo->setText(tr("Could not detect total system RAM."));
    }
}

void JavaSettingsWidget::onJvmPresetChanged(int index)
{
    if (m_updatingJvmPreset || index < 0) {
        return;
    }
    const QString presetId = m_ui->jvmPresetComboBox->itemData(index).toString();
    if (presetId != QStringLiteral("custom")) {
        m_updatingJvmPreset = true;
        m_ui->jvmArgsTextBox->setPlainText(jvmPresetFlags(presetId));
        m_updatingJvmPreset = false;
    }
    updateJvmPresetDescription(presetId);
}

void JavaSettingsWidget::onJvmArgsManuallyEdited()
{
    if (m_updatingJvmPreset) {
        return;
    }
    const QString detected = detectJvmPreset(m_ui->jvmArgsTextBox->toPlainText());
    const int idx = m_ui->jvmPresetComboBox->findData(detected);
    if (idx >= 0 && m_ui->jvmPresetComboBox->currentIndex() != idx) {
        m_updatingJvmPreset = true;
        m_ui->jvmPresetComboBox->setCurrentIndex(idx);
        m_updatingJvmPreset = false;
    }
    updateJvmPresetDescription(detected);
}

void JavaSettingsWidget::updateJvmPresetDescription(const QString& presetId)
{
    if (presetId == QStringLiteral("aikar")) {
        m_ui->labelJvmPresetDesc->setText(
            tr("Tuned G1GC flags that reduce lag spikes on heavily modded instances (works best with 4–12 GB RAM)."));
    } else if (presetId == QStringLiteral("zgc")) {
        m_ui->labelJvmPresetDesc->setText(
            tr("Ultra-low-latency Generational ZGC garbage collector. Requires Java 21 or newer and works great with 8 GB+ RAM."));
    } else if (presetId == QStringLiteral("shenandoah")) {
        m_ui->labelJvmPresetDesc->setText(
            tr("Low-pause concurrent collector for smooth frame times. Supported on builds that include Shenandoah (e.g., Temurin/Azul)."));
    } else if (presetId == QStringLiteral("custom")) {
        m_ui->labelJvmPresetDesc->setText(tr("Using your custom JVM arguments."));
    } else {
        m_ui->labelJvmPresetDesc->setText(tr("Clean default Java settings recommended for vanilla and lightweight instances."));
    }
}

void JavaSettingsWidget::loadSettings()
{
    SettingsObject* settings = nullptr;

    if (m_instance != nullptr) {
        settings = m_instance->settings();
    } else {
        settings = APPLICATION->settings();
    }

    // Java Settings
    m_ui->javaInstallationGroupBox->setChecked(settings->get("OverrideJavaLocation").toBool());
    m_ui->javaPathTextBox->setText(settings->get("JavaPath").toString());

    m_ui->skipCompatibilityCheckBox->setChecked(settings->get("IgnoreJavaCompatibility").toBool());

    m_ui->javaArgumentsGroupBox->setChecked(m_instance == nullptr || settings->get("OverrideJavaArgs").toBool());
    m_ui->jvmArgsTextBox->setPlainText(settings->get("JvmArgs").toString());

    if (m_instance == nullptr) {
        m_ui->skipWizardCheckBox->setChecked(settings->get("IgnoreJavaWizard").toBool());
        m_ui->autodetectJavaCheckBox->setChecked(settings->get("AutomaticJavaSwitch").toBool());
        m_ui->autodownloadJavaCheckBox->setEnabled(m_ui->autodetectJavaCheckBox->isChecked());
        m_ui->autodownloadJavaCheckBox->setChecked(settings->get("AutomaticJavaDownload").toBool());

        const auto pinned = Json::toMap(settings->get("PinnedJavaPaths").toString());
        for (auto [major, edit] : m_pinnedJavaEdits.asKeyValueRange()) {
            edit->setText(pinned.value(QString::number(major)).toString());
        }
        m_ui->pinnedJavaGroupBox->setEnabled(settings->get("AutomaticJavaSwitch").toBool());
    }

    // Memory
    m_ui->memoryGroupBox->setChecked(m_instance == nullptr || settings->get("OverrideMemory").toBool());
    int min = settings->get("MinMemAlloc").toInt();
    int max = settings->get("MaxMemAlloc").toInt();
    if (min < max) {
        m_ui->minMemSpinBox->setValue(min);
        m_ui->maxMemSpinBox->setValue(max);
    } else {
        m_ui->minMemSpinBox->setValue(max);
        m_ui->maxMemSpinBox->setValue(min);
    }
    m_ui->permGenSpinBox->setValue(settings->get("PermGen").toInt());
    m_ui->lowMemWarningCheckBox->setChecked(settings->get("LowMemWarning").toBool());

    // Java arguments
    m_ui->javaArgumentsGroupBox->setChecked(m_instance == nullptr || settings->get("OverrideJavaArgs").toBool());
    m_updatingJvmPreset = true;
    const QString jvmArgs = settings->get("JvmArgs").toString();
    m_ui->jvmArgsTextBox->setPlainText(jvmArgs);
    const QString detected = detectJvmPreset(jvmArgs);
    const int presetIdx = m_ui->jvmPresetComboBox->findData(detected);
    if (presetIdx >= 0) {
        m_ui->jvmPresetComboBox->setCurrentIndex(presetIdx);
    }
    m_updatingJvmPreset = false;
    updateJvmPresetDescription(detected);
}

void JavaSettingsWidget::saveSettings()
{
    SettingsObject* settings = nullptr;

    if (m_instance != nullptr) {
        settings = m_instance->settings();
    } else {
        settings = APPLICATION->settings();
    }

    // Java Install Settings
    bool javaInstall = m_instance == nullptr || m_ui->javaInstallationGroupBox->isChecked();

    if (m_instance != nullptr) {
        settings->set("OverrideJavaLocation", javaInstall);
    }

    if (javaInstall) {
        settings->set("JavaPath", m_ui->javaPathTextBox->text());
        settings->set("IgnoreJavaCompatibility", m_ui->skipCompatibilityCheckBox->isChecked());
    } else {
        settings->reset("JavaPath");
        settings->reset("IgnoreJavaCompatibility");
    }

    if (m_instance == nullptr) {
        settings->set("IgnoreJavaWizard", m_ui->skipWizardCheckBox->isChecked());
        settings->set("AutomaticJavaSwitch", m_ui->autodetectJavaCheckBox->isChecked());
        settings->set("AutomaticJavaDownload", m_ui->autodownloadJavaCheckBox->isChecked());

        QVariantMap pinned;
        for (auto [major, edit] : m_pinnedJavaEdits.asKeyValueRange()) {
            if (auto path = edit->text().trimmed(); !path.isEmpty()) {
                pinned.insert(QString::number(major), path);
            }
        }
        settings->set("PinnedJavaPaths", Json::fromMap(pinned));
        warnAboutUnresolvablePinnedPaths();
    }

    // Memory
    bool memory = m_instance == nullptr || m_ui->memoryGroupBox->isChecked();

    if (m_instance != nullptr) {
        settings->set("OverrideMemory", memory);
    }

    if (memory) {
        int min = m_ui->minMemSpinBox->value();
        int max = m_ui->maxMemSpinBox->value();
        if (min < max) {
            settings->set("MinMemAlloc", min);
            settings->set("MaxMemAlloc", max);
        } else {
            settings->set("MinMemAlloc", max);
            settings->set("MaxMemAlloc", min);
        }
        settings->set("PermGen", m_ui->permGenSpinBox->value());
        settings->set("LowMemWarning", m_ui->lowMemWarningCheckBox->isChecked());
    } else {
        settings->reset("MinMemAlloc");
        settings->reset("MaxMemAlloc");
        settings->reset("PermGen");
        settings->reset("LowMemWarning");
    }

    // Java arguments
    bool javaArgs = m_instance == nullptr || m_ui->javaArgumentsGroupBox->isChecked();

    if (m_instance != nullptr) {
        settings->set("OverrideJavaArgs", javaArgs);
    }

    if (javaArgs) {
        settings->set("JvmArgs", m_ui->jvmArgsTextBox->toPlainText().replace("\n", " "));
    } else {
        settings->reset("JvmArgs");
    }
}

void JavaSettingsWidget::onJavaBrowse()
{
    QString rawPath = QFileDialog::getOpenFileName(this, tr("Find Java executable"));

    // do not allow current dir - it's dirty. Do not allow dirs that don't exist
    if (rawPath.isEmpty()) {
        return;
    }

    QString cookedPath = FS::NormalizePath(rawPath);
    QFileInfo javaInfo(cookedPath);
    if (!javaInfo.exists() || !javaInfo.isExecutable()) {
        return;
    }
    m_ui->javaPathTextBox->setText(cookedPath);
}

void JavaSettingsWidget::onJavaBrowseMajor(int major)
{
    auto* edit = m_pinnedJavaEdits.value(major);
    if (!edit) {
        return;
    }

    QString rawPath = QFileDialog::getOpenFileName(this, tr("Find Java %1 executable").arg(major), edit->text());
    if (rawPath.isEmpty()) {
        return;
    }

    QString cookedPath = FS::NormalizePath(rawPath);
    QFileInfo javaInfo(cookedPath);
    if (!javaInfo.exists() || !javaInfo.isExecutable()) {
        return;
    }
    edit->setText(cookedPath);
}

void JavaSettingsWidget::onJavaDetectMajor(int major)
{
    auto* edit = m_pinnedJavaEdits.value(major);
    if (!edit) {
        return;
    }
    if (JavaUtils::getJavaCheckPath().isEmpty()) {
        JavaCommon::javaCheckNotFound(this);
        return;
    }

    VersionSelectDialog versionDialog(APPLICATION->javalist(), tr("Select a Java %1 installation").arg(major), this, true);
    versionDialog.setResizeOn(2);
    versionDialog.setEmptyString(tr("No Java %1 installations were detected on this system.").arg(major));
    // every remaining entry is a Java %1 install, so nothing can mismatch the row
    versionDialog.setExactFilter(BaseVersionList::JavaMajorRole, QString::number(major));
    versionDialog.exec();

    if (versionDialog.result() != QDialog::Accepted || !versionDialog.selectedVersion()) {
        return;
    }
    auto java = std::dynamic_pointer_cast<JavaInstall>(versionDialog.selectedVersion());
    if (java) {
        edit->setText(java->path);
    }
}

void JavaSettingsWidget::onJavaTest()
{
    if (m_checker != nullptr) {
        return;
    }

    QString jvmArgs;

    if (m_instance == nullptr || m_ui->javaArgumentsGroupBox->isChecked()) {
        jvmArgs = m_ui->jvmArgsTextBox->toPlainText().replace("\n", " ");
    } else {
        jvmArgs = APPLICATION->settings()->get("JvmArgs").toString();
    }

    m_checker.reset(new JavaCommon::TestCheck(this, m_ui->javaPathTextBox->text(), jvmArgs, m_ui->minMemSpinBox->value(),
                                              m_ui->maxMemSpinBox->value(), m_ui->permGenSpinBox->value()));
    connect(m_checker.get(), &JavaCommon::TestCheck::finished, this, [this] { m_checker.reset(); });
    m_checker->run();
}

void JavaSettingsWidget::onJavaAutodetect()
{
    if (JavaUtils::getJavaCheckPath().isEmpty()) {
        JavaCommon::javaCheckNotFound(this);
        return;
    }

    VersionSelectDialog versionDialog(APPLICATION->javalist(), tr("Select a Java version"), this, true);
    versionDialog.setResizeOn(2);
    versionDialog.exec();

    if (versionDialog.result() == QDialog::Accepted && versionDialog.selectedVersion()) {
        JavaInstallPtr java = std::dynamic_pointer_cast<JavaInstall>(versionDialog.selectedVersion());
        m_ui->javaPathTextBox->setText(java->path);

        if (!java->is_64bit && m_ui->maxMemSpinBox->value() > 2048) {
            CustomMessageBox::selectable(this, tr("Confirm Selection"),
                                         tr("You selected a 32-bit version of Java.\n"
                                            "This installation does not support more than 2048MiB of RAM.\n"
                                            "Please make sure that the maximum memory value is lower."),
                                         QMessageBox::Warning, QMessageBox::Ok, QMessageBox::Ok)
                ->exec();
        }
    }
}
void JavaSettingsWidget::updateThresholds()
{
    const uint64_t sysMiB = HardwareInfo::totalRamMiB();
    const unsigned int maxMem = m_ui->maxMemSpinBox->value();
    const unsigned int minMem = m_ui->minMemSpinBox->value();

    if (m_ramSlider) {
        const int clamped = qBound(m_ramSlider->minimum(), static_cast<int>(maxMem), m_ramSlider->maximum());
        if (m_ramSlider->value() != clamped) {
            m_ramSlider->blockSignals(true);
            m_ramSlider->setValue(clamped);
            m_ramSlider->blockSignals(false);
        }
        m_ramSlider->update();
    }

    const QString warningColour(QStringLiteral("<span style='color:#f5c211'>%1</span>"));
    const RamSafetyLevel safety = evaluateRamSafety(maxMem, sysMiB);

    if (safety == RamSafetyLevel::Danger) {
        m_ui->labelMaxMemNotice->setText(
            QString("<span style='color:#ef4444'>%1</span>").arg(tr("Your maximum memory allocation exceeds your system memory capacity.")));
        m_ui->labelMaxMemNotice->show();
    } else if (maxMem < minMem) {
        m_ui->labelMaxMemNotice->setText(warningColour.arg(tr("Your maximum memory allocation is below the minimum memory allocation.")));
        m_ui->labelMaxMemNotice->show();
    } else if (safety == RamSafetyLevel::Warning) {
        m_ui->labelMaxMemNotice->setText(
            warningColour.arg(tr("Warning: Allocating more than 75% of system RAM or leaving less than 2 GB for your OS may cause "
                                 "stuttering or crashes.")));
        m_ui->labelMaxMemNotice->show();
    } else {
        m_ui->labelMaxMemNotice->hide();
    }
}

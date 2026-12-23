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

#include "YggdrasilLoginDialog.h"

#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

#include "minecraft/auth/steps/YggdrasilStep.h"
#include "security/SpectralisDefender.h"

namespace {
const QString kElyByUrl = QStringLiteral("https://authserver.ely.by/api/authlib-injector");
}

MinecraftAccountPtr YggdrasilLoginDialog::newAccount(QWidget* parent, const QString& initialServerUrl)
{
    YggdrasilLoginDialog dlg(initialServerUrl, parent);
    if (dlg.exec() == QDialog::Accepted) {
        return dlg.m_account;
    }
    return nullptr;
}

YggdrasilLoginDialog::YggdrasilLoginDialog(const QString& initialServerUrl, QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Sign in with Ely.by / Yggdrasil"));
    setMinimumWidth(450);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(18, 18, 18, 18);
    mainLayout->setSpacing(12);

    auto* subtitle = new QLabel(
        tr("Sign in with your Ely.by account or any HTTPS authlib-injector / Yggdrasil server. "
           "Your password is used only to obtain a session token and is never saved."),
        this);
    subtitle->setWordWrap(true);
    subtitle->setProperty("muted", true);
    mainLayout->addWidget(subtitle);

    auto* form = new QFormLayout();
    form->setSpacing(10);

    m_serverPresetCombo = new QComboBox(this);
    m_serverPresetCombo->addItem(tr("Ely.by (Recommended)"), kElyByUrl);
    m_serverPresetCombo->addItem(tr("Custom Yggdrasil Server (HTTPS)"), QString());
    form->addRow(tr("Server:"), m_serverPresetCombo);

    m_customUrlLabel = new QLabel(tr("Server URL:"), this);
    m_customUrlEdit = new QLineEdit(this);
    m_customUrlEdit->setPlaceholderText(QStringLiteral("https://auth.example.com/api/yggdrasil"));
    form->addRow(m_customUrlLabel, m_customUrlEdit);

    m_defenderBanner = new QLabel(this);
    m_defenderBanner->setObjectName(QStringLiteral("defenderWarningBanner"));
    m_defenderBanner->setWordWrap(true);
    m_defenderBanner->setVisible(false);
    mainLayout->addLayout(form);
    mainLayout->addWidget(m_defenderBanner);

    auto* credForm = new QFormLayout();
    credForm->setSpacing(10);

    m_usernameEdit = new QLineEdit(this);
    m_usernameEdit->setPlaceholderText(tr("Username or Email"));
    credForm->addRow(tr("Login:"), m_usernameEdit);

    m_passwordEdit = new QLineEdit(this);
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_passwordEdit->setPlaceholderText(tr("Password"));
    credForm->addRow(tr("Password:"), m_passwordEdit);

    m_totpLabel = new QLabel(tr("2FA Code (optional):"), this);
    m_totpEdit = new QLineEdit(this);
    m_totpEdit->setPlaceholderText(tr("6-digit code if 2FA is enabled on Ely.by"));
    m_totpEdit->setMaxLength(12);
    credForm->addRow(m_totpLabel, m_totpEdit);

    mainLayout->addLayout(credForm);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setVisible(false);
    mainLayout->addWidget(m_statusLabel);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 0);
    m_progressBar->setMaximumHeight(6);
    m_progressBar->setTextVisible(false);
    m_progressBar->setVisible(false);
    mainLayout->addWidget(m_progressBar);

    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch(1);

    m_cancelBtn = new QPushButton(tr("Cancel"), this);
    connect(m_cancelBtn, &QPushButton::clicked, this, [this]() {
        if (m_authTask) {
            m_authTask->abort();
        }
        reject();
    });
    btnRow->addWidget(m_cancelBtn);

    m_loginBtn = new QPushButton(tr("Sign in"), this);
    m_loginBtn->setProperty("accent", true);
    m_loginBtn->setDefault(true);
    m_loginBtn->setEnabled(false);
    connect(m_loginBtn, &QPushButton::clicked, this, &YggdrasilLoginDialog::startLogin);
    btnRow->addWidget(m_loginBtn);

    mainLayout->addLayout(btnRow);

    if (!initialServerUrl.isEmpty() && YggdrasilStep::normalizeServerUrl(initialServerUrl) != kElyByUrl) {
        m_serverPresetCombo->setCurrentIndex(1);
        m_customUrlEdit->setText(initialServerUrl);
    }

    connect(m_serverPresetCombo, &QComboBox::currentIndexChanged, this, &YggdrasilLoginDialog::updateServerUi);
    connect(m_customUrlEdit, &QLineEdit::textChanged, this, [this]() {
        updateDefenderBanner();
        updateLoginButtonState();
    });
    connect(m_usernameEdit, &QLineEdit::textChanged, this, &YggdrasilLoginDialog::updateLoginButtonState);
    connect(m_passwordEdit, &QLineEdit::textChanged, this, &YggdrasilLoginDialog::updateLoginButtonState);

    updateServerUi();
    updateLoginButtonState();
}

void YggdrasilLoginDialog::updateServerUi()
{
    const bool isCustom = m_serverPresetCombo->currentData().toString().isEmpty();
    m_customUrlLabel->setVisible(isCustom);
    m_customUrlEdit->setVisible(isCustom);
    m_totpLabel->setVisible(!isCustom);
    m_totpEdit->setVisible(!isCustom);
    updateDefenderBanner();
    updateLoginButtonState();
}

void YggdrasilLoginDialog::updateDefenderBanner()
{
    if (!m_defenderBanner) {
        return;
    }
    const bool isCustom = m_serverPresetCombo->currentData().toString().isEmpty();
    if (!isCustom || !SpectralisDefender::instance().isEnabled()) {
        m_defenderBanner->setVisible(false);
        return;
    }

    const QString raw = m_customUrlEdit->text().trimmed();
    if (raw.isEmpty()) {
        m_defenderBanner->setVisible(false);
        return;
    }

    const auto verdict = SpectralisDefender::inspectUrl(QUrl::fromUserInput(raw), QStringLiteral("POST"));
    if (verdict.suspicious) {
        m_defenderBanner->setText(
            tr("⚠ Spectralis Defender: %1 — you can still sign in if you trust this server.").arg(verdict.reason));
        m_defenderBanner->setVisible(true);
    } else {
        m_defenderBanner->setVisible(false);
    }
}

void YggdrasilLoginDialog::updateLoginButtonState()
{
    if (m_busy) {
        m_loginBtn->setEnabled(false);
        return;
    }
    const QString presetUrl = m_serverPresetCombo->currentData().toString();
    const QString serverUrl = presetUrl.isEmpty() ? m_customUrlEdit->text().trimmed() : presetUrl;
    const bool validUrl = YggdrasilStep::isValidServerUrl(serverUrl);
    const bool hasCreds = !m_usernameEdit->text().trimmed().isEmpty() && !m_passwordEdit->text().isEmpty();
    m_loginBtn->setEnabled(validUrl && hasCreds);
}

void YggdrasilLoginDialog::setBusy(bool busy)
{
    m_busy = busy;
    m_serverPresetCombo->setEnabled(!busy);
    m_customUrlEdit->setEnabled(!busy);
    m_usernameEdit->setEnabled(!busy);
    m_passwordEdit->setEnabled(!busy);
    m_totpEdit->setEnabled(!busy);
    m_progressBar->setVisible(busy);
    updateLoginButtonState();
}

void YggdrasilLoginDialog::startLogin()
{
    if (m_busy) {
        return;
    }

    const QString presetUrl = m_serverPresetCombo->currentData().toString();
    const QString serverUrl = YggdrasilStep::normalizeServerUrl(presetUrl.isEmpty() ? m_customUrlEdit->text().trimmed() : presetUrl);
    if (serverUrl.isEmpty()) {
        m_statusLabel->setText(tr("Please enter a valid HTTPS server URL."));
        m_statusLabel->setVisible(true);
        return;
    }

    QString password = m_passwordEdit->text();
    const QString totp = m_totpEdit->text().trimmed();
    if (!totp.isEmpty()) {
        password += QLatin1Char(':') + totp;
    }

    m_account = MinecraftAccount::createYggdrasil(serverUrl);
    if (!m_account) {
        m_statusLabel->setText(tr("Invalid authentication server URL."));
        m_statusLabel->setVisible(true);
        return;
    }

    setBusy(true);
    m_statusLabel->setText(tr("Connecting to authentication server..."));
    m_statusLabel->setVisible(true);

    m_authTask = m_account->loginYggdrasil(m_usernameEdit->text().trimmed(), password);
    password.fill(QLatin1Char('\0'));
    password.clear();

    connect(m_authTask.get(), &Task::succeeded, this, [this]() {
        m_passwordEdit->clear();
        m_totpEdit->clear();
        setBusy(false);
        accept();
    });
    connect(m_authTask.get(), &Task::failed, this, [this](const QString& reason) {
        setBusy(false);
        m_account.reset();
        m_statusLabel->setText(reason.isEmpty() ? tr("Authentication failed.") : reason);
        m_statusLabel->setVisible(true);
    });
    connect(m_authTask.get(), &Task::aborted, this, [this]() {
        setBusy(false);
        m_account.reset();
    });

    m_authTask->start();
}

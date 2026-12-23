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

#include "minecraft/auth/MinecraftAccount.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;

class YggdrasilLoginDialog : public QDialog {
    Q_OBJECT

   public:
    static MinecraftAccountPtr newAccount(QWidget* parent = nullptr, const QString& initialServerUrl = {});

   private:
    explicit YggdrasilLoginDialog(const QString& initialServerUrl, QWidget* parent = nullptr);

    void updateServerUi();
    void updateDefenderBanner();
    void updateLoginButtonState();
    void startLogin();
    void setBusy(bool busy);

    QComboBox* m_serverPresetCombo = nullptr;
    QLabel* m_customUrlLabel = nullptr;
    QLineEdit* m_customUrlEdit = nullptr;
    QLabel* m_defenderBanner = nullptr;
    QLineEdit* m_usernameEdit = nullptr;
    QLineEdit* m_passwordEdit = nullptr;
    QLabel* m_totpLabel = nullptr;
    QLineEdit* m_totpEdit = nullptr;
    QLabel* m_statusLabel = nullptr;
    QProgressBar* m_progressBar = nullptr;
    QPushButton* m_loginBtn = nullptr;
    QPushButton* m_cancelBtn = nullptr;

    MinecraftAccountPtr m_account;
    shared_qobject_ptr<AuthFlow> m_authTask;
    bool m_busy = false;
};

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

class QCheckBox;
class QLabel;
class QPushButton;
class QTreeWidget;

class DefenderDialog : public QDialog {
    Q_OBJECT

   public:
    explicit DefenderDialog(QWidget* parent = nullptr);

   private slots:
    void refreshAlerts();
    void clearAlerts();

   private:
    QCheckBox* m_enableCheck = nullptr;
    QLabel* m_summaryLabel = nullptr;
    QTreeWidget* m_tree = nullptr;
    QPushButton* m_clearBtn = nullptr;
};

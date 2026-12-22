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

#include "DefenderDialog.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "security/SpectralisDefender.h"

DefenderDialog::DefenderDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Spectralis Defender — Outgoing Source Monitor"));
    setMinimumSize(660, 400);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(12);

    auto* infoBanner = new QLabel(
        tr("Spectralis Defender monitors outgoing requests and external URLs for unverified or suspicious destinations "
           "(such as unknown upload hosts, unencrypted HTTP, raw IPs, shorteners, or webhooks). "
           "Requests are never blocked — warnings help you review what is being contacted."),
        this);
    infoBanner->setObjectName(QStringLiteral("defenderWarningBanner"));
    infoBanner->setWordWrap(true);
    layout->addWidget(infoBanner);

    m_summaryLabel = new QLabel(this);
    layout->addWidget(m_summaryLabel);

    m_tree = new QTreeWidget(this);
    m_tree->setColumnCount(4);
    m_tree->setHeaderLabels({ tr("Time"), tr("Type"), tr("Destination"), tr("Warning") });
    m_tree->setRootIsDecorated(false);
    m_tree->setAlternatingRowColors(true);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(2, QHeaderView::Interactive);
    m_tree->header()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_tree->setColumnWidth(2, 190);
    layout->addWidget(m_tree, 1);

    auto* btnRow = new QHBoxLayout();
    m_clearBtn = new QPushButton(tr("Clear Warnings"), this);
    connect(m_clearBtn, &QPushButton::clicked, this, &DefenderDialog::clearAlerts);
    btnRow->addWidget(m_clearBtn);

    btnRow->addStretch(1);

    auto* closeBtn = new QPushButton(tr("Close"), this);
    closeBtn->setDefault(true);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    btnRow->addWidget(closeBtn);
    layout->addLayout(btnRow);

    connect(&SpectralisDefender::instance(), &SpectralisDefender::alertsChanged, this, &DefenderDialog::refreshAlerts);
    refreshAlerts();
}

void DefenderDialog::refreshAlerts()
{
    m_tree->clear();
    const auto list = SpectralisDefender::instance().alerts();

    if (list.isEmpty()) {
        m_summaryLabel->setText(tr("No unusual outgoing destinations detected during this session."));
        m_clearBtn->setEnabled(false);
        return;
    }

    m_summaryLabel->setText(tr("Detected %n unusual outgoing destination(s):", "", list.size()));
    m_clearBtn->setEnabled(true);

    for (const auto& alert : list) {
        auto* item = new QTreeWidgetItem(m_tree);
        item->setText(0, alert.timestamp.toString(QStringLiteral("HH:mm:ss")));
        item->setText(1, alert.method);
        item->setText(2, alert.host.isEmpty() ? alert.safeUrl : alert.host);
        item->setText(3, alert.reason);
        item->setToolTip(2, alert.safeUrl);
        item->setToolTip(3, alert.reason);
        item->setForeground(3, QColor(alert.severity == SpectralisDefender::Severity::HighRisk ? QStringLiteral("#F59E0B")
                                                                                               : QStringLiteral("#D97706")));
    }
}

void DefenderDialog::clearAlerts()
{
    SpectralisDefender::instance().clearAlerts();
    refreshAlerts();
}

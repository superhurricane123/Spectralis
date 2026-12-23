// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (C) 2023 TheKodeToad <TheKodeToad@proton.me>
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
 *      Authors: Andrew Okin
 *               Peterix
 *               Orochimarufan <orochimarufan.x3@gmail.com>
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

#include "Application.h"
#include "BuildConfig.h"
#include "FileSystem.h"

#include "MainWindow.h"
#include "ui_MainWindow.h"

#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <QUrlQuery>
#include <QVariant>

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QProgressDialog>
#include <QPushButton>
#include <QShortcut>
#include <QStatusBar>
#include <QTextEdit>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>
#include <QWidgetAction>
#include <memory>

#include <BaseInstance.h>
#include <BuildConfig.h>
#include <DesktopServices.h>
#include <InstanceList.h>
#include <MMCZip.h>
#include <icons/IconList.h>
#include <java/JavaInstallList.h>
#include <java/JavaUtils.h>
#include <launch/LaunchTask.h>
#include <minecraft/MinecraftInstance.h>
#include <minecraft/auth/AccountList.h>
#include <net/ApiRequest.h>
#include <net/NetJob.h>
#include <news/NewsChecker.h>
#include <tools/BaseProfiler.h>
#include <updater/ExternalUpdater.h>
#include "InstanceWindow.h"

#include "ui/dialogs/AboutDialog.h"
#include "ui/dialogs/ChooseOfflineNameDialog.h"
#include "ui/dialogs/CopyInstanceDialog.h"
#include "ui/dialogs/DefenderDialog.h"
#include "ui/dialogs/InstallLoaderDialog.h"
#include "ui/dialogs/LauncherMigrationDialog.h"
#include "ui/dialogs/OptimizationPackDialog.h"
#include "ui/dialogs/YggdrasilLoginDialog.h"
#include "security/SpectralisDefender.h"
#include "ui/dialogs/CreateShortcutDialog.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ExportInstanceDialog.h"
#include "ui/dialogs/ExportPackDialog.h"
#include "ui/dialogs/QuickFriendExportDialog.h"
#include "ui/dialogs/IconPickerDialog.h"
#include "ui/dialogs/ImportResourceDialog.h"
#include "ui/dialogs/MSALoginDialog.h"
#include "ui/dialogs/NewInstanceDialog.h"
#include "ui/dialogs/NewsDialog.h"
#include "ui/dialogs/ProgressDialog.h"
#include "ui/dialogs/skins/SkinManageDialog.h"
#include "ui/instanceview/InstanceDelegate.h"
#include "ui/instanceview/InstanceProxyModel.h"
#include "ui/instanceview/InstanceView.h"
#include "ui/themes/ITheme.h"
#include "ui/themes/ThemeManager.h"
#include "ui/widgets/EditableLabel.h"

#include "minecraft/PackProfile.h"
#include "minecraft/VersionFile.h"
#include "minecraft/WorldList.h"
#include "minecraft/mod/ModFolderModel.h"
#include "minecraft/mod/ResourcePackFolderModel.h"
#include "minecraft/mod/ShaderPackFolderModel.h"
#include "minecraft/mod/TexturePackFolderModel.h"
#include "minecraft/mod/tasks/LocalResourceParse.h"

#include "modplatform/ModIndex.h"
#include "modplatform/flame/FlameAPI.h"
#include "modplatform/flame/FlameModIndex.h"
#include "modplatform/modrinth/ModrinthAPI.h"

#include "KonamiCode.h"

#include "InstanceCopyTask.h"
#include "InstanceDirUpdate.h"

#include "Json.h"

#include "MMCTime.h"

namespace {
QString profileInUseFilter(const QString& profile, bool used)
{
    if (used) {
        return QObject::tr("%1 (in use)").arg(profile);
    } else {
        return profile;
    }
}
}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    setWindowIcon(APPLICATION->logo());
    setWindowTitle(APPLICATION->applicationDisplayName());
#ifndef QT_NO_ACCESSIBILITY
    setAccessibleName(BuildConfig.LAUNCHER_DISPLAYNAME);
#endif

    // instance toolbar stuff
    {
        connect(ui->instanceToolBar, &QToolBar::orientationChanged, this, &MainWindow::updateInstanceToolBarOrientation);

        // FIXME: why doesn't this work when done in the UI file?
        ui->instanceToolBar->setMinimumWidth(140);

        // if you try to add a widget to a toolbar in a .ui file
        // qt designer will delete it when you save the file >:(
        // HACK: the toolbar interferes with the sizing for some reason
        auto* infoWidget = new QWidget(this);
        auto* infoLayout = new QVBoxLayout(infoWidget);
        infoLayout->setContentsMargins(2, 0, 2, 0);

        m_changeIconButton = new QToolButton(infoWidget);
        m_changeIconButton->setObjectName(QStringLiteral("changeIconButton"));
        m_changeIconButton->setIconSize({ ui->instanceToolBar->minimumWidth(), 80 });
        m_changeIconButton->setAutoRaise(true);
        updateInstanceToolIcon("default");
        m_changeIconButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(m_changeIconButton, &QToolButton::clicked, this, &MainWindow::on_actionChangeInstIcon_triggered);
        infoLayout->addWidget(m_changeIconButton);

        m_nameLabel = new EditableLabel(infoWidget);
        m_nameLabel->setObjectName(QStringLiteral("nameLabel"));
        m_nameLabel->setText(tr("No Instance Selected"));
        connect(m_nameLabel, &EditableLabel::textChanged, this, [this](const QString& newName) {
            if (m_selectedInstance == nullptr) {
                return;
            }
            auto* instances = APPLICATION->instances();
            const auto oldName = m_selectedInstance->name();
            const bool ok = instances->setData(instances->index(instances->getInstIndex(m_selectedInstance)), newName, Qt::EditRole);
            if (!ok) {
                m_nameLabel->setText(m_selectedInstance->name());
                return;
            }

            handleInstanceRename(oldName, m_selectedInstance->name());
            m_nameLabel->setText(m_selectedInstance->name());
        });

        infoLayout->addWidget(m_nameLabel);

        m_instanceInfoWidget = ui->instanceToolBar->insertWidgetBefore(ui->actionLaunchInstance, infoWidget);
        Q_ASSERT(m_instanceInfoWidget != nullptr);

        m_instanceToolBarTopSeparator = ui->instanceToolBar->insertSeparator(ui->actionLaunchInstance);
    }

    // set the menu for the folders help, accounts, and export tool buttons
    {
        auto foldersMenuButton = dynamic_cast<QToolButton*>(ui->mainToolBar->widgetForAction(ui->actionFoldersButton));
        ui->actionFoldersButton->setMenu(ui->foldersMenu);
        foldersMenuButton->setPopupMode(QToolButton::InstantPopup);

        helpMenuButton = dynamic_cast<QToolButton*>(ui->mainToolBar->widgetForAction(ui->actionHelpButton));
        ui->actionHelpButton->setMenu(new QMenu(this));
        ui->actionHelpButton->menu()->addActions(ui->helpMenu->actions());
        ui->actionHelpButton->menu()->removeAction(ui->actionCheckUpdate);
        helpMenuButton->setPopupMode(QToolButton::InstantPopup);

        auto accountMenuButton = dynamic_cast<QToolButton*>(ui->mainToolBar->widgetForAction(ui->actionAccountsButton));
        accountMenuButton->setPopupMode(QToolButton::InstantPopup);

        auto exportInstanceMenu = new QMenu(this);
        m_actionQuickFriendExport =
            new QAction(QIcon::fromTheme(QStringLiteral("modrinth")), tr("Quick Export for Friends (.mrpack)"), this);
        connect(m_actionQuickFriendExport, &QAction::triggered, this, &MainWindow::quickFriendExport);
        exportInstanceMenu->addAction(m_actionQuickFriendExport);
        exportInstanceMenu->addSeparator();
        exportInstanceMenu->addAction(ui->actionExportInstanceZip);
        exportInstanceMenu->addAction(ui->actionExportInstanceMrPack);
        exportInstanceMenu->addAction(ui->actionExportInstanceFlamePack);
        ui->actionExportInstance->setMenu(exportInstanceMenu);
    }

    // hide, disable and show stuff
    {
        ui->actionReportBug->setVisible(!BuildConfig.BUG_TRACKER_URL.isEmpty());
        ui->actionMATRIX->setVisible(!BuildConfig.MATRIX_URL.isEmpty());
        ui->actionDISCORD->setVisible(!BuildConfig.DISCORD_URL.isEmpty());
        ui->actionREDDIT->setVisible(!BuildConfig.SUBREDDIT_URL.isEmpty());

        ui->actionCheckUpdate->setVisible(APPLICATION->updaterEnabled());

#ifndef Q_OS_MACOS
        ui->actionAddToPATH->setVisible(false);
#endif

        // disabled until we have an instance selected
        ui->instanceToolBar->setEnabled(false);
        setInstanceActionsEnabled(false);

        // add a close button at the end of the main toolbar when running on gamescope / steam deck
        // this is only needed on gamescope because it defaults to an X11/XWayland session and
        // does not implement decorations
        if (qgetenv("XDG_CURRENT_DESKTOP") == "gamescope") {
            ui->mainToolBar->addAction(ui->actionCloseWindow);
        }

        ui->actionViewJavaFolder->setEnabled(BuildConfig.JAVA_DOWNLOADER_ENABLED);
    }

    {  // logs viewing
        connect(ui->actionViewLog, &QAction::triggered, this, [] { APPLICATION->showLogWindow(); });
    }

    // add the toolbar toggles to the view menu
    ui->viewMenu->addAction(ui->instanceToolBar->toggleViewAction());
    ui->viewMenu->addAction(ui->newsToolBar->toggleViewAction());

    updateThemeMenu();
    updateMainToolBar();
    // OSX magic.
    setUnifiedTitleAndToolBarOnMac(true);

    // Global shortcuts
    {
        // you can't set QKeySequence::StandardKey shortcuts in qt designer >:(
        ui->actionAddInstance->setShortcut(QKeySequence::New);
        ui->actionSettings->setShortcut(QKeySequence::Preferences);
        ui->actionUndoTrashInstance->setShortcut(QKeySequence::Undo);
        ui->actionDeleteInstance->setShortcuts({ QKeySequence(tr("Backspace")), QKeySequence::Delete });
        ui->actionCloseWindow->setShortcut(QKeySequence::Close);
        connect(ui->actionCloseWindow, &QAction::triggered, APPLICATION, &Application::closeCurrentWindow);

        // FIXME: This is kinda weird. and bad. We need some kind of managed shutdown.
        auto q = new QShortcut(QKeySequence::Quit, this);
        connect(q, &QShortcut::activated, APPLICATION, &Application::quit);
    }

    // Konami Code
    {
        secretEventFilter = new KonamiCode(this);
        connect(secretEventFilter, &KonamiCode::triggered, this, &MainWindow::konamiTriggered);
    }

    // Add the news label to the news toolbar.
    {
        m_newsChecker.reset(new NewsChecker(APPLICATION->network(), BuildConfig.NEWS_RSS_URL));
        newsLabel = new QToolButton();
        newsLabel->setIcon(QIcon::fromTheme("news"));
        newsLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        newsLabel->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        newsLabel->setFocusPolicy(Qt::NoFocus);
        ui->newsToolBar->insertWidget(ui->actionMoreNews, newsLabel);

        connect(newsLabel, &QAbstractButton::clicked, this, &MainWindow::newsButtonClicked);
        connect(m_newsChecker.get(), &NewsChecker::newsLoaded, this, &MainWindow::updateNewsLabel);
        updateNewsLabel();
    }

    // Create the instance list widget
    {
        view = new InstanceView(ui->centralWidget);

        view->setSelectionMode(QAbstractItemView::SingleSelection);
        // FIXME: leaks ListViewDelegate
        auto delegate = new ListViewDelegate(this);
        view->setItemDelegate(delegate);
        view->setFrameShape(QFrame::NoFrame);
        // do not show ugly blue border on the mac
        view->setAttribute(Qt::WA_MacShowFocusRect, false);
        connect(delegate, &ListViewDelegate::textChanged, this, &MainWindow::handleInstanceRename);

        view->installEventFilter(this);
        view->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(view, &QWidget::customContextMenuRequested, this, &MainWindow::showInstanceContextMenu);
        connect(view, &InstanceView::droppedURLs, this, &MainWindow::processURLs, Qt::QueuedConnection);

        proxymodel = new InstanceProxyModel(this);
        proxymodel->setSourceModel(APPLICATION->instances());
        proxymodel->sort(0);
        connect(proxymodel, &InstanceProxyModel::dataChanged, this, &MainWindow::instanceDataChanged);

        view->setModel(proxymodel);
        view->setSourceOfGroupCollapseStatus(
            [](const QString& groupName) -> bool { return APPLICATION->instances()->isGroupCollapsed(groupName); });
        connect(view, &InstanceView::groupStateChanged, APPLICATION->instances(), &InstanceList::on_GroupStateChanged);

        setupModernShell();
    }
    // The cat background
    {
        // set the cat action priority here so you can still see the action in qt designer
        ui->actionCAT->setPriority(QAction::LowPriority);
        updateCatState();
        connect(ui->actionCAT, &QAction::toggled, this, &MainWindow::onCatToggled);
        connect(APPLICATION, &Application::currentCatChanged, this, &MainWindow::onCatChanged);
    }

    // Togglable status bar
    {
        bool statusBarVisible = APPLICATION->settings()->get("StatusBarVisible").toBool();
        ui->actionToggleStatusBar->setChecked(statusBarVisible);
        connect(ui->actionToggleStatusBar, &QAction::toggled, this, &MainWindow::setStatusBarVisibility);
        setStatusBarVisibility(statusBarVisible);
    }

    // Lock toolbars
    {
        bool toolbarsLocked = APPLICATION->settings()->get("ToolbarsLocked").toBool();
        ui->actionLockToolbars->setChecked(toolbarsLocked);
        connect(ui->actionLockToolbars, &QAction::toggled, this, &MainWindow::lockToolbars);
        lockToolbars(toolbarsLocked);
    }
    // start instance when double-clicked
    connect(view, &InstanceView::activated, this, &MainWindow::instanceActivated);

    // quick Play/Stop button on instance card
    connect(view, &InstanceView::quickActionRequested, this, [](const QModelIndex& index) {
        if (!index.isValid()) {
            return;
        }
        const QString id = index.data(InstanceList::InstanceIDRole).toString();
        if (auto* inst = APPLICATION->instances()->getInstanceById(id)) {
            if (inst->isRunning()) {
                APPLICATION->kill(inst);
            } else {
                APPLICATION->launch(inst);
            }
        }
    });

    // quick server join button on instance card
    connect(view, &InstanceView::quickServerJoinRequested, this, [](const QModelIndex& index) {
        if (!index.isValid()) {
            return;
        }
        const QString id = index.data(InstanceList::InstanceIDRole).toString();
        if (auto* mcInst = dynamic_cast<MinecraftInstance*>(APPLICATION->instances()->getInstanceById(id))) {
            const QString addr = mcInst->quickPlayServerAddress();
            if (!addr.isEmpty() && !mcInst->isRunning()) {
                auto target = std::make_shared<MinecraftTarget>(MinecraftTarget::parse(addr, false));
                APPLICATION->launch(mcInst, LaunchMode::Normal, target);
            }
        }
    });

    // track the selection -- update the instance toolbar
    connect(view->selectionModel(), &QItemSelectionModel::currentChanged, this, &MainWindow::instanceChanged);

    // track icon changes and update the toolbar!
    connect(APPLICATION->icons(), &IconList::iconUpdated, this, &MainWindow::iconUpdated);

    // handle newly added instances
    connect(APPLICATION->instances(), &InstanceList::instanceSelectRequest, this, &MainWindow::instanceSelectRequest);

    // When the global settings page closes, we want to know about it and update our state
    connect(APPLICATION, &Application::globalSettingsApplied, this, &MainWindow::globalSettingsClosed);

    m_statusLeft = new QLabel(tr("No instance selected"), this);
    m_statusCenter = new QLabel(tr("Total playtime: 0s"), this);
    statusBar()->addPermanentWidget(m_statusLeft, 1);
    statusBar()->addPermanentWidget(m_statusCenter, 0);

    // Add "manage accounts" button, right align
    QWidget* spacer = new QWidget();
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->mainToolBar->insertWidget(ui->actionAccountsButton, spacer);

    // Use undocumented property... https://stackoverflow.com/questions/7121718/create-a-scrollbar-in-a-submenu-qt
    ui->accountsMenu->setStyleSheet("QMenu { menu-scrollable: 1; }");

    repopulateAccountsMenu();

    // Update the menu when the active account changes.
    // Shouldn't have to use lambdas here like this, but if I don't, the compiler throws a fit.
    // Template hell sucks...
    connect(APPLICATION->accounts(), &AccountList::defaultAccountChanged, this, [this] { defaultAccountChanged(); });
    connect(APPLICATION->accounts(), &AccountList::listActivityChanged, this, [this] { defaultAccountChanged(); });
    connect(APPLICATION->accounts(), &AccountList::listChanged, this, [this] { defaultAccountChanged(); });

    // Show initial account
    defaultAccountChanged();

    // TODO: refresh accounts here?
    // auto accounts = APPLICATION->accounts();

    // load the news
    {
        m_newsChecker->reloadNews();
        updateNewsLabel();
    }

    if (APPLICATION->updaterEnabled()) {
        bool updatesAllowed = APPLICATION->updatesAreAllowed();
        updatesAllowedChanged(updatesAllowed);

        connect(ui->actionCheckUpdate, &QAction::triggered, this, &MainWindow::checkForUpdates);

        // set up the updater object.
        auto updater = APPLICATION->updater();

        if (updater) {
            connect(updater, &ExternalUpdater::canCheckForUpdatesChanged, this, &MainWindow::updatesAllowedChanged);
        }
    }

    connect(ui->actionUndoTrashInstance, &QAction::triggered, this, &MainWindow::undoTrashInstance);

    setSelectedInstanceById(APPLICATION->settings()->get("SelectedInstance").toString());
    applyModernShellLayout();
    updateInstanceCount();
    updateSidebarAccount();
    updateContextBar();

    // removing this looks stupid
    view->setFocus();

    retranslateUi();
}

void MainWindow::applyModernShellLayout()
{
    ui->mainToolBar->hide();
    ui->newsToolBar->hide();
    ui->instanceToolBar->hide();
    if (!APPLICATION->settings()->get("MenuBarInsteadOfToolBar").toBool()) {
        ui->menuBar->hide();
    }
}

static QIcon makeViewModeIcon(bool isCards, const QColor& color)
{
    constexpr int size = 32;
    QPixmap pix(size, size);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    if (isCards) {
        p.drawRoundedRect(QRectF(3, 3, 11, 11), 2.5, 2.5);
        p.drawRoundedRect(QRectF(18, 3, 11, 11), 2.5, 2.5);
        p.drawRoundedRect(QRectF(3, 18, 11, 11), 2.5, 2.5);
        p.drawRoundedRect(QRectF(18, 18, 11, 11), 2.5, 2.5);
    } else {
        p.drawRoundedRect(QRectF(3, 5, 26, 5), 2.0, 2.0);
        p.drawRoundedRect(QRectF(3, 13.5, 26, 5), 2.0, 2.0);
        p.drawRoundedRect(QRectF(3, 22, 26, 5), 2.0, 2.0);
    }
    p.end();
    pix.setDevicePixelRatio(2.0);
    return QIcon(pix);
}

void MainWindow::setupModernShell()
{
    // 1. Left Vertical Navigation Rail (Modrinth App style)
    m_sidebar = new QFrame(ui->centralWidget);
    m_sidebar->setObjectName(QStringLiteral("spectralisSidebar"));
    m_sidebar->setFixedWidth(72);

    auto* sideLayout = new QVBoxLayout(m_sidebar);
    sideLayout->setContentsMargins(10, 14, 10, 12);
    sideLayout->setSpacing(8);
    sideLayout->setAlignment(Qt::AlignHCenter);

    auto* logoLabel = new QLabel(m_sidebar);
    logoLabel->setObjectName(QStringLiteral("sidebarLogo"));
    logoLabel->setPixmap(APPLICATION->logo().pixmap(36, 36));
    logoLabel->setFixedSize(44, 44);
    logoLabel->setAlignment(Qt::AlignCenter);
    logoLabel->setToolTip(BuildConfig.LAUNCHER_DISPLAYNAME);
    sideLayout->addWidget(logoLabel, 0, Qt::AlignHCenter);

    auto* topDivider = new QFrame(m_sidebar);
    topDivider->setObjectName(QStringLiteral("sidebarDivider"));
    topDivider->setFrameShape(QFrame::HLine);
    topDivider->setFixedHeight(1);
    sideLayout->addWidget(topDivider);

    auto makeNavBtn = [this](const QString& iconName, const QString& tip, bool checkable = false) {
        auto* btn = new QToolButton(m_sidebar);
        btn->setObjectName(QStringLiteral("sidebarNavBtn"));
        btn->setIcon(QIcon::fromTheme(iconName));
        btn->setIconSize(QSize(22, 22));
        btn->setFixedSize(46, 46);
        btn->setToolTip(tip);
        btn->setCheckable(checkable);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFocusPolicy(Qt::NoFocus);
        return btn;
    };

    m_navHomeBtn = makeNavBtn(QStringLiteral("home"), tr("Library"), true);
    m_navHomeBtn->setChecked(true);
    connect(m_navHomeBtn, &QToolButton::clicked, this, [this] {
        m_navHomeBtn->setChecked(true);
        if (m_searchEdit && !m_searchEdit->text().isEmpty()) {
            m_searchEdit->clear();
        }
        view->setFocus();
    });
    sideLayout->addWidget(m_navHomeBtn, 0, Qt::AlignHCenter);

    m_navAddBtn = makeNavBtn(QStringLiteral("plus"), tr("Add Instance"));
    connect(m_navAddBtn, &QToolButton::clicked, ui->actionAddInstance, &QAction::trigger);
    sideLayout->addWidget(m_navAddBtn, 0, Qt::AlignHCenter);

    m_navMigrateBtn = makeNavBtn(QStringLiteral("export"), tr("Import from Other Launchers"));
    connect(m_navMigrateBtn, &QToolButton::clicked, this, &MainWindow::openLauncherMigration);
    sideLayout->addWidget(m_navMigrateBtn, 0, Qt::AlignHCenter);

    auto* actionImportOtherLaunchers = new QAction(QIcon::fromTheme(QStringLiteral("export")), tr("Import from Other Launchers..."), this);
    connect(actionImportOtherLaunchers, &QAction::triggered, this, &MainWindow::openLauncherMigration);
    ui->fileMenu->insertAction(ui->actionCopyInstance, actionImportOtherLaunchers);

    m_navFoldersBtn = makeNavBtn(QStringLiteral("viewfolder"), tr("Folders"));
    m_navFoldersBtn->setMenu(ui->foldersMenu);
    m_navFoldersBtn->setPopupMode(QToolButton::InstantPopup);
    sideLayout->addWidget(m_navFoldersBtn, 0, Qt::AlignHCenter);

    m_navSettingsBtn = makeNavBtn(QStringLiteral("settings"), tr("Settings"));
    connect(m_navSettingsBtn, &QToolButton::clicked, ui->actionSettings, &QAction::trigger);
    sideLayout->addWidget(m_navSettingsBtn, 0, Qt::AlignHCenter);

    m_navMoreBtn = makeNavBtn(QStringLiteral("about"), tr("More & Help"));
    m_navMoreMenu = new QMenu(this);
    m_navMoreMenu->addAction(ui->actionChangeTheme);
    m_navMoreMenu->addAction(ui->actionUndoTrashInstance);
    m_navMoreMenu->addAction(ui->actionViewLog);
    auto* actionDefender = m_navMoreMenu->addAction(QIcon::fromTheme(QStringLiteral("status-yellow")), tr("Spectralis Defender..."));
    connect(actionDefender, &QAction::triggered, this, &MainWindow::openDefenderDialog);
    m_navMoreMenu->addAction(ui->actionClearMetadata);
    m_navMoreMenu->addSeparator();
    m_navMoreMenu->addAction(ui->actionCAT);
    m_navMoreMenu->addAction(ui->actionToggleStatusBar);
    m_navMoreMenu->addAction(ui->instanceToolBar->toggleViewAction());
    m_navMoreMenu->addSeparator();
    if (APPLICATION->updaterEnabled()) {
        m_navMoreMenu->addAction(ui->actionCheckUpdate);
    }
    m_navMoreMenu->addAction(ui->actionReportBug);
    m_navMoreMenu->addAction(ui->actionOpenWiki);
    m_navMoreMenu->addAction(ui->actionAbout);
    m_navMoreBtn->setMenu(m_navMoreMenu);
    m_navMoreBtn->setPopupMode(QToolButton::InstantPopup);
    sideLayout->addWidget(m_navMoreBtn, 0, Qt::AlignHCenter);

    sideLayout->addStretch(1);

    auto* bottomDivider = new QFrame(m_sidebar);
    bottomDivider->setObjectName(QStringLiteral("sidebarDivider"));
    bottomDivider->setFrameShape(QFrame::HLine);
    bottomDivider->setFixedHeight(1);
    sideLayout->addWidget(bottomDivider);

    m_navAccountBtn = new QToolButton(m_sidebar);
    m_navAccountBtn->setObjectName(QStringLiteral("sidebarAccountBtn"));
    m_navAccountBtn->setIcon(QIcon::fromTheme(QStringLiteral("noaccount")));
    m_navAccountBtn->setIconSize(QSize(26, 26));
    m_navAccountBtn->setFixedSize(54, 56);
    m_navAccountBtn->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    m_navAccountBtn->setText(tr("Sign in"));
    m_navAccountBtn->setPopupMode(QToolButton::InstantPopup);
    m_navAccountBtn->setCursor(Qt::PointingHandCursor);
    m_navAccountBtn->setFocusPolicy(Qt::NoFocus);
    m_navAccountBtn->setToolTip(tr("Accounts"));
    sideLayout->addWidget(m_navAccountBtn, 0, Qt::AlignHCenter);

    m_navAccountLabel = nullptr;

    ui->horizontalLayout->addWidget(m_sidebar);

    // 2. Main Content Column (Top Bar + Instance Grid + Contextual Selection Bar)
    auto* contentContainer = new QWidget(ui->centralWidget);
    contentContainer->setObjectName(QStringLiteral("spectralisContentArea"));
    auto* contentLayout = new QVBoxLayout(contentContainer);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);

    // 2a. Compact Top Bar
    m_topBar = new QFrame(contentContainer);
    m_topBar->setObjectName(QStringLiteral("spectralisTopBar"));
    m_topBar->setFixedHeight(60);

    auto* topLayout = new QHBoxLayout(m_topBar);
    topLayout->setContentsMargins(20, 10, 20, 10);
    topLayout->setSpacing(12);

    m_libraryTitleLabel = new QLabel(tr("Library"), m_topBar);
    m_libraryTitleLabel->setObjectName(QStringLiteral("libraryTitleLabel"));
    topLayout->addWidget(m_libraryTitleLabel);

    m_instanceCountLabel = new QLabel(QStringLiteral("0"), m_topBar);
    m_instanceCountLabel->setObjectName(QStringLiteral("instanceCountPill"));
    topLayout->addWidget(m_instanceCountLabel);

    topLayout->addSpacing(8);

    m_searchEdit = new QLineEdit(m_topBar);
    m_searchEdit->setObjectName(QStringLiteral("spectralisSearchEdit"));
    m_searchEdit->setPlaceholderText(tr("Search instances..."));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumWidth(200);
    m_searchEdit->setMaximumWidth(420);
    m_searchEdit->addAction(QIcon::fromTheme(QStringLiteral("search")), QLineEdit::LeadingPosition);
    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(300);
    connect(m_searchTimer, &QTimer::timeout, this, [this]() {
        if (!m_searchEdit) {
            return;
        }
        proxymodel->setSearchFilter(m_searchEdit->text());
        updateInstanceCount();
    });
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this](const QString& text) {
        if (text.isEmpty()) {
            m_searchTimer->stop();
            proxymodel->setSearchFilter(QString());
            updateInstanceCount();
        } else {
            m_searchTimer->start();
        }
    });
    connect(m_searchEdit, &QLineEdit::returnPressed, this, [this]() {
        m_searchTimer->stop();
        proxymodel->setSearchFilter(m_searchEdit->text());
        updateInstanceCount();
    });
    topLayout->addWidget(m_searchEdit, 1);

    topLayout->addStretch(1);

    m_defenderBtn = new QPushButton(m_topBar);
    m_defenderBtn->setObjectName(QStringLiteral("defenderAlertPill"));
    m_defenderBtn->setCursor(Qt::PointingHandCursor);
    m_defenderBtn->setVisible(false);
    connect(m_defenderBtn, &QPushButton::clicked, this, &MainWindow::openDefenderDialog);
    connect(&SpectralisDefender::instance(), &SpectralisDefender::alertsChanged, this, &MainWindow::updateDefenderBadge);
    connect(&SpectralisDefender::instance(), &SpectralisDefender::enabledChanged, this,
            [this](bool) { updateDefenderBadge(SpectralisDefender::instance().alertCount()); });
    topLayout->addWidget(m_defenderBtn);
    updateDefenderBadge(SpectralisDefender::instance().alertCount());

    m_sortCombo = new QComboBox(m_topBar);
    m_sortCombo->setObjectName(QStringLiteral("spectralisSortCombo"));
    m_sortCombo->addItem(tr("Sort: Name"), QStringLiteral("Name"));
    m_sortCombo->addItem(tr("Sort: Last Played"), QStringLiteral("LastLaunch"));
    m_sortCombo->addItem(tr("Sort: Playtime"), QStringLiteral("Playtime"));
    m_sortCombo->setMinimumWidth(145);
    syncSortComboFromSettings();
    connect(m_sortCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx < 0) {
            return;
        }
        const QString mode = m_sortCombo->itemData(idx).toString();
        APPLICATION->settings()->set("InstSortMode", mode);
        proxymodel->invalidate();
        proxymodel->sort(0);
    });
    topLayout->addWidget(m_sortCombo);

    m_viewModeSwitch = new QFrame(m_topBar);
    m_viewModeSwitch->setObjectName(QStringLiteral("viewModeSwitch"));
    auto* switchLayout = new QHBoxLayout(m_viewModeSwitch);
    switchLayout->setContentsMargins(2, 2, 2, 2);
    switchLayout->setSpacing(2);

    m_viewCardsBtn = new QToolButton(m_viewModeSwitch);
    m_viewCardsBtn->setObjectName(QStringLiteral("viewModeBtn"));
    m_viewCardsBtn->setCheckable(true);
    m_viewCardsBtn->setAutoExclusive(true);
    m_viewCardsBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_viewCardsBtn->setText(tr("Cards"));
    m_viewCardsBtn->setToolTip(tr("Large Cards View"));
    m_viewCardsBtn->setCursor(Qt::PointingHandCursor);
    m_viewCardsBtn->setFocusPolicy(Qt::NoFocus);
    m_viewCardsBtn->setIconSize(QSize(15, 15));

    m_viewListBtn = new QToolButton(m_viewModeSwitch);
    m_viewListBtn->setObjectName(QStringLiteral("viewModeBtn"));
    m_viewListBtn->setCheckable(true);
    m_viewListBtn->setAutoExclusive(true);
    m_viewListBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_viewListBtn->setText(tr("List"));
    m_viewListBtn->setToolTip(tr("Compact List View"));
    m_viewListBtn->setCursor(Qt::PointingHandCursor);
    m_viewListBtn->setFocusPolicy(Qt::NoFocus);
    m_viewListBtn->setIconSize(QSize(15, 15));

    switchLayout->addWidget(m_viewCardsBtn);
    switchLayout->addWidget(m_viewListBtn);
    topLayout->addWidget(m_viewModeSwitch);

    connect(m_viewCardsBtn, &QToolButton::clicked, this, [this] { applyLibraryViewMode(QStringLiteral("cards"), true); });
    connect(m_viewListBtn, &QToolButton::clicked, this, [this] { applyLibraryViewMode(QStringLiteral("list"), true); });
    applyLibraryViewMode(APPLICATION->settings()->get(QStringLiteral("InstanceViewMode")).toString(), false);
    const QColor initialIconTint = palette().color(QPalette::WindowText);
    m_viewCardsBtn->setIcon(makeViewModeIcon(true, initialIconTint));
    m_viewListBtn->setIcon(makeViewModeIcon(false, initialIconTint));

    contentLayout->addWidget(m_topBar);

    // 2b. Instance Grid Container
    auto* viewWrapper = new QWidget(contentContainer);
    auto* viewLayout = new QVBoxLayout(viewWrapper);
    viewLayout->setContentsMargins(16, 12, 16, 12);
    viewLayout->setSpacing(0);
    viewLayout->addWidget(view);
    contentLayout->addWidget(viewWrapper, 1);

    // 2c. Contextual Bottom Action Bar (visible when an instance is selected)
    m_contextBar = new QFrame(contentContainer);
    m_contextBar->setObjectName(QStringLiteral("spectralisContextBar"));
    m_contextBar->setFixedHeight(60);

    auto* ctxLayout = new QHBoxLayout(m_contextBar);
    ctxLayout->setContentsMargins(20, 8, 20, 8);
    ctxLayout->setSpacing(10);

    m_ctxIconLabel = new QLabel(m_contextBar);
    m_ctxIconLabel->setFixedSize(34, 34);
    m_ctxIconLabel->setScaledContents(true);
    ctxLayout->addWidget(m_ctxIconLabel);

    auto* ctxInfoLayout = new QVBoxLayout();
    ctxInfoLayout->setContentsMargins(0, 0, 0, 0);
    ctxInfoLayout->setSpacing(1);

    m_ctxNameLabel = new QLabel(m_contextBar);
    m_ctxNameLabel->setObjectName(QStringLiteral("ctxInstanceName"));
    ctxInfoLayout->addWidget(m_ctxNameLabel);

    m_ctxSubLabel = new QLabel(m_contextBar);
    m_ctxSubLabel->setObjectName(QStringLiteral("ctxInstanceSub"));
    m_ctxSubLabel->setProperty("muted", true);
    ctxInfoLayout->addWidget(m_ctxSubLabel);

    ctxLayout->addLayout(ctxInfoLayout, 1);

    m_ctxEditBtn = new QPushButton(QIcon::fromTheme(QStringLiteral("instance-settings")), tr("Edit"), m_contextBar);
    m_ctxEditBtn->setCursor(Qt::PointingHandCursor);
    connect(m_ctxEditBtn, &QPushButton::clicked, ui->actionEditInstance, &QAction::trigger);
    ctxLayout->addWidget(m_ctxEditBtn);

    m_ctxFolderBtn = new QPushButton(QIcon::fromTheme(QStringLiteral("viewfolder")), tr("Folder"), m_contextBar);
    m_ctxFolderBtn->setCursor(Qt::PointingHandCursor);
    connect(m_ctxFolderBtn, &QPushButton::clicked, ui->actionViewSelectedInstFolder, &QAction::trigger);
    ctxLayout->addWidget(m_ctxFolderBtn);

    m_ctxMoreBtn = new QToolButton(m_contextBar);
    m_ctxMoreBtn->setObjectName(QStringLiteral("ctxMoreButton"));
    m_ctxMoreBtn->setText(tr("More"));
    m_ctxMoreBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_ctxMoreBtn->setPopupMode(QToolButton::InstantPopup);
    m_ctxMoreBtn->setCursor(Qt::PointingHandCursor);
    m_ctxMoreMenu = new QMenu(this);
    m_ctxMoreMenu->addAction(ui->actionCopyInstance);
    m_ctxMoreMenu->addAction(ui->actionExportInstance);
    m_ctxMoreMenu->addAction(ui->actionChangeInstGroup);
    m_ctxMoreMenu->addAction(ui->actionRenameInstance);
    m_actionSetCover = new QAction(QIcon::fromTheme(QStringLiteral("screenshots")), tr("Set Cover Image..."), this);
    connect(m_actionSetCover, &QAction::triggered, this, &MainWindow::chooseInstanceCoverImage);
    m_actionRemoveCover = new QAction(QIcon::fromTheme(QStringLiteral("delete")), tr("Remove Cover Image"), this);
    connect(m_actionRemoveCover, &QAction::triggered, this, &MainWindow::removeInstanceCoverImage);

    m_actionQuickJoinServer = new QAction(QIcon::fromTheme(QStringLiteral("server")), tr("Join Server"), this);
    connect(m_actionQuickJoinServer, &QAction::triggered, this, [this] {
        if (!m_selectedInstance || m_selectedInstance->isRunning()) {
            return;
        }
        const QString addr = m_selectedInstance->quickPlayServerAddress();
        if (!addr.isEmpty()) {
            auto target = std::make_shared<MinecraftTarget>(MinecraftTarget::parse(addr, false));
            APPLICATION->launch(m_selectedInstance, LaunchMode::Normal, target);
        }
    });

    m_ctxMoreMenu->addAction(m_actionQuickJoinServer);
    m_ctxMoreMenu->addAction(ui->actionChangeInstIcon);
    m_ctxMoreMenu->addAction(m_actionSetCover);
    m_ctxMoreMenu->addAction(m_actionRemoveCover);
    m_ctxMoreMenu->addAction(ui->actionCreateInstanceShortcut);
    m_ctxMoreMenu->addSeparator();
    m_ctxMoreMenu->addAction(ui->actionDeleteInstance);
    m_ctxMoreBtn->setMenu(m_ctxMoreMenu);
    ctxLayout->addWidget(m_ctxMoreBtn);

    m_ctxLaunchBtn = new QPushButton(QIcon::fromTheme(QStringLiteral("play")), tr("Play"), m_contextBar);
    m_ctxLaunchBtn->setObjectName(QStringLiteral("ctxPlayButton"));
    m_ctxLaunchBtn->setProperty("accent", true);
    m_ctxLaunchBtn->setMinimumWidth(104);
    m_ctxLaunchBtn->setCursor(Qt::PointingHandCursor);
    connect(m_ctxLaunchBtn, &QPushButton::clicked, this, [this] {
        if (!m_selectedInstance) {
            return;
        }
        if (m_selectedInstance->isRunning()) {
            on_actionKillInstance_triggered();
        } else {
            if (!m_selectedInstance->canLaunch() || m_selectedInstance->launchController() != nullptr) {
                return;
            }
            m_ctxLaunchBtn->setEnabled(false);
            if (!APPLICATION->launch(m_selectedInstance)) {
                updateContextBar();
            }
        }
    });
    ctxLayout->addWidget(m_ctxLaunchBtn);

    m_ctxLaunchMenuBtn = new QToolButton(m_contextBar);
    m_ctxLaunchMenuBtn->setObjectName(QStringLiteral("ctxLaunchMenuButton"));
    m_ctxLaunchMenuBtn->setArrowType(Qt::DownArrow);
    m_ctxLaunchMenuBtn->setFixedSize(28, 34);
    m_ctxLaunchMenuBtn->setPopupMode(QToolButton::InstantPopup);
    m_ctxLaunchMenuBtn->setToolTip(tr("Launch options"));
    m_ctxLaunchMenuBtn->setCursor(Qt::PointingHandCursor);
    ctxLayout->addWidget(m_ctxLaunchMenuBtn);

    m_contextBar->setVisible(false);
    contentLayout->addWidget(m_contextBar);

    ui->horizontalLayout->addWidget(contentContainer, 1);

    // Keep instance count synced with model changes
    connect(proxymodel, &QAbstractItemModel::rowsInserted, this, [this] { updateInstanceCount(); });
    connect(proxymodel, &QAbstractItemModel::rowsRemoved, this, [this] { updateInstanceCount(); });
    connect(proxymodel, &QAbstractItemModel::modelReset, this, [this] { updateInstanceCount(); });
}

void MainWindow::syncSortComboFromSettings()
{
    if (!m_sortCombo) {
        return;
    }
    const QString mode = APPLICATION->settings()->get("InstSortMode").toString();
    const int idx = m_sortCombo->findData(mode);
    QSignalBlocker blocker(m_sortCombo);
    m_sortCombo->setCurrentIndex(idx >= 0 ? idx : 0);
}

void MainWindow::updateInstanceCount()
{
    if (!m_instanceCountLabel || !proxymodel) {
        return;
    }
    m_instanceCountLabel->setText(QString::number(proxymodel->rowCount()));
}

void MainWindow::updateSidebarAccount()
{
    if (!m_navAccountBtn) {
        return;
    }
    m_navAccountBtn->setMenu(ui->actionAccountsButton->menu());

    MinecraftAccountPtr account = APPLICATION->accounts()->defaultAccount();
    if (account && !account->profileName().isEmpty()) {
        account->ensureSkinCached();
        m_navAccountBtn->setIcon(QIcon(account->getAvatarPixmap(28)));
        const QString name = account->displayName();
        QString typeStr;
        if (account->accountType() == AccountType::Offline) {
            typeStr = tr("Offline");
        } else if (account->accountType() == AccountType::Yggdrasil) {
            typeStr = account->isElyBy() ? tr("Ely.by") : tr("Yggdrasil");
        } else {
            typeStr = tr("Microsoft");
        }
        m_navAccountBtn->setToolTip(QString("%1 (%2)").arg(name, typeStr));
        const QFontMetrics fm(m_navAccountBtn->font());
        m_navAccountBtn->setText(fm.elidedText(name, Qt::ElideRight, 48));
    } else {
        m_navAccountBtn->setIcon(QIcon::fromTheme(QStringLiteral("noaccount")));
        m_navAccountBtn->setToolTip(tr("No account selected — click to sign in or add an offline account"));
        m_navAccountBtn->setText(tr("Sign in"));
    }
}

void MainWindow::applyLibraryViewMode(const QString& mode, bool saveSetting)
{
    const bool isList = (mode.compare(QStringLiteral("list"), Qt::CaseInsensitive) == 0);
    const QString canonical = isList ? QStringLiteral("list") : QStringLiteral("cards");

    if (view) {
        view->setViewMode(isList ? InstanceViewMode::CompactList : InstanceViewMode::Cards);
    }
    if (m_viewCardsBtn) {
        m_viewCardsBtn->setChecked(!isList);
    }
    if (m_viewListBtn) {
        m_viewListBtn->setChecked(isList);
    }
    if (saveSetting) {
        APPLICATION->settings()->set(QStringLiteral("InstanceViewMode"), canonical);
    }
}

void MainWindow::chooseInstanceCoverImage()
{
    if (!m_selectedInstance) {
        return;
    }
    const QString filePath =
        QFileDialog::getOpenFileName(this, tr("Choose Instance Cover Image"), QString(), tr("Images (*.png *.jpg *.jpeg *.webp *.bmp)"));
    if (filePath.isEmpty()) {
        return;
    }
    if (!m_selectedInstance->setCoverImageFromFile(filePath)) {
        CustomMessageBox::selectable(this, tr("Set Cover Image"), tr("Could not load the selected image file."), QMessageBox::Warning)
            ->exec();
        return;
    }
    if (view) {
        view->viewport()->update();
    }
    updateContextBar();
}

void MainWindow::removeInstanceCoverImage()
{
    if (!m_selectedInstance) {
        return;
    }
    m_selectedInstance->clearCoverImage();
    if (view) {
        view->viewport()->update();
    }
    updateContextBar();
}

void MainWindow::refreshShellIcons()
{
    if (m_navHomeBtn)
        m_navHomeBtn->setIcon(QIcon::fromTheme(QStringLiteral("home")));
    if (m_navAddBtn)
        m_navAddBtn->setIcon(QIcon::fromTheme(QStringLiteral("plus")));
    if (m_navMigrateBtn)
        m_navMigrateBtn->setIcon(QIcon::fromTheme(QStringLiteral("export")));
    if (m_navFoldersBtn)
        m_navFoldersBtn->setIcon(QIcon::fromTheme(QStringLiteral("viewfolder")));
    if (m_navSettingsBtn)
        m_navSettingsBtn->setIcon(QIcon::fromTheme(QStringLiteral("settings")));
    if (m_navMoreBtn)
        m_navMoreBtn->setIcon(QIcon::fromTheme(QStringLiteral("about")));
    if (m_ctxEditBtn)
        m_ctxEditBtn->setIcon(QIcon::fromTheme(QStringLiteral("instance-settings")));
    if (m_ctxFolderBtn)
        m_ctxFolderBtn->setIcon(QIcon::fromTheme(QStringLiteral("viewfolder")));
    if (m_actionSetCover)
        m_actionSetCover->setIcon(QIcon::fromTheme(QStringLiteral("screenshots")));
    if (m_actionRemoveCover)
        m_actionRemoveCover->setIcon(QIcon::fromTheme(QStringLiteral("delete")));
    const QColor iconTint = palette().color(QPalette::WindowText);
    if (m_viewCardsBtn)
        m_viewCardsBtn->setIcon(makeViewModeIcon(true, iconTint));
    if (m_viewListBtn)
        m_viewListBtn->setIcon(makeViewModeIcon(false, iconTint));
    updateSidebarAccount();
    updateContextBar();
    view->viewport()->update();
}

void MainWindow::quickAddOfflineAccount()
{
    ChooseOfflineNameDialog dialog(tr("Please enter your desired username to add your offline account."), this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    if (const MinecraftAccountPtr account = MinecraftAccount::createOffline(dialog.getUsername())) {
        account->login()->start();
        auto* accounts = APPLICATION->accounts();
        accounts->addAccount(account);
        accounts->setDefaultAccount(account);
    }
}

void MainWindow::quickAddMicrosoftAccount()
{
    if (!(APPLICATION->capabilities() & Application::SupportsMSA)) {
        auto reply = CustomMessageBox::selectable(
                         this, tr("Microsoft Login Not Configured"),
                         tr("This build does not include a bundled Microsoft Client ID.\n\n"
                            "You can either add your own Microsoft Azure Client ID in Settings -> APIs, "
                            "or create an Offline Account right away.\n\n"
                            "Would you like to open API settings now?"),
                         QMessageBox::Information, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                         ->exec();
        if (reply == QMessageBox::Yes) {
            APPLICATION->ShowGlobalSettings(this, "apis");
        }
        return;
    }

    auto account = MSALoginDialog::newAccount(this);
    if (account) {
        auto* accounts = APPLICATION->accounts();
        accounts->addAccount(account);
        accounts->setDefaultAccount(account);
    }
}

void MainWindow::quickAddYggdrasilAccount()
{
    auto account = YggdrasilLoginDialog::newAccount(this);
    if (account) {
        auto* accounts = APPLICATION->accounts();
        accounts->addAccount(account);
        accounts->setDefaultAccount(account);
    }
}

void MainWindow::openLauncherMigration()
{
    LauncherMigrationDialog dialog(this);
    dialog.exec();
    updateInstanceCount();
}

void MainWindow::openDefenderDialog()
{
    DefenderDialog dialog(this);
    dialog.exec();
    updateDefenderBadge(SpectralisDefender::instance().alertCount());
}

void MainWindow::updateDefenderBadge(int count)
{
    if (!m_defenderBtn) {
        return;
    }
    if (!SpectralisDefender::instance().isEnabled() || count <= 0) {
        m_defenderBtn->setVisible(false);
        return;
    }
    m_defenderBtn->setText(tr("⚠ Defender (%1)").arg(count));
    m_defenderBtn->setToolTip(tr("Spectralis Defender detected %n unusual outgoing destination(s). Click to review.", "", count));
    m_defenderBtn->setVisible(true);
}

void MainWindow::updateContextBar()
{
    if (!m_contextBar) {
        return;
    }
    if (!m_selectedInstance) {
        m_contextBar->setVisible(false);
        return;
    }

    m_contextBar->setVisible(true);
    m_ctxIconLabel->setPixmap(APPLICATION->icons()->getIcon(m_selectedInstance->iconKey()).pixmap(34, 34));
    m_ctxNameLabel->setText(m_selectedInstance->name());
    m_ctxSubLabel->setText(m_selectedInstance->getStatusbarDescription());

    const bool running = m_selectedInstance->isRunning();
    if (running) {
        m_ctxLaunchBtn->setText(tr("Kill"));
        m_ctxLaunchBtn->setIcon(QIcon::fromTheme(QStringLiteral("stop")));
        m_ctxLaunchBtn->setProperty("accent", false);
        m_ctxLaunchBtn->setProperty("danger", true);
        m_ctxLaunchBtn->setEnabled(true);
    } else {
        m_ctxLaunchBtn->setText(tr("Play"));
        m_ctxLaunchBtn->setIcon(QIcon::fromTheme(QStringLiteral("play")));
        m_ctxLaunchBtn->setProperty("danger", false);
        m_ctxLaunchBtn->setProperty("accent", true);
        m_ctxLaunchBtn->setEnabled(m_selectedInstance->canLaunch() && m_selectedInstance->launchController() == nullptr);
    }
    m_ctxLaunchBtn->style()->unpolish(m_ctxLaunchBtn);
    m_ctxLaunchBtn->style()->polish(m_ctxLaunchBtn);

    m_ctxEditBtn->setEnabled(m_selectedInstance->canEdit());
    m_ctxLaunchMenuBtn->setMenu(ui->actionLaunchInstance->menu());
    if (m_actionQuickJoinServer) {
        const QString addr = m_selectedInstance ? m_selectedInstance->quickPlayServerAddress() : QString();
        const bool canJoin = !addr.isEmpty() && m_selectedInstance && !m_selectedInstance->isRunning();
        m_actionQuickJoinServer->setVisible(!addr.isEmpty());
        m_actionQuickJoinServer->setEnabled(canJoin);
        if (!addr.isEmpty()) {
            m_actionQuickJoinServer->setText(tr("Join Server (%1)").arg(addr));
        }
    }
    if (m_actionSetCover) {
        m_actionSetCover->setEnabled(m_selectedInstance != nullptr);
    }
    if (m_actionRemoveCover) {
        m_actionRemoveCover->setVisible(m_selectedInstance && !m_selectedInstance->coverImagePath().isEmpty());
    }
}

// macOS always has a native menu bar, so these fixes are not applicable
// Other systems may or may not have a native menu bar (most do not - it seems like only Ubuntu Unity does)
#ifndef Q_OS_MACOS
void MainWindow::keyReleaseEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Alt && !APPLICATION->settings()->get("MenuBarInsteadOfToolBar").toBool())
        ui->menuBar->setVisible(!ui->menuBar->isVisible());
    else
        QMainWindow::keyReleaseEvent(event);
}
#endif

void MainWindow::retranslateUi()
{
    if (m_selectedInstance) {
        m_statusLeft->setText(m_selectedInstance->getStatusbarDescription());
    } else {
        m_statusLeft->setText(tr("No instance selected"));
        m_nameLabel->setText(tr("No Instance Selected"));
    }

    ui->retranslateUi(this);

    MinecraftAccountPtr defaultAccount = APPLICATION->accounts()->defaultAccount();
    if (defaultAccount) {
        auto profileLabel = profileInUseFilter(defaultAccount->displayName(), defaultAccount->isInUse());
        ui->actionAccountsButton->setText(profileLabel);
    }

    m_changeIconButton->setToolTip(ui->actionChangeInstIcon->toolTip());

    // replace the %1 with the launcher display name in some actions
    if (helpMenuButton->toolTip().contains("%1"))
        helpMenuButton->setToolTip(helpMenuButton->toolTip().arg(BuildConfig.LAUNCHER_DISPLAYNAME));

    for (auto action : ui->helpMenu->actions()) {
        if (action->text().contains("%1"))
            action->setText(action->text().arg(BuildConfig.LAUNCHER_DISPLAYNAME));
        if (action->toolTip().contains("%1"))
            action->setToolTip(action->toolTip().arg(BuildConfig.LAUNCHER_DISPLAYNAME));
    }

    if (m_libraryTitleLabel)
        m_libraryTitleLabel->setText(tr("Library"));
    if (m_searchEdit)
        m_searchEdit->setPlaceholderText(tr("Search instances..."));
    if (m_sortCombo) {
        m_sortCombo->setItemText(0, tr("Sort: Name"));
        m_sortCombo->setItemText(1, tr("Sort: Last Played"));
        m_sortCombo->setItemText(2, tr("Sort: Playtime"));
    }
    if (m_viewCardsBtn) {
        m_viewCardsBtn->setText(tr("Cards"));
        m_viewCardsBtn->setToolTip(tr("Large Cards View"));
    }
    if (m_viewListBtn) {
        m_viewListBtn->setText(tr("List"));
        m_viewListBtn->setToolTip(tr("Compact List View"));
    }
    if (m_actionQuickJoinServer) {
        const QString addr = m_selectedInstance ? m_selectedInstance->quickPlayServerAddress() : QString();
        m_actionQuickJoinServer->setText(addr.isEmpty() ? tr("Join Server") : tr("Join Server (%1)").arg(addr));
    }
    if (m_actionSetCover)
        m_actionSetCover->setText(tr("Set Cover Image..."));
    if (m_actionRemoveCover)
        m_actionRemoveCover->setText(tr("Remove Cover Image"));
    if (m_navHomeBtn)
        m_navHomeBtn->setToolTip(tr("Library"));
    if (m_navAddBtn)
        m_navAddBtn->setToolTip(tr("Add Instance"));
    if (m_navMigrateBtn)
        m_navMigrateBtn->setToolTip(tr("Import from Other Launchers"));
    updateDefenderBadge(SpectralisDefender::instance().alertCount());
    if (m_navFoldersBtn)
        m_navFoldersBtn->setToolTip(tr("Folders"));
    if (m_navSettingsBtn)
        m_navSettingsBtn->setToolTip(tr("Settings"));
    if (m_navMoreBtn)
        m_navMoreBtn->setToolTip(tr("More & Help"));
    if (m_ctxEditBtn)
        m_ctxEditBtn->setText(tr("Edit"));
    if (m_ctxFolderBtn)
        m_ctxFolderBtn->setText(tr("Folder"));
    if (m_ctxMoreBtn)
        m_ctxMoreBtn->setText(tr("More"));
    updateSidebarAccount();
    updateContextBar();
}

MainWindow::~MainWindow() {}

QMenu* MainWindow::createPopupMenu()
{
    QMenu* filteredMenu = QMainWindow::createPopupMenu();
    filteredMenu->removeAction(ui->mainToolBar->toggleViewAction());

    filteredMenu->addAction(ui->actionToggleStatusBar);
    filteredMenu->addAction(ui->actionLockToolbars);

    return filteredMenu;
}
void MainWindow::setStatusBarVisibility(bool state)
{
    statusBar()->setVisible(state);
    APPLICATION->settings()->set("StatusBarVisible", state);
}
void MainWindow::lockToolbars(bool state)
{
    ui->mainToolBar->setMovable(!state);
    ui->instanceToolBar->setMovable(!state);
    ui->newsToolBar->setMovable(!state);
    APPLICATION->settings()->set("ToolbarsLocked", state);
}

void MainWindow::konamiTriggered()
{
    QString gradient =
        " stop:0 rgba(125, 0, 0, 255), stop:0.166 rgba(125, 125, 0, 255), stop:0.333 rgba(0, 125, 0, 255), stop:0.5 rgba(0, 125, 125, "
        "255), stop:0.666 rgba(0, 0, 125, 255), stop:0.833 rgba(125, 0, 125, 255), stop:1 rgba(125, 0, 0, 255));";
    QString stylesheet = "background-color: qlineargradient(spread:pad, x1:0, y1:0, x2:1, y2:0," + gradient;
    if (ui->mainToolBar->styleSheet() == stylesheet) {
        ui->mainToolBar->setStyleSheet("");
        ui->instanceToolBar->setStyleSheet("");
        ui->centralWidget->setStyleSheet("");
        ui->newsToolBar->setStyleSheet("");
        ui->statusBar->setStyleSheet("");
        qDebug() << "Super Secret Mode DEACTIVATED!";
    } else {
        ui->mainToolBar->setStyleSheet(stylesheet);
        ui->instanceToolBar->setStyleSheet("background-color: qlineargradient(spread:pad, x1:0, y1:0, x2:0, y2:1," + gradient);
        ui->centralWidget->setStyleSheet("background-color: qlineargradient(spread:pad, x1:0, y1:0, x2:1, y2:1," + gradient);
        ui->newsToolBar->setStyleSheet(stylesheet);
        ui->statusBar->setStyleSheet(stylesheet);
        qDebug() << "Super Secret Mode ACTIVATED!";
    }
}

void MainWindow::showInstanceContextMenu(const QPoint& pos)
{
    auto* menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    QList<QAction*> actions;

    auto* actionSep = new QAction("", menu);
    actionSep->setSeparator(true);

    bool onInstance = view->indexAt(pos).isValid();
    if (onInstance) {
        // reuse the file menu actions
        actions = ui->fileMenu->actions();

        // remove the add instance action, launcher settings action and close action
        actions.removeFirst();
        actions.removeLast();
        actions.removeLast();

        if (m_actionQuickJoinServer && m_selectedInstance && !m_selectedInstance->quickPlayServerAddress().isEmpty()) {
            actions.prepend(m_actionQuickJoinServer);
        }
        if (m_actionRemoveCover && m_selectedInstance && !m_selectedInstance->coverImagePath().isEmpty()) {
            actions.prepend(m_actionRemoveCover);
        }
        if (m_actionSetCover) {
            actions.prepend(m_actionSetCover);
        }
        actions.prepend(ui->actionChangeInstIcon);
        actions.prepend(ui->actionRenameInstance);

        // add header
        actions.prepend(actionSep);
        auto* actionVoid = new QAction(m_selectedInstance->name(), menu);
        actionVoid->setEnabled(false);
        actions.prepend(actionVoid);
    } else {
        auto group = view->groupNameAt(pos);

        auto* actionVoid = new QAction(group.isNull() ? BuildConfig.LAUNCHER_DISPLAYNAME : group, menu);
        actionVoid->setEnabled(false);

        auto* actionCreateInstance = new QAction(tr("&Create instance"), menu);
        actionCreateInstance->setToolTip(ui->actionAddInstance->toolTip());
        if (!group.isNull()) {
            QVariantMap instanceActionData;
            instanceActionData["group"] = group;
            actionCreateInstance->setData(instanceActionData);
        }

        connect(actionCreateInstance, &QAction::triggered, this, &MainWindow::on_actionAddInstance_triggered);

        actions.prepend(actionSep);
        actions.prepend(actionVoid);
        actions.append(actionCreateInstance);
        if (!group.isNull()) {
            auto* actionDeleteGroup = new QAction(tr("&Delete group"), menu);
            connect(actionDeleteGroup, &QAction::triggered, this, [this, group] { deleteGroup(group); });
            actions.append(actionDeleteGroup);

            auto* actionRenameGroup = new QAction(tr("&Rename group"), menu);
            connect(actionRenameGroup, &QAction::triggered, this, [this, group] { renameGroup(group); });
            actions.append(actionRenameGroup);

            QAction* actionChangeGroupIcon = new QAction(tr("Change group &icon"), this);
            connect(actionChangeGroupIcon, &QAction::triggered, this, [this, group] { setGroupIcon(group); });
            actions.append(actionChangeGroupIcon);

            if (!APPLICATION->instances()->getGroupIconKey(group).isEmpty()) {
                QAction* actionRemoveGroupIcon = new QAction(tr("Delete &group icon"), this);
                connect(actionRemoveGroupIcon, &QAction::triggered, this, [this, group] { removeGroupIcon(group); });
                actions.append(actionRemoveGroupIcon);
            }
        }
    }
    menu->addActions(actions);
    menu->popup(view->mapToGlobal(pos));
}

void MainWindow::updateMainToolBar()
{
    ui->menuBar->setVisible(APPLICATION->settings()->get("MenuBarInsteadOfToolBar").toBool());
    ui->mainToolBar->setVisible(false);
}

void MainWindow::updateLaunchButton()
{
    QMenu* launchMenu = ui->actionLaunchInstance->menu();
    if (launchMenu)
        launchMenu->clear();
    else
        launchMenu = new QMenu(this);
    if (m_selectedInstance)
        m_selectedInstance->populateLaunchMenu(launchMenu);
    ui->actionLaunchInstance->setMenu(launchMenu);
    if (m_ctxLaunchMenuBtn) {
        m_ctxLaunchMenuBtn->setMenu(launchMenu);
    }
}

void MainWindow::updateThemeMenu()
{
    QMenu* themeMenu = ui->actionChangeTheme->menu();

    if (themeMenu) {
        themeMenu->clear();
    } else {
        themeMenu = new QMenu(this);
    }

    auto themes = APPLICATION->themeManager()->getValidApplicationThemes();

    QActionGroup* themesGroup = new QActionGroup(this);

    for (auto* theme : themes) {
        QAction* themeAction = themeMenu->addAction(theme->name());

        themeAction->setCheckable(true);
        if (APPLICATION->settings()->get("ApplicationTheme").toString() == theme->id()) {
            themeAction->setChecked(true);
        }
        themeAction->setActionGroup(themesGroup);

        connect(themeAction, &QAction::triggered, this, [this, id = theme->id()]() {
            APPLICATION->themeManager()->setApplicationTheme(id);
            APPLICATION->settings()->set("ApplicationTheme", id);
            refreshShellIcons();
        });
    }

    ui->actionChangeTheme->setMenu(themeMenu);
}

void MainWindow::repopulateAccountsMenu()
{
    ui->accountsMenu->clear();

    // NOTE: this is done so the accounts button text is not set to the accounts menu title
    QMenu* accountsButtonMenu = ui->actionAccountsButton->menu();
    if (accountsButtonMenu) {
        accountsButtonMenu->clear();
    } else {
        accountsButtonMenu = new QMenu(this);
        ui->actionAccountsButton->setMenu(accountsButtonMenu);
    }

    auto accounts = APPLICATION->accounts();
    MinecraftAccountPtr defaultAccount = accounts->defaultAccount();

    bool canChangeSkin = defaultAccount && (defaultAccount->accountType() == AccountType::MSA) && !defaultAccount->isActive();
    ui->actionManageSkins->setEnabled(canChangeSkin);

    QString active_profileId = "";
    if (defaultAccount) {
        // this can be called before accountMenuButton exists
        if (ui->actionAccountsButton) {
            auto profileLabel = profileInUseFilter(defaultAccount->displayName(), defaultAccount->isInUse());
            ui->actionAccountsButton->setText(profileLabel);
        }
    }

    QActionGroup* accountsGroup = new QActionGroup(this);

    if (accounts->count() <= 0) {
        ui->actionNoAccountsAdded->setEnabled(false);
        ui->accountsMenu->addAction(ui->actionNoAccountsAdded);
    } else {
        // TODO: Nicer way to iterate?
        for (int i = 0; i < accounts->count(); i++) {
            MinecraftAccountPtr account = accounts->at(i);
            auto profileLabel = profileInUseFilter(account->displayName(), account->isInUse());
            QAction* action = new QAction(profileLabel, this);
            action->setData(i);
            action->setCheckable(true);
            action->setActionGroup(accountsGroup);
            if (defaultAccount == account) {
                action->setChecked(true);
            }

            account->ensureSkinCached();
            action->setIcon(QIcon(account->getAvatarPixmap(24)));

            const int highestNumberKey = 9;
            if (i < highestNumberKey) {
                action->setShortcut(QKeySequence(tr("Ctrl+%1").arg(i + 1)));
            }

            ui->accountsMenu->addAction(action);
            connect(action, &QAction::triggered, this, &MainWindow::changeActiveAccount);
        }
    }

    ui->accountsMenu->addSeparator();

    ui->actionNoDefaultAccount->setData(-1);
    ui->actionNoDefaultAccount->setChecked(!defaultAccount);
    ui->actionNoDefaultAccount->setActionGroup(accountsGroup);

    ui->accountsMenu->addAction(ui->actionNoDefaultAccount);

    connect(ui->actionNoDefaultAccount, &QAction::triggered, this, &MainWindow::changeActiveAccount);

    ui->accountsMenu->addSeparator();
    auto* addOfflineAct = ui->accountsMenu->addAction(QIcon::fromTheme(QStringLiteral("plus")), tr("Add Offline Account..."));
    connect(addOfflineAct, &QAction::triggered, this, &MainWindow::quickAddOfflineAccount);
    auto* addMsAct = ui->accountsMenu->addAction(QIcon::fromTheme(QStringLiteral("accounts")), tr("Add Microsoft Account..."));
    connect(addMsAct, &QAction::triggered, this, &MainWindow::quickAddMicrosoftAccount);
    auto* addYggAct = ui->accountsMenu->addAction(QIcon::fromTheme(QStringLiteral("server")), tr("Add Ely.by / Server Account..."));
    connect(addYggAct, &QAction::triggered, this, &MainWindow::quickAddYggdrasilAccount);
    ui->accountsMenu->addSeparator();
    ui->accountsMenu->addAction(ui->actionManageSkins);
    ui->accountsMenu->addAction(ui->actionManageAccounts);

    accountsButtonMenu->addActions(ui->accountsMenu->actions());
    if (m_navAccountBtn) {
        m_navAccountBtn->setMenu(accountsButtonMenu);
    }
}

void MainWindow::updatesAllowedChanged(bool allowed)
{
    if (!APPLICATION->updaterEnabled()) {
        return;
    }
    ui->actionCheckUpdate->setEnabled(allowed);
}

/*
 * Assumes the sender is a QAction
 */
void MainWindow::changeActiveAccount()
{
    QAction* sAction = (QAction*)sender();

    // Profile's associated Mojang username
    if (sAction->data().typeId() != QMetaType::Int)
        return;

    QVariant action_data = sAction->data();
    bool valid = false;
    int index = action_data.toInt(&valid);
    if (!valid) {
        index = -1;
    }
    auto accounts = APPLICATION->accounts();
    accounts->setDefaultAccount(index == -1 ? nullptr : accounts->at(index));
    defaultAccountChanged();
}

void MainWindow::defaultAccountChanged()
{
    repopulateAccountsMenu();

    MinecraftAccountPtr account = APPLICATION->accounts()->defaultAccount();

    // FIXME: this needs adjustment for MSA
    if (account && account->profileName() != "") {
        auto profileLabel = profileInUseFilter(account->displayName(), account->isInUse());
        ui->actionAccountsButton->setText(profileLabel);
        auto face = account->getFace();
        if (face.isNull()) {
            ui->actionAccountsButton->setIcon(QIcon::fromTheme("noaccount"));
        } else {
            ui->actionAccountsButton->setIcon(face);
        }
        updateSidebarAccount();
        return;
    }

    // Set the icon to the "no account" icon.
    ui->actionAccountsButton->setIcon(QIcon::fromTheme("noaccount"));
    ui->actionAccountsButton->setText(tr("Accounts"));
    updateSidebarAccount();
}

bool MainWindow::eventFilter(QObject* obj, QEvent* ev)
{
    if (obj == view) {
        if (ev->type() == QEvent::KeyPress) {
            secretEventFilter->input(ev);
            QKeyEvent* keyEvent = static_cast<QKeyEvent*>(ev);
            switch (keyEvent->key()) {
                    /*
                case Qt::Key_Enter:
                case Qt::Key_Return:
                    activateInstance(m_selectedInstance);
                    return true;
                    */
                case Qt::Key_Delete:
                    on_actionDeleteInstance_triggered();
                    return true;
                case Qt::Key_F5:
                    refreshInstances();
                    return true;
                case Qt::Key_F2:
                    on_actionRenameInstance_triggered();
                    return true;
                default:
                    break;
            }
        }
    }
    return QMainWindow::eventFilter(obj, ev);
}

void MainWindow::updateNewsLabel()
{
    if (m_newsChecker->isLoadingNews()) {
        newsLabel->setText(tr("Loading news..."));
        newsLabel->setEnabled(false);
        ui->actionMoreNews->setVisible(false);
    } else {
        QList<NewsEntryPtr> entries = m_newsChecker->getNewsEntries();
        if (entries.length() > 0) {
            newsLabel->setText(entries[0]->title);
            newsLabel->setEnabled(true);
            ui->actionMoreNews->setVisible(true);
        } else {
            newsLabel->setText(tr("No news available."));
            newsLabel->setEnabled(false);
            ui->actionMoreNews->setVisible(false);
        }
    }
}

void MainWindow::onCatToggled(bool state)
{
    setCatBackground(state);
    APPLICATION->settings()->set("TheCat", state);
}

void MainWindow::setCatBackground(bool enabled)
{
    view->setPaintCat(enabled);
    view->viewport()->repaint();
}

void MainWindow::updateCatState()
{
    SettingsObject* settings = APPLICATION->settings();
    const bool catEnabled = settings->get("EnableCat").toBool();
    bool catVisible = settings->get("TheCat").toBool();
    if (!catEnabled && catVisible) {
        settings->set("TheCat", false);
        catVisible = false;
    }

    ui->actionCAT->setVisible(catEnabled);
    ui->actionCAT->setChecked(catVisible);
    setCatBackground(catVisible);
}

void MainWindow::runModalTask(Task* task)
{
    connect(task, &Task::failed, this,
            [this](QString reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show(); });
    connect(task, &Task::succeeded, this, [this, task]() {
        QStringList warnings = task->warnings();
        if (warnings.count()) {
            CustomMessageBox::selectable(this, tr("Warnings"), warnings.join('\n'), QMessageBox::Warning)->show();
        }
    });
    ProgressDialog loadDialog(this);
    loadDialog.showSkipButton();
    loadDialog.execWithTask(task);
}

void MainWindow::instanceFromInstanceTask(InstanceTask* rawTask)
{
    unique_qobject_ptr<Task> task(APPLICATION->instances()->wrapInstanceTask(rawTask));
    runModalTask(task.get());
}

void MainWindow::on_actionCopyInstance_triggered()
{
    if (!m_selectedInstance)
        return;

    CopyInstanceDialog copyInstDlg(m_selectedInstance, this);
    if (!copyInstDlg.exec())
        return;

    auto copyTask = new InstanceCopyTask(m_selectedInstance, copyInstDlg.getChosenOptions());
    copyTask->setName(copyInstDlg.instName());
    copyTask->setGroup(copyInstDlg.instGroup());
    copyTask->setIcon(copyInstDlg.iconKey());
    unique_qobject_ptr<Task> task(APPLICATION->instances()->wrapInstanceTask(copyTask));
    runModalTask(task.get());
}

void MainWindow::addInstance(const QString& url, const QMap<QString, QString>& extra_info)
{
    QString groupName;
    do {
        QObject* obj = sender();
        if (!obj)
            break;
        QAction* action = qobject_cast<QAction*>(obj);
        if (!action)
            break;
        auto map = action->data().toMap();
        if (!map.contains("group"))
            break;
        groupName = map["group"].toString();
    } while (0);

    if (groupName.isEmpty()) {
        groupName = APPLICATION->settings()->get("LastUsedGroupForNewInstance").toString();
    }

    NewInstanceDialog newInstDlg(groupName, url, extra_info, this);
    if (!newInstDlg.exec())
        return;

    APPLICATION->settings()->set("LastUsedGroupForNewInstance", newInstDlg.instGroup());
    APPLICATION->settings()->set("LastUsedInstDirForNewInstance", newInstDlg.instDir());

    const bool wantsOpt = newInstDlg.wantsOptimizationPack();
    InstanceTask* creationTask = newInstDlg.extractTask();
    if (creationTask) {
        QString createdId;
        QMetaObject::Connection selectConn;
        if (wantsOpt) {
            selectConn = connect(APPLICATION->instances(), &InstanceList::instanceSelectRequest, this,
                                 [&createdId](const QString& id) { createdId = id; });
        }
        instanceFromInstanceTask(creationTask);
        if (wantsOpt) {
            disconnect(selectConn);
            if (!createdId.isEmpty()) {
                if (auto* mcInst = dynamic_cast<MinecraftInstance*>(APPLICATION->instances()->getInstanceById(createdId))) {
                    auto* profile = mcInst->getPackProfile();
                    if (profile && !profile->getModLoaders().has_value()) {
                        const auto resp = CustomMessageBox::selectable(
                                              this, tr("Missing Mod Loader"),
                                              tr("You need to install a compatible mod loader before installing optimization mods. Would "
                                                 "you like to do so now?"),
                                              QMessageBox::Question, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes)
                                              ->exec();
                        if (resp == QMessageBox::Yes) {
                            InstallLoaderDialog loaderDlg(profile, QString(), this);
                            loaderDlg.exec();
                        }
                    }
                    if (profile && profile->getModLoaders().has_value()) {
                        OptimizationPackDialog optDlg(mcInst, this);
                        optDlg.exec();
                    }
                }
            }
        }
    }
}

void MainWindow::on_actionAddInstance_triggered()
{
    addInstance();
}

void MainWindow::processURLs(QList<QUrl> urls)
{
    // NOTE: This loop only processes one dropped file!
    for (auto& url : urls) {
        if (url.isEmpty() || url.toString().trimmed().isEmpty())
            continue;

        qDebug() << "Processing" << url;

        // The isLocalFile() check below doesn't work as intended without an explicit scheme.
        if (url.scheme().isEmpty())
            url.setScheme("file");

        ModPlatform::IndexedVersion version;
        QMap<QString, QString> extra_info;
        QUrl local_url;
        if (!url.isLocalFile()) {  // download the remote resource and identify
            if (url.scheme().compare("modrinth", Qt::CaseInsensitive) == 0) {
                const auto packId = ModrinthAPI::getModpackIdFromUrl(url);
                if (!packId.isEmpty()) {
                    extra_info.insert("pack_id", packId);
                    addInstance(url.toString(), extra_info);
                } else {
                    CustomMessageBox::selectable(
                        this, tr("Error"),
                        tr("Unsupported Modrinth link.\n\n%1 currently only supports modpack links such as "
                           "modrinth://modpack/fabulously-optimized.")
                            .arg(BuildConfig.LAUNCHER_DISPLAYNAME),
                        QMessageBox::Critical)
                        ->show();
                }
                continue;
            }

            const bool isExternalURLImport = (url.host().toLower() == "import") || (url.path().startsWith("/import", Qt::CaseInsensitive));

            QUrl dl_url;
            if (url.scheme() == "curseforge" || (url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME && url.host() == "install")) {
                // need to find the download link for the modpack / resource
                // format of url curseforge://install?addonId=IDHERE&fileId=IDHERE
                // format of url binaryname://install?platform=curseforge&addonId=IDHERE&fileId=IDHERE
                QUrlQuery query(url);

                // check if this is a binaryname:// url
                if (url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME) {
                    // check this is an curseforge platform request
                    if (query.queryItemValue("platform").toLower() != "curseforge") {
                        qDebug() << "Invalid mod distribution platform:" << query.queryItemValue("platform");
                        continue;
                    }
                }

                if (query.allQueryItemValues("addonId").isEmpty() || query.allQueryItemValues("fileId").isEmpty()) {
                    qDebug() << "Invalid curseforge link:" << url;
                    continue;
                }

                auto addonId = query.allQueryItemValues("addonId")[0];
                auto fileId = query.allQueryItemValues("fileId")[0];

                extra_info.insert("pack_id", addonId);
                extra_info.insert("pack_version_id", fileId);

                auto [job, array] = FlameAPI::getFile(addonId, fileId);

                connect(job.get(), &Task::failed, this, [this](const QString& reason) {
                    CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show();
                });
                connect(job.get(), &Task::succeeded, this, [this, array, addonId, fileId, &dl_url, &version] {
                    qDebug() << "Returned CFURL Json:\n" << array->toStdString().c_str();
                    auto doc = Json::requireDocument(*array);
                    if (!doc) {
                        CustomMessageBox::selectable(this, tr("Error"), doc.error(), QMessageBox::Critical)->show();
                        return;
                    }
                    auto data = doc->object()["data"].toObject();
                    // No way to find out if it's a mod or a modpack before here
                    // And also we need to check if it ends with .zip, instead of any better way
                    auto versionRes = FlameMod::loadIndexedPackVersion(data);
                    if (!versionRes) {
                        CustomMessageBox::selectable(this, tr("Error"), versionRes.error(), QMessageBox::Critical)->show();
                        return;
                    }
                    version = versionRes.value();
                    auto fileName = version.fileName;

                    // Have to use ensureString then use QUrl to get proper url encoding
                    dl_url = QUrl(version.downloadUrl);
                    if (!dl_url.isValid()) {
                        CustomMessageBox::selectable(
                            this, tr("Error"),
                            tr("The modpack, mod, or resource %1 is blocked for third-parties! Please download it manually.").arg(fileName),
                            QMessageBox::Critical)
                            ->show();
                        return;
                    }
                });

                {  // drop stack
                    ProgressDialog dlUrlDialod(this);
                    dlUrlDialod.showSkipButton();
                    dlUrlDialod.execWithTask(job.get());
                }

            } else if (url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME && !isExternalURLImport) {
                QVariantMap receivedData;
                const QUrlQuery query(url.query());
                const auto items = query.queryItems();
                for (auto it = items.begin(), end = items.end(); it != end; ++it)
                    receivedData.insert(it->first, it->second);
                emit APPLICATION->oauthReplyRecieved(receivedData);
                continue;
            } else if ((url.scheme() == "prismlauncher" || url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME) && isExternalURLImport) {
                // PrismLauncher URL protocol modpack import
                // works for any prism fork
                // preferred import format: prismlauncher://import?url=ENCODED
                const auto host = url.host().toLower();
                const auto path = url.path();

                QString encodedTarget;

                {
                    QUrlQuery query(url);
                    const auto values = query.allQueryItemValues("url");
                    if (!values.isEmpty()) {
                        encodedTarget = values.first();
                    }
                }

                // alternative import format: prismlauncher://import/ENCODED
                if (encodedTarget.isEmpty()) {
                    QString p = path;

                    if (p.startsWith("/import/", Qt::CaseInsensitive)) {
                        p = p.mid(QString("/import/").size());
                    } else if (host == "import" && p.startsWith("/")) {
                        p = p.mid(1);
                    }

                    if (!p.isEmpty() && p != "/import") {
                        encodedTarget = p;
                    }
                }

                if (encodedTarget.isEmpty()) {
                    CustomMessageBox::selectable(this, tr("Error"), tr("Invalid import link: missing 'url' parameter."),
                                                 QMessageBox::Critical)
                        ->show();
                    continue;
                }

                const QString decodedStr = QUrl::fromPercentEncoding(encodedTarget.toUtf8()).trimmed();

                QUrl target = QUrl::fromUserInput(decodedStr);

                // Validate: only allow http(s)
                if (!target.isValid() || (target.scheme() != "https" && target.scheme() != "http")) {
                    CustomMessageBox::selectable(this, tr("Error"), tr("Invalid import link: URL must be http(s)."), QMessageBox::Critical)
                        ->show();
                    continue;
                }

                const auto res = QMessageBox::question(
                    this, tr("Install modpack"),
                    tr("Do you want to download and import a modpack from:\n%1\n\nURL:\n%2").arg(target.host(), target.toString()),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
                if (res != QMessageBox::Yes) {
                    continue;
                }

                dl_url = target;
            } else {
                dl_url = url;
            }

            if (!dl_url.isValid()) {
                continue;  // no valid url to download this resource
            }

            const QString path = dl_url.host() + '/' + dl_url.path();
            auto entry = APPLICATION->metacache()->resolveEntry("general", path);
            entry->setStale(true);
            auto dl_job = unique_qobject_ptr<NetJob>(new NetJob(tr("Modpack download"), APPLICATION->network()));
            dl_job->addNetAction(Net::ApiRequest::makeCached(dl_url, entry));
            auto archivePath = entry->getFullPath();

            bool dl_success = false;
            connect(dl_job.get(), &Task::failed, this,
                    [this](QString reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show(); });
            connect(dl_job.get(), &Task::succeeded, this, [&dl_success] { dl_success = true; });

            {  // drop stack
                ProgressDialog dlUrlDialod(this);
                dlUrlDialod.showSkipButton();
                dlUrlDialod.execWithTask(dl_job.get());
            }

            if (!dl_success) {
                continue;  // no local file to identify
            }
            local_url = QUrl::fromLocalFile(archivePath);

        } else {
            local_url = url;
        }

        auto localFileName = QDir::toNativeSeparators(local_url.toLocalFile());
        QFileInfo localFileInfo(localFileName);

        if (localFileName.isEmpty() || !localFileInfo.exists()) {
            qDebug() << "Ignoring invalid path" << localFileName;
            continue;
        }

        auto type = ResourceUtils::identify(localFileInfo);

        if (ModPlatform::ResourceTypeUtils::g_VALID_RESOURCES.count(type) == 0) {  // probably instance/modpack
            addInstance(localFileName, extra_info);
            continue;
        }

        if (APPLICATION->instances()->count() <= 0) {
            CustomMessageBox::selectable(this, tr("No instance!"),
                                         tr("No instance available to add the resource to.\nPlease create a new instance before "
                                            "attempting to install this resource again."),
                                         QMessageBox::Critical)
                ->show();
            continue;
        }
        ImportResourceDialog dlg(localFileName, type, this);

        if (dlg.exec() != QDialog::Accepted)
            continue;

        qDebug() << "Adding resource" << localFileName << "to" << dlg.selectedInstanceKey;

        auto inst = APPLICATION->instances()->getInstanceById(dlg.selectedInstanceKey);
        auto minecraftInst = inst;

        switch (type) {
            case ModPlatform::ResourceType::ResourcePack:
                minecraftInst->resourcePackList()->installResourceWithFlameMetadata(localFileName, version);
                break;
            case ModPlatform::ResourceType::TexturePack:
                minecraftInst->texturePackList()->installResourceWithFlameMetadata(localFileName, version);
                break;
            case ModPlatform::ResourceType::DataPack:
                qWarning() << "Importing of Data Packs not supported at this time. Ignoring" << localFileName;
                break;
            case ModPlatform::ResourceType::Mod:
                minecraftInst->loaderModList()->installResourceWithFlameMetadata(localFileName, version);
                break;
            case ModPlatform::ResourceType::ShaderPack:
                minecraftInst->shaderPackList()->installResourceWithFlameMetadata(localFileName, version);
                break;
            case ModPlatform::ResourceType::World:
                minecraftInst->worldList()->installWorld(localFileInfo);
                break;
            case ModPlatform::ResourceType::Unknown:
            default:
                qDebug() << "Can't Identify" << localFileName << "Ignoring it.";
                break;
        }
    }
}

void MainWindow::on_actionREDDIT_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.SUBREDDIT_URL));
}

void MainWindow::on_actionDISCORD_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.DISCORD_URL));
}

void MainWindow::on_actionMATRIX_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.MATRIX_URL));
}

void MainWindow::on_actionChangeInstIcon_triggered()
{
    if (!m_selectedInstance)
        return;

    IconPickerDialog dlg(this);
    dlg.execWithSelection(m_selectedInstance->iconKey());
    if (dlg.result() == QDialog::Accepted) {
        m_selectedInstance->setIconKey(dlg.selectedIconKey);
        auto icon = APPLICATION->icons()->getIcon(dlg.selectedIconKey);
        ui->actionChangeInstIcon->setIcon(icon);
        m_changeIconButton->setIcon(icon);
    }
}

void MainWindow::iconUpdated(QString icon)
{
    if (icon == m_currentInstIcon) {
        updateInstanceToolIcon(icon);
    }
}

void MainWindow::updateInstanceToolIcon(QString new_icon)
{
    m_currentInstIcon = new_icon;
    auto icon = APPLICATION->icons()->getIcon(m_currentInstIcon);
    ui->actionChangeInstIcon->setIcon(icon);
    m_changeIconButton->setIcon(icon);
}

void MainWindow::setSelectedInstanceById(const QString& id)
{
    if (id.isNull())
        return;
    const QModelIndex index = APPLICATION->instances()->getInstanceIndexById(id);
    if (index.isValid()) {
        QModelIndex selectionIndex = proxymodel->mapFromSource(index);
        view->selectionModel()->setCurrentIndex(selectionIndex, QItemSelectionModel::ClearAndSelect);
        updateStatusCenter();
    }
}

void MainWindow::on_actionChangeInstGroup_triggered()
{
    if (!m_selectedInstance)
        return;

    InstanceId instId = m_selectedInstance->id();
    QString src(APPLICATION->instances()->getInstanceGroup(instId));

    QStringList groups = APPLICATION->instances()->getGroups();
    groups.prepend("");
    int index = groups.indexOf(src);
    bool ok = false;
    QString dst = QInputDialog::getItem(this, tr("Group name"), tr("Enter a new group name."), groups, index, true, &ok);
    dst = dst.simplified();

    if (ok) {
        APPLICATION->instances()->setInstanceGroup(instId, dst);
    }
}

void MainWindow::deleteGroup(QString group)
{
    Q_ASSERT(!group.isEmpty());

    const int reply = QMessageBox::question(this, tr("Delete group"), tr("Are you sure you want to delete the group '%1'?").arg(group),
                                            QMessageBox::Yes | QMessageBox::No);
    if (reply == QMessageBox::Yes)
        APPLICATION->instances()->deleteGroup(group);
}

void MainWindow::setGroupIcon(QString group)
{
    Q_ASSERT(!group.isEmpty());

    InstanceList* instances = APPLICATION->instances();

    IconPickerDialog dlg(this);
    dlg.execWithSelection(instances->getGroupIconKey(group));

    if (dlg.result() == QDialog::Accepted) {
        instances->setGroupIconKey(group, dlg.selectedIconKey);
        view->updateGeometries();
        view->viewport()->update();
    }
}

void MainWindow::removeGroupIcon(QString group)
{
    Q_ASSERT(!group.isEmpty());

    InstanceList* instances = APPLICATION->instances();
    instances->setGroupIconKey(group, "");
    view->updateGeometries();
    view->viewport()->update();
}

void MainWindow::renameGroup(QString group)
{
    Q_ASSERT(!group.isEmpty());

    QString name = QInputDialog::getText(this, tr("Rename group"), tr("Enter a new group name."), QLineEdit::Normal, group);
    name = name.simplified();
    if (name.isNull() || name == group)
        return;

    const bool empty = name.isEmpty();
    const bool duplicate = APPLICATION->instances()->getGroups().contains(name, Qt::CaseInsensitive) && group.toLower() != name.toLower();

    if (empty || duplicate) {
        QMessageBox::warning(this, tr("Cannot rename group"), empty ? tr("Cannot set empty name.") : tr("Group already exists. :/"));
        return;
    }

    APPLICATION->instances()->renameGroup(group, name);
}

void MainWindow::undoTrashInstance()
{
    if (!APPLICATION->instances()->undoTrashInstance())
        QMessageBox::warning(
            this, tr("Failed to undo trashing instance"),
            tr("Some instances and shortcuts could not be restored.\nPlease check your trashbin to manually restore them."));
    ui->actionUndoTrashInstance->setEnabled(APPLICATION->instances()->trashedSomething());
}

void MainWindow::on_actionViewLauncherRootFolder_triggered()
{
    DesktopServices::openPath(".");
}

void MainWindow::on_actionViewInstanceFolder_triggered()
{
    QString str = APPLICATION->settings()->get("InstanceDir").toString();
    DesktopServices::openPath(str);
}

void MainWindow::on_actionViewCentralModsFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->settings()->get("CentralModsDir").toString(), true);
}

void MainWindow::on_actionViewSkinsFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->settings()->get("SkinsDir").toString(), true);
}

void MainWindow::on_actionViewIconThemeFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->themeManager()->getIconThemesFolder().path(), true);
}

void MainWindow::on_actionViewWidgetThemeFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->themeManager()->getApplicationThemesFolder().path(), true);
}

void MainWindow::on_actionViewCatPackFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->themeManager()->getCatPacksFolder().path(), true);
}

void MainWindow::on_actionViewIconsFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->icons()->getDirectory(), true);
}

void MainWindow::on_actionViewLogsFolder_triggered()
{
    DesktopServices::openPath("logs", true);
}

void MainWindow::on_actionViewJavaFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->javaPath(), true);
}

void MainWindow::on_actionViewTemplateFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->settings()->get("TemplateDir").toString(), true);
}

void MainWindow::refreshInstances()
{
    APPLICATION->instances()->loadList();
}

void MainWindow::checkForUpdates()
{
    if (APPLICATION->updaterEnabled()) {
        APPLICATION->triggerUpdateCheck();
    } else {
        qWarning() << "Updater not set up. Cannot check for updates.";
    }
}

void MainWindow::on_actionSettings_triggered()
{
    APPLICATION->ShowGlobalSettings(this, "global-settings");
}

void MainWindow::globalSettingsClosed()
{
    proxymodel->invalidate();
    proxymodel->sort(0);
    syncSortComboFromSettings();
    updateMainToolBar();
    updateLaunchButton();
    updateThemeMenu();
    updateStatusCenter();
    updateCatState();
    refreshShellIcons();
    // This needs to be done to prevent UI elements disappearing in the event the config is changed
    // but Prism Launcher exits abnormally, causing the window state to never be saved:
    APPLICATION->settings()->set("MainWindowState", QString::fromUtf8(saveState().toBase64()));
    update();
}

void MainWindow::on_actionEditInstance_triggered()
{
    if (!m_selectedInstance)
        return;

    if (m_selectedInstance->canEdit()) {
        APPLICATION->showInstanceWindow(m_selectedInstance);
    } else {
        CustomMessageBox::selectable(this, tr("Instance not editable"),
                                     tr("This instance is not editable. It may be broken, invalid, or too old. Check logs for details."),
                                     QMessageBox::Critical)
            ->show();
    }
}

void MainWindow::on_actionManageSkins_triggered()
{
    auto account = APPLICATION->accounts()->defaultAccount();

    if (account && (account->accountType() == AccountType::MSA) && !account->isActive()) {
        SkinManageDialog dialog(this, account);
        dialog.exec();
    }
}

void MainWindow::on_actionManageAccounts_triggered()
{
    APPLICATION->ShowGlobalSettings(this, "accounts");
}

void MainWindow::on_actionReportBug_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.BUG_TRACKER_URL));
}

void MainWindow::on_actionClearMetadata_triggered()
{
    // This if contains side effects!
    if (!APPLICATION->metacache()->evictAll()) {
        CustomMessageBox::selectable(this, tr("Error"),
                                     tr("Metadata cache clear Failed!\nTo clear the metadata cache manually, press Folders -> Launcher "
                                        "Data, and after closing the launcher delete the folder named \"meta\"\n"),
                                     QMessageBox::Warning)
            ->show();
    }

    APPLICATION->metacache()->SaveNow();
}

#ifdef Q_OS_MACOS
void MainWindow::on_actionAddToPATH_triggered()
{
    auto binaryPath = APPLICATION->applicationFilePath();
    auto targetPath = QString("/usr/local/bin/%1").arg(BuildConfig.LAUNCHER_APP_BINARY_NAME);
    qDebug() << "Symlinking" << binaryPath << "to" << targetPath;

    QStringList args;
    args << "-e";
    args << QString("do shell script \"mkdir -p /usr/local/bin && ln -sf '%1' '%2'\" with administrator privileges")
                .arg(binaryPath, targetPath);
    auto outcome = QProcess::execute("/usr/bin/osascript", args);
    if (!outcome) {
        QMessageBox::information(this, tr("Successfully added %1 to PATH").arg(BuildConfig.LAUNCHER_DISPLAYNAME),
                                 tr("%1 was successfully added to your PATH. You can now start it by running `%2`.")
                                     .arg(BuildConfig.LAUNCHER_DISPLAYNAME, BuildConfig.LAUNCHER_APP_BINARY_NAME));
    } else {
        QMessageBox::critical(this, tr("Failed to add %1 to PATH").arg(BuildConfig.LAUNCHER_DISPLAYNAME),
                              tr("An error occurred while trying to add %1 to PATH").arg(BuildConfig.LAUNCHER_DISPLAYNAME));
    }
}
#endif

void MainWindow::on_actionOpenWiki_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.WIKI_URL));
}

void MainWindow::on_actionMoreNews_triggered()
{
    auto entries = m_newsChecker->getNewsEntries();
    NewsDialog news_dialog(entries, this);
    news_dialog.exec();
}

void MainWindow::newsButtonClicked()
{
    auto entries = m_newsChecker->getNewsEntries();
    NewsDialog news_dialog(entries, this);
    news_dialog.toggleArticleList();
    news_dialog.exec();
}

void MainWindow::onCatChanged(int)
{
    setCatBackground(APPLICATION->settings()->get("TheCat").toBool());
}

void MainWindow::on_actionAbout_triggered()
{
    AboutDialog dialog(this);
    dialog.exec();
}

void MainWindow::on_actionDeleteInstance_triggered()
{
    if (!m_selectedInstance) {
        return;
    }

    if (m_selectedInstance->isRunning()) {
        CustomMessageBox::selectable(this, tr("Cannot Delete Running Instance"),
                                     tr("The selected instance is currently running and cannot be deleted. Please stop the instance before "
                                        "attempting to delete it."),
                                     QMessageBox::Warning, QMessageBox::Ok)
            ->exec();
        return;
    }
    auto id = m_selectedInstance->id();

    QString shortcutStr;
    auto shortcuts = m_selectedInstance->shortcuts();
    if (!shortcuts.isEmpty())
        shortcutStr = tr(" and its %n registered shortcut(s)", "", shortcuts.size());
    auto response = CustomMessageBox::selectable(this, tr("Confirm Deletion"),
                                                 tr("You are about to delete \"%1\"%2.\n"
                                                    "This may be permanent and will completely delete the instance.\n\n"
                                                    "Are you sure?")
                                                     .arg(m_selectedInstance->name(), shortcutStr),
                                                 QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                        ->exec();

    if (response != QMessageBox::Yes)
        return;

    if (!checkLinkedInstances(id, this, tr("Deleting")))
        return;

    if (APPLICATION->instances()->trashInstance(id)) {
        ui->actionUndoTrashInstance->setEnabled(APPLICATION->instances()->trashedSomething());
    } else {
        APPLICATION->instances()->deleteInstance(id);
    }
    APPLICATION->settings()->set("SelectedInstance", QString());
    selectionBad();
}

void MainWindow::on_actionExportInstanceZip_triggered()
{
    if (m_selectedInstance) {
        ExportInstanceDialog dlg(m_selectedInstance, this);
        dlg.exec();
    }
}

void MainWindow::on_actionExportInstanceMrPack_triggered()
{
    if (m_selectedInstance) {
        ExportPackDialog dlg(m_selectedInstance, this);
        dlg.exec();
    }
}

void MainWindow::on_actionExportInstanceFlamePack_triggered()
{
    if (m_selectedInstance) {
        if (auto cmp = m_selectedInstance->getPackProfile()->getComponent("net.minecraft");
            cmp && cmp->getVersionFile() && cmp->getVersionFile()->type == "snapshot") {
            QMessageBox msgBox(this);
            msgBox.setText("Snapshots are currently not supported by CurseForge modpacks.");
            msgBox.exec();
            return;
        }
        ExportPackDialog dlg(m_selectedInstance, this, ModPlatform::ResourceProvider::FLAME);
        dlg.exec();
    }
}

void MainWindow::quickFriendExport()
{
    if (m_selectedInstance) {
        QuickFriendExportDialog dlg(m_selectedInstance, this);
        dlg.exec();
    }
}

void MainWindow::on_actionRenameInstance_triggered()
{
    if (m_selectedInstance) {
        view->edit(view->currentIndex());
    }
}

void MainWindow::on_actionViewSelectedInstFolder_triggered()
{
    if (m_selectedInstance) {
        QString str = m_selectedInstance->instanceRoot();
        DesktopServices::openPath(QFileInfo(str));
    }
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    // Save the window state and geometry.
    APPLICATION->settings()->set("MainWindowState", QString::fromUtf8(saveState().toBase64()));
    APPLICATION->settings()->set("MainWindowGeometry", QString::fromUtf8(saveGeometry().toBase64()));
    event->accept();
    emit isClosing();
}

void MainWindow::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::instanceActivated(QModelIndex index)
{
    if (!index.isValid())
        return;
    QString id = index.data(InstanceList::InstanceIDRole).toString();
    MinecraftInstance* inst = APPLICATION->instances()->getInstanceById(id);
    if (!inst)
        return;

    if (APPLICATION->settings()->get("EditInstanceOnDoubleClick").toBool()) {
        if (inst->canEdit()) {
            APPLICATION->showInstanceWindow(inst);
        } else {
            CustomMessageBox::selectable(
                this, tr("Instance not editable"),
                tr("This instance is not editable. It may be broken, invalid, or too old. Check logs for details."), QMessageBox::Critical)
                ->show();
        }
        return;
    }
    APPLICATION->launch(inst);
}

void MainWindow::on_actionLaunchInstance_triggered()
{
    if (m_selectedInstance && !m_selectedInstance->isRunning() && m_selectedInstance->canLaunch() &&
        m_selectedInstance->launchController() == nullptr) {
        if (m_ctxLaunchBtn) {
            m_ctxLaunchBtn->setEnabled(false);
        }
        if (!APPLICATION->launch(m_selectedInstance)) {
            updateContextBar();
        }
    }
}

void MainWindow::on_actionKillInstance_triggered()
{
    if (m_selectedInstance && m_selectedInstance->isRunning()) {
        APPLICATION->kill(m_selectedInstance);
    }
}

void MainWindow::on_actionCreateInstanceShortcut_triggered()
{
    if (!m_selectedInstance)
        return;

    CreateShortcutDialog shortcutDlg(m_selectedInstance, this);
    if (!shortcutDlg.exec())
        return;
    shortcutDlg.createShortcut();
}

void MainWindow::taskEnd()
{
    QObject* sender = QObject::sender();
    if (sender == m_versionLoadTask)
        m_versionLoadTask = NULL;

    sender->deleteLater();
}

void MainWindow::startTask(Task* task)
{
    connect(task, &Task::succeeded, this, &MainWindow::taskEnd);
    connect(task, &Task::failed, this, &MainWindow::taskEnd);
    task->start();
}

void MainWindow::instanceChanged(const QModelIndex& current, [[maybe_unused]] const QModelIndex& previous)
{
    if (!current.isValid()) {
        APPLICATION->settings()->set("SelectedInstance", QString());
        selectionBad();
        return;
    }
    if (m_selectedInstance) {
        disconnect(m_selectedInstance, &BaseInstance::runningStatusChanged, this, &MainWindow::refreshCurrentInstance);
        disconnect(m_selectedInstance, &BaseInstance::profilerChanged, this, &MainWindow::refreshCurrentInstance);
    }
    QString id = current.data(InstanceList::InstanceIDRole).toString();
    m_selectedInstance = APPLICATION->instances()->getInstanceById(id);
    if (m_selectedInstance) {
        ui->instanceToolBar->setEnabled(true);
        setInstanceActionsEnabled(true);
        ui->actionLaunchInstance->setEnabled(m_selectedInstance->canLaunch());

        ui->actionKillInstance->setEnabled(m_selectedInstance->isRunning());
        ui->actionExportInstance->setEnabled(m_selectedInstance->canExport());
        m_nameLabel->setText(m_selectedInstance->name());
        m_statusLeft->setText(m_selectedInstance->getStatusbarDescription());
        updateStatusCenter();
        updateInstanceToolIcon(m_selectedInstance->iconKey());

        updateLaunchButton();
        updateContextBar();

        APPLICATION->settings()->set("SelectedInstance", m_selectedInstance->id());

        connect(m_selectedInstance, &BaseInstance::runningStatusChanged, this, &MainWindow::refreshCurrentInstance);
        connect(m_selectedInstance, &BaseInstance::profilerChanged, this, &MainWindow::refreshCurrentInstance);
    } else {
        APPLICATION->settings()->set("SelectedInstance", QString());
        selectionBad();
        return;
    }
}

void MainWindow::instanceSelectRequest(QString id)
{
    setSelectedInstanceById(id);
}

void MainWindow::instanceDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight)
{
    auto current = view->selectionModel()->currentIndex();
    QItemSelection test(topLeft, bottomRight);
    if (test.contains(current)) {
        instanceChanged(current, current);
    }
}

void MainWindow::selectionBad()
{
    // start by reseting everything...
    m_selectedInstance = nullptr;
    m_statusLeft->setText(tr("No instance selected"));

    statusBar()->clearMessage();
    ui->instanceToolBar->setEnabled(false);
    setInstanceActionsEnabled(false);
    updateLaunchButton();
    updateContextBar();
    m_nameLabel->setText(tr("No Instance Selected"));
    updateInstanceToolIcon("default");

    // ...and then see if we can enable the previously selected instance
    setSelectedInstanceById(APPLICATION->settings()->get("SelectedInstance").toString());
}

void MainWindow::checkInstancePathForProblems()
{
    QString instanceFolder = APPLICATION->settings()->get("InstanceDir").toString();
    if (FS::checkProblemticPathJava(QDir(instanceFolder))) {
        QMessageBox warning(this);
        warning.setText(tr("Your instance folder contains \'!\' and this is known to cause Java problems!"));
        warning.setInformativeText(tr("You have now two options: <br/>"
                                      " - change the instance folder in the settings <br/>"
                                      " - move this installation of %1 to a different folder")
                                       .arg(BuildConfig.LAUNCHER_DISPLAYNAME));
        warning.setDefaultButton(QMessageBox::Ok);
        warning.exec();
    }
    auto tempFolderText =
        tr("This is a problem: <br/>"
           " - The launcher will likely be deleted without warning by the operating system <br/>"
           " - close the launcher now and extract it to a real location, not a temporary folder");
    QString pathfoldername = QDir(instanceFolder).absolutePath();
    if (pathfoldername.contains("Rar$", Qt::CaseInsensitive)) {
        QMessageBox warning(this);
        warning.setText(tr("Your instance folder contains \'Rar$\' - that means you haven't extracted the launcher archive!"));
        warning.setInformativeText(tempFolderText);
        warning.setDefaultButton(QMessageBox::Ok);
        warning.exec();
    } else if (pathfoldername.startsWith(QDir::tempPath()) || pathfoldername.contains("/TempState/")) {
        QMessageBox warning(this);
        warning.setText(tr("Your instance folder is in a temporary folder: \'%1\'!").arg(QDir::tempPath()));
        warning.setInformativeText(tempFolderText);
        warning.setDefaultButton(QMessageBox::Ok);
        warning.exec();
    }
}

void MainWindow::updateStatusCenter()
{
    m_statusCenter->setVisible(APPLICATION->settings()->get("ShowGlobalGameTime").toBool());

    int64_t timePlayed = APPLICATION->instances()->getTotalPlayTime();
    if (timePlayed > 0) {
        m_statusCenter->setText(
            tr("Total playtime: %1")
                .arg(Time::prettifyDuration(timePlayed, APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool())));
    }
}
// "Instance actions" are actions that require an instance to be selected (i.e. "new instance" is not here)
// Actions that also require other conditions (e.g. a running instance) won't be changed.
void MainWindow::setInstanceActionsEnabled(bool enabled)
{
    ui->actionEditInstance->setEnabled(enabled);
    ui->actionChangeInstGroup->setEnabled(enabled);
    ui->actionViewSelectedInstFolder->setEnabled(enabled);
    ui->actionExportInstance->setEnabled(enabled);
    ui->actionDeleteInstance->setEnabled(enabled);
    ui->actionCopyInstance->setEnabled(enabled);
    ui->actionCreateInstanceShortcut->setEnabled(enabled);
}

void MainWindow::refreshCurrentInstance()
{
    auto current = view->selectionModel()->currentIndex();
    instanceChanged(current, current);
}

void MainWindow::updateInstanceToolBarOrientation(Qt::Orientation orientation)
{
    ui->instanceToolBar->removeAction(ui->actionRenameInstance);
    ui->instanceToolBar->removeAction(ui->actionChangeInstIcon);

    if (orientation == Qt::Vertical) {
        m_instanceInfoWidget->setVisible(true);
    } else {
        m_instanceInfoWidget->setVisible(false);
        ui->instanceToolBar->insertActionBefore(m_instanceToolBarTopSeparator, ui->actionRenameInstance);
        ui->instanceToolBar->insertActionBefore(m_instanceToolBarTopSeparator, ui->actionChangeInstIcon);
    }
    // HACK: sync size (no, I don't know why this works)
    ui->instanceToolBar->resize(0, 0);
}

void MainWindow::handleInstanceRename(const QString& before, const QString& after)
{
    const auto newRoot = askToUpdateInstanceDirName(m_selectedInstance, before, after, this);
    if (newRoot.isEmpty()) {
        return;
    }

    auto oldID = m_selectedInstance->id();
    auto newID = QFileInfo(newRoot).fileName();
    QString origGroup(APPLICATION->instances()->getInstanceGroup(oldID));
    bool syncGroup = origGroup != GroupId() && oldID != newID;
    if (syncGroup) {
        APPLICATION->instances()->setInstanceGroup(oldID, GroupId());
    }

    refreshInstances();
    setSelectedInstanceById(newID);

    if (syncGroup) {
        APPLICATION->instances()->setInstanceGroup(newID, origGroup);
    }
}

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

#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

#include "minecraft/auth/AccountList.h"
#include "minecraft/auth/AuthSession.h"
#include "minecraft/auth/MinecraftAccount.h"

class OfflineAccountTest : public QObject {
    Q_OBJECT

   private slots:
    void testOfflineWithoutMicrosoftAccount()
    {
        AccountList list;
        QVERIFY(!list.anyAccountIsValid());

        auto offline = MinecraftAccount::createOffline("Steve");
        QVERIFY(offline != nullptr);
        QCOMPARE(offline->accountType(), AccountType::Offline);
        QCOMPARE(offline->profileName(), QString("Steve"));
        QCOMPARE(offline->accountState(), AccountState::Online);
        QVERIFY(!offline->ownsMinecraft());
        QVERIFY(!offline->shouldRefresh());

        list.addAccount(offline);
        QCOMPARE(list.count(), 1);
        QVERIFY(list.anyAccountIsValid());
    }

    void testOfflineRenameAndUuid()
    {
        auto offline = MinecraftAccount::createOffline("Steve");
        const QString oldUuid = offline->profileId();
        QCOMPARE(oldUuid.size(), 32);
        QCOMPARE(oldUuid, MinecraftAccount::uuidFromUsername("Steve").toString(QUuid::Id128));

        offline->setOfflineUsername("Alex");
        QCOMPARE(offline->profileName(), QString("Alex"));
        QCOMPARE(offline->profileId(), MinecraftAccount::uuidFromUsername("Alex").toString(QUuid::Id128));
        QVERIFY(offline->profileId() != oldUuid);
    }

    void testOfflineSessionFields()
    {
        auto offline = MinecraftAccount::createOffline("TestPlayer");
        auto session = std::make_shared<AuthSession>();
        session->launchMode = LaunchMode::Offline;
        offline->fillSession(session);

        QCOMPARE(session->player_name, QString("TestPlayer"));
        QCOMPARE(session->uuid, MinecraftAccount::uuidFromUsername("TestPlayer").toString(QUuid::Id128));
        QCOMPARE(session->access_token, QString("0"));
        QCOMPARE(session->session, QString("-"));
        QCOMPARE(session->user_type, QString("offline"));
        QCOMPARE(session->launchMode, LaunchMode::Offline);
    }

    void testOfflineSaveAndReload()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("accounts.json");

        {
            AccountList list;
            list.setListFilePath(path, false);
            auto offline = MinecraftAccount::createOffline("OfflineHero");
            list.addAccount(offline);
            list.setDefaultAccount(offline);
            QVERIFY(list.saveList());
        }

        {
            AccountList reloaded;
            reloaded.setListFilePath(path, false);
            QVERIFY(reloaded.loadList());
            QCOMPARE(reloaded.count(), 1);
            QVERIFY(reloaded.anyAccountIsValid());
            QVERIFY(reloaded.defaultAccount() != nullptr);
            QCOMPARE(reloaded.defaultAccount()->accountType(), AccountType::Offline);
            QCOMPARE(reloaded.defaultAccount()->profileName(), QString("OfflineHero"));
            QCOMPARE(reloaded.defaultAccount()->accountState(), AccountState::Online);
            QCOMPARE(reloaded.defaultAccount()->accessToken(), QString("0"));
            QVERIFY(!reloaded.defaultAccount()->shouldRefresh());
        }
    }
};

QTEST_GUILESS_MAIN(OfflineAccountTest)

#include "OfflineAccount_test.moc"

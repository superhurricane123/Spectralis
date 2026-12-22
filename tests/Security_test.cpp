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

#include <QTest>
#include <QUrl>

#include "DesktopServices.h"
#include "logs/AnonymizeLog.h"
#include "minecraft/auth/MinecraftAccount.h"
#include "translations/ExperimentalTranslator.h"

class SecurityTest : public QObject {
    Q_OBJECT

   private slots:
    void testOfflineUsernameValidation()
    {
        // Valid Minecraft-style offline usernames (3-16 ASCII letters, digits, underscore)
        QVERIFY(MinecraftAccount::isValidOfflineUsername("abc"));
        QVERIFY(MinecraftAccount::isValidOfflineUsername("Steve"));
        QVERIFY(MinecraftAccount::isValidOfflineUsername("Player_123"));
        QVERIFY(MinecraftAccount::isValidOfflineUsername("0123456789abcdef"));

        // Invalid usernames (length, whitespace, path traversal, shell metacharacters, unicode)
        QVERIFY(!MinecraftAccount::isValidOfflineUsername(""));
        QVERIFY(!MinecraftAccount::isValidOfflineUsername("ab"));
        QVERIFY(!MinecraftAccount::isValidOfflineUsername("0123456789abcdefg"));
        QVERIFY(!MinecraftAccount::isValidOfflineUsername("Bad Name"));
        QVERIFY(!MinecraftAccount::isValidOfflineUsername("../evil"));
        QVERIFY(!MinecraftAccount::isValidOfflineUsername("user;whoami"));
        QVERIFY(!MinecraftAccount::isValidOfflineUsername("user$(id)"));
        QVERIFY(!MinecraftAccount::isValidOfflineUsername("user/name"));
        QVERIFY(!MinecraftAccount::isValidOfflineUsername("игрок"));

        // Enforce in factory and rename method
        QVERIFY(MinecraftAccount::createOffline("../bad") == nullptr);
        QVERIFY(MinecraftAccount::createOffline("ab") == nullptr);

        auto account = MinecraftAccount::createOffline("Steve");
        QVERIFY(account != nullptr);
        account->setOfflineUsername("../evil");
        QCOMPARE(account->profileName(), QString("Steve"));
        account->setOfflineUsername("Alex_99");
        QCOMPARE(account->profileName(), QString("Alex_99"));
    }

    void testExternalUrlSchemeGuard()
    {
        // Allowed external web URLs
        QVERIFY(DesktopServices::isSafeExternalWebUrl(QUrl("https://modrinth.com/mod/sodium")));
        QVERIFY(DesktopServices::isSafeExternalWebUrl(QUrl("http://example.com")));
        QVERIFY(DesktopServices::isSafeExternalWebUrl(QUrl("HTTPS://github.com/superhurricane123/Spectralis")));

        // Blocked dangerous / non-web schemes
        QVERIFY(!DesktopServices::isSafeExternalWebUrl(QUrl("file:///C:/Windows/System32/cmd.exe")));
        QVERIFY(!DesktopServices::isSafeExternalWebUrl(QUrl("file:///etc/passwd")));
        QVERIFY(!DesktopServices::isSafeExternalWebUrl(QUrl("javascript:alert(1)")));
        QVERIFY(!DesktopServices::isSafeExternalWebUrl(QUrl("cmd://calc")));
        QVERIFY(!DesktopServices::isSafeExternalWebUrl(QUrl("ms-msdt:/id")));
        QVERIFY(!DesktopServices::isSafeExternalWebUrl(QUrl("data:text/html,<script>alert(1)</script>")));
        QVERIFY(!DesktopServices::isSafeExternalWebUrl(QUrl("ftp://example.com/file")));
        QVERIFY(!DesktopServices::isSafeExternalWebUrl(QUrl("https://")));
        QVERIFY(!DesktopServices::isSafeExternalWebUrl(QUrl("/relative/path")));
        QVERIFY(!DesktopServices::isSafeExternalWebUrl(QUrl()));
    }

    void testExperimentalLanguagePathTraversalGuard()
    {
        QVERIFY(ExperimentalTranslator::isSupportedLanguage("uk"));
        QVERIFY(ExperimentalTranslator::isSupportedLanguage("ru"));
        QVERIFY(ExperimentalTranslator::isSupportedLanguage("zh-CN"));

        QVERIFY(!ExperimentalTranslator::isSupportedLanguage(""));
        QVERIFY(!ExperimentalTranslator::isSupportedLanguage("../evil"));
        QVERIFY(!ExperimentalTranslator::isSupportedLanguage("ru/../../secrets"));
        QVERIFY(!ExperimentalTranslator::isSupportedLanguage("..\\windows"));
        QVERIFY(!ExperimentalTranslator::isSupportedLanguage("not-a-real-lang"));
    }

    void testLogAnonymization()
    {
        QString sample =
            "Launching from C:\\Users\\TestUser\\AppData\\Roaming\\Spectralis\n"
            "Home /home/testuser/.local/share/Spectralis\n"
            "(Session ID is token:secret_access_token_12345)\n"
            "new refresh token: \"secret_refresh_token_67890\"\n"
            "\"device_code\" :  \"secret_device_code\"\n";

        anonymizeLog(sample);

        QVERIFY(!sample.contains("TestUser"));
        QVERIFY(!sample.contains("testuser"));
        QVERIFY(!sample.contains("secret_access_token_12345"));
        QVERIFY(!sample.contains("secret_refresh_token_67890"));
        QVERIFY(!sample.contains("secret_device_code"));
        QVERIFY(sample.contains("<SESSION_TOKEN>"));
        QVERIFY(sample.contains("<TOKEN>"));
        QVERIFY(sample.contains("<DEVICE_CODE>"));
    }
};

QTEST_GUILESS_MAIN(SecurityTest)

#include "Security_test.moc"

#pragma once

#include <QString>
#include <memory>

#include "LaunchMode.h"

class MinecraftAccount;

struct AuthSession {
    bool MakeOffline(QString offline_playername);
    void MakeDemo(QString name, QString uuid);

    QString serializeUserProperties();

    // combined session ID
    QString session;
    // volatile auth token
    QString access_token;
    // profile name
    QString player_name;
    // profile ID
    QString uuid;
    // 'msa', 'mojang', or 'offline', depending on account type
    QString user_type;
    // Yggdrasil / Ely.by authlib-injector server URL (empty for MSA/Offline)
    QString yggdrasil_url;
    // Resolved local SHA256-verified authlib-injector.jar path
    QString authlib_injector_path;
    // the actual launch mode for this session
    LaunchMode launchMode;
    // whether metadata/libraries/assets may be downloaded over the network
    bool wants_online = true;
};

using AuthSessionPtr = std::shared_ptr<AuthSession>;

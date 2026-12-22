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

#include "ExperimentalTranslator.h"

#include <QApplication>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>
#include <QUrlQuery>
#include <QWidget>

#include "Application.h"
#include "FileSystem.h"

namespace {
constexpr int kMaxBatchItems = 18;
constexpr int kMaxBatchChars = 1400;
const QString kBatchSeparator = QStringLiteral("\n<<<SP_SEP>>>\n");

QString stripMnemonics(const QString& s)
{
    QString out = s;
    out.replace(QStringLiteral("&&"), QStringLiteral("\x01"));
    out.remove(QLatin1Char('&'));
    out.replace(QStringLiteral("\x01"), QStringLiteral("&"));
    return out;
}

bool shouldSkipTranslation(const QString& text)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || trimmed.size() == 1) {
        return true;
    }
    // Skip pure URLs, pure numbers/symbols, or shortcut-only strings like Ctrl+K
    if (trimmed.startsWith(QStringLiteral("http://")) || trimmed.startsWith(QStringLiteral("https://"))) {
        return true;
    }
    static const QRegularExpression s_noLetters(QStringLiteral("^[^\\p{L}]+$"));
    if (s_noLetters.match(trimmed).hasMatch()) {
        return true;
    }
    static const QRegularExpression s_shortcutOnly(QStringLiteral("^(Ctrl|Alt|Shift|Meta)(\\+(Ctrl|Alt|Shift|Meta))*\\+[A-Za-z0-9]+$"));
    if (s_shortcutOnly.match(trimmed).hasMatch()) {
        return true;
    }
    return false;
}
}  // namespace

const QList<ExperimentalLanguage>& ExperimentalTranslator::supportedLanguages()
{
    static const QList<ExperimentalLanguage> s_langs = {
        { "af", "Afrikaans", "Afrikaans" },
        { "sq", "Albanian", "Shqip" },
        { "am", "Amharic", "አማርኛ" },
        { "ar", "Arabic", "العربية" },
        { "hy", "Armenian", "Հայերեն" },
        { "as", "Assamese", "অসমীয়া" },
        { "ay", "Aymara", "Aymar aru" },
        { "az", "Azerbaijani", "Azərbaycan" },
        { "bm", "Bambara", "Bamanankan" },
        { "eu", "Basque", "Euskara" },
        { "be", "Belarusian", "Беларуская" },
        { "bn", "Bengali", "বাংলা" },
        { "bho", "Bhojpuri", "भोजपुरी" },
        { "bs", "Bosnian", "Bosanski" },
        { "bg", "Bulgarian", "Български" },
        { "ca", "Catalan", "Català" },
        { "ceb", "Cebuano", "Cebuano" },
        { "ny", "Chichewa", "Chichewa" },
        { "zh-CN", "Chinese (Simplified)", "简体中文" },
        { "zh-TW", "Chinese (Traditional)", "繁體中文" },
        { "co", "Corsican", "Corsu" },
        { "hr", "Croatian", "Hrvatski" },
        { "cs", "Czech", "Čeština" },
        { "da", "Danish", "Dansk" },
        { "dv", "Dhivehi", "ދިވެހި" },
        { "doi", "Dogri", "डोगरी" },
        { "nl", "Dutch", "Nederlands" },
        { "en", "English", "English" },
        { "eo", "Esperanto", "Esperanto" },
        { "et", "Estonian", "Eesti" },
        { "ee", "Ewe", "Eʋegbe" },
        { "tl", "Filipino", "Filipino" },
        { "fi", "Finnish", "Suomi" },
        { "fr", "French", "Français" },
        { "fy", "Frisian", "Frysk" },
        { "gl", "Galician", "Galego" },
        { "ka", "Georgian", "ქართული" },
        { "de", "German", "Deutsch" },
        { "el", "Greek", "Ελληνικά" },
        { "gn", "Guarani", "Avañe'ẽ" },
        { "gu", "Gujarati", "ગુજરાતી" },
        { "ht", "Haitian Creole", "Kreyòl ayisyen" },
        { "ha", "Hausa", "Hausa" },
        { "haw", "Hawaiian", "ʻŌlelo Hawaiʻi" },
        { "iw", "Hebrew", "עברית" },
        { "hi", "Hindi", "हिन्दी" },
        { "hmn", "Hmong", "Hmoob" },
        { "hu", "Hungarian", "Magyar" },
        { "is", "Icelandic", "Íslenska" },
        { "ig", "Igbo", "Igbo" },
        { "ilo", "Ilocano", "Ilokano" },
        { "id", "Indonesian", "Bahasa Indonesia" },
        { "ga", "Irish", "Gaeilge" },
        { "it", "Italian", "Italiano" },
        { "ja", "Japanese", "日本語" },
        { "jw", "Javanese", "Basa Jawa" },
        { "kn", "Kannada", "ಕನ್ನಡ" },
        { "kk", "Kazakh", "Қазақша" },
        { "km", "Khmer", "ខ្មែរ" },
        { "rw", "Kinyarwanda", "Ikinyarwanda" },
        { "gom", "Konkani", "कोंकणी" },
        { "ko", "Korean", "한국어" },
        { "kri", "Krio", "Krio" },
        { "ku", "Kurdish (Kurmanji)", "Kurdî" },
        { "ckb", "Kurdish (Sorani)", "کوردی" },
        { "ky", "Kyrgyz", "Кыргызча" },
        { "lo", "Lao", "ລາວ" },
        { "la", "Latin", "Latina" },
        { "lv", "Latvian", "Latviešu" },
        { "ln", "Lingala", "Lingála" },
        { "lt", "Lithuanian", "Lietuvių" },
        { "lg", "Luganda", "Luganda" },
        { "lb", "Luxembourgish", "Lëtzebuergesch" },
        { "mk", "Macedonian", "Македонски" },
        { "mai", "Maithili", "मैथिली" },
        { "mg", "Malagasy", "Malagasy" },
        { "ms", "Malay", "Bahasa Melayu" },
        { "ml", "Malayalam", "മലയാളം" },
        { "mt", "Maltese", "Malti" },
        { "mi", "Maori", "Māori" },
        { "mr", "Marathi", "मराठी" },
        { "mni-Mtei", "Meiteilon (Manipuri)", "ꯃꯩꯇꯩꯂꯣꯟ" },
        { "lus", "Mizo", "Mizo ṭawng" },
        { "mn", "Mongolian", "Монгол" },
        { "my", "Myanmar (Burmese)", "မြန်မာ" },
        { "ne", "Nepali", "नेपाली" },
        { "no", "Norwegian", "Norsk" },
        { "or", "Odia (Oriya)", "ଓଡ଼ିଆ" },
        { "om", "Oromo", "Afaan Oromoo" },
        { "ps", "Pashto", "پښتو" },
        { "fa", "Persian", "فارسی" },
        { "pl", "Polish", "Polski" },
        { "pt", "Portuguese", "Português" },
        { "pa", "Punjabi", "ਪੰਜਾਬੀ" },
        { "qu", "Quechua", "Runasimi" },
        { "ro", "Romanian", "Română" },
        { "ru", "Russian", "Русский" },
        { "sm", "Samoan", "Gagana Samoa" },
        { "sa", "Sanskrit", "संस्कृतम्" },
        { "gd", "Scots Gaelic", "Gàidhlig" },
        { "nso", "Sepedi", "Sepedi" },
        { "sr", "Serbian", "Српски" },
        { "st", "Sesotho", "Sesotho" },
        { "sn", "Shona", "chiShona" },
        { "sd", "Sindhi", "سنڌي" },
        { "si", "Sinhala", "සිංහල" },
        { "sk", "Slovak", "Slovenčina" },
        { "sl", "Slovenian", "Slovenščina" },
        { "so", "Somali", "Soomaali" },
        { "es", "Spanish", "Español" },
        { "su", "Sundanese", "Basa Sunda" },
        { "sw", "Swahili", "Kiswahili" },
        { "sv", "Swedish", "Svenska" },
        { "tg", "Tajik", "Тоҷикӣ" },
        { "ta", "Tamil", "தமிழ்" },
        { "tt", "Tatar", "Татарча" },
        { "te", "Telugu", "తెలుగు" },
        { "th", "Thai", "ไทย" },
        { "ti", "Tigrinya", "ትግርኛ" },
        { "ts", "Tsonga", "Xitsonga" },
        { "tr", "Turkish", "Türkçe" },
        { "tk", "Turkmen", "Türkmençe" },
        { "ak", "Twi", "Twi" },
        { "uk", "Ukrainian", "Українська" },
        { "ur", "Urdu", "اردو" },
        { "ug", "Uyghur", "ئۇيغۇرچە" },
        { "uz", "Uzbek", "Oʻzbekcha" },
        { "vi", "Vietnamese", "Tiếng Việt" },
        { "cy", "Welsh", "Cymraeg" },
        { "xh", "Xhosa", "isiXhosa" },
        { "yi", "Yiddish", "ייִדיש" },
        { "yo", "Yoruba", "Yorùbá" },
        { "zu", "Zulu", "isiZulu" },
    };
    return s_langs;
}

bool ExperimentalTranslator::isSupportedLanguage(const QString& code)
{
    for (const auto& lang : supportedLanguages()) {
        if (lang.code == code) {
            return true;
        }
    }
    return false;
}

ExperimentalTranslator::ExperimentalTranslator(const QString& targetLangCode, const QString& cacheDir, QObject* parent)
    : QTranslator(parent)
{
    if (!isSupportedLanguage(targetLangCode)) {
        return;
    }
    m_targetLang = targetLangCode;
    FS::ensureFolderPathExists(cacheDir);
    m_cacheFilePath = QDir(cacheDir).filePath(m_targetLang + QStringLiteral(".json"));
    loadCache();

    m_flushTimer.setSingleShot(true);
    m_flushTimer.setInterval(140);
    connect(&m_flushTimer, &QTimer::timeout, this, &ExperimentalTranslator::flushPendingBatch);
}

ExperimentalTranslator::~ExperimentalTranslator()
{
    if (m_dirty) {
        saveCache();
    }
}

void ExperimentalTranslator::loadCache()
{
    if (m_cacheFilePath.isEmpty()) {
        return;
    }
    QFile file(m_cacheFilePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const auto doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        return;
    }
    const QJsonObject obj = doc.object();
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        if (it.value().isString()) {
            m_cache.insert(it.key(), it.value().toString());
        }
    }
}

void ExperimentalTranslator::saveCache() const
{
    if (m_cacheFilePath.isEmpty()) {
        return;
    }
    QJsonObject obj;
    for (auto it = m_cache.constBegin(); it != m_cache.constEnd(); ++it) {
        obj.insert(it.key(), it.value());
    }
    QSaveFile file(m_cacheFilePath);
    if (!file.open(QIODevice::WriteOnly)) {
        return;
    }
    file.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    file.commit();
}

QString ExperimentalTranslator::translate([[maybe_unused]] const char* context,
                                          const char* sourceText,
                                          [[maybe_unused]] const char* disambiguation,
                                          [[maybe_unused]] int n) const
{
    if (!sourceText || sourceText[0] == '\0' || m_targetLang.isEmpty() || m_targetLang == QStringLiteral("en")) {
        return {};
    }

    const QString key = QString::fromUtf8(sourceText);
    if (shouldSkipTranslation(key)) {
        return {};
    }

    auto it = m_cache.constFind(key);
    if (it != m_cache.constEnd()) {
        return it.value();
    }

    if (!m_pendingSet.contains(key) && !m_inFlightSet.contains(key)) {
        m_pendingSet.insert(key);
        m_pendingQueue.append(key);
        if (!m_flushTimer.isActive()) {
            QMetaObject::invokeMethod(&m_flushTimer, qOverload<>(&QTimer::start), Qt::QueuedConnection);
        }
    }

    return {};
}

void ExperimentalTranslator::flushPendingBatch()
{
    if (m_requestActive || m_pendingQueue.isEmpty() || !APPLICATION || !APPLICATION->network()) {
        return;
    }

    QStringList batchKeys;
    QStringList batchClean;
    int totalChars = 0;

    while (!m_pendingQueue.isEmpty() && batchKeys.size() < kMaxBatchItems) {
        const QString nextKey = m_pendingQueue.front();
        const QString cleaned = stripMnemonics(nextKey);
        if (!batchKeys.isEmpty() && totalChars + cleaned.size() + kBatchSeparator.size() > kMaxBatchChars) {
            break;
        }
        m_pendingQueue.pop_front();
        m_pendingSet.remove(nextKey);
        m_inFlightSet.insert(nextKey);
        batchKeys.append(nextKey);
        batchClean.append(cleaned);
        totalChars += cleaned.size() + kBatchSeparator.size();
    }

    if (batchKeys.isEmpty()) {
        return;
    }

    m_requestActive = true;

    QUrl url(QStringLiteral("https://translate.googleapis.com/translate_a/single"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("client"), QStringLiteral("gtx"));
    query.addQueryItem(QStringLiteral("sl"), QStringLiteral("en"));
    query.addQueryItem(QStringLiteral("tl"), m_targetLang);
    query.addQueryItem(QStringLiteral("dt"), QStringLiteral("t"));
    query.addQueryItem(QStringLiteral("q"), batchClean.join(kBatchSeparator));
    url.setQuery(query);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Spectralis/1.0"));

    QNetworkReply* reply = APPLICATION->network()->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, batchKeys]() {
        reply->deleteLater();
        m_requestActive = false;

        for (const QString& k : batchKeys) {
            m_inFlightSet.remove(k);
        }

        if (reply->error() == QNetworkReply::NoError) {
            const QByteArray payload = reply->readAll();
            const QJsonDocument doc = QJsonDocument::fromJson(payload);
            if (doc.isArray() && !doc.array().isEmpty() && doc.array().at(0).isArray()) {
                QString combined;
                const QJsonArray sentences = doc.array().at(0).toArray();
                for (const QJsonValue& seg : sentences) {
                    if (seg.isArray() && !seg.toArray().isEmpty()) {
                        combined += seg.toArray().at(0).toString();
                    }
                }

                static const QRegularExpression s_sepRe(QStringLiteral("\\s*<<<\\s*SP_SEP\\s*>>>\\s*"),
                                                        QRegularExpression::CaseInsensitiveOption);
                const QStringList parts = combined.split(s_sepRe);
                bool anyUpdated = false;

                if (parts.size() == batchKeys.size()) {
                    for (int i = 0; i < batchKeys.size(); ++i) {
                        const QString translated = parts.at(i).trimmed();
                        if (!translated.isEmpty()) {
                            m_cache.insert(batchKeys.at(i), translated);
                            anyUpdated = true;
                        }
                    }
                } else if (batchKeys.size() == 1 && !combined.trimmed().isEmpty()) {
                    m_cache.insert(batchKeys.first(), combined.trimmed());
                    anyUpdated = true;
                } else {
                    // Fallback: mark untranslated items as English so we don't loop infinitely
                    for (const QString& k : batchKeys) {
                        if (!m_cache.contains(k)) {
                            m_cache.insert(k, k);
                        }
                    }
                }

                if (anyUpdated) {
                    m_dirty = true;
                    saveCache();
                    notifyLanguageChanged();
                }
            }
        } else {
            // Network error / offline: fall back silently without infinite retry loops
            for (const QString& k : batchKeys) {
                if (!m_cache.contains(k)) {
                    m_cache.insert(k, k);
                }
            }
        }

        if (!m_pendingQueue.isEmpty()) {
            m_flushTimer.start();
        }
    });
}

void ExperimentalTranslator::notifyLanguageChanged()
{
    for (QWidget* w : QApplication::topLevelWidgets()) {
        if (w) {
            QEvent ev(QEvent::LanguageChange);
            QCoreApplication::sendEvent(w, &ev);
        }
    }
}

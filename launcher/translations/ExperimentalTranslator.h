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

#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QTranslator>

struct ExperimentalLanguage {
    QString code;
    QString englishName;
    QString nativeName;
};

class ExperimentalTranslator : public QTranslator {
    Q_OBJECT

   public:
    explicit ExperimentalTranslator(const QString& targetLangCode, const QString& cacheDir, QObject* parent = nullptr);
    ~ExperimentalTranslator() override;

    bool isEmpty() const override { return false; }

    QString translate(const char* context,
                      const char* sourceText,
                      const char* disambiguation = nullptr,
                      int n = -1) const override;

    QString targetLanguage() const { return m_targetLang; }

    void pretranslatePriority();
    void downloadFullTranslation();

    int cachedCatalogCount() const;
    int totalCatalogCount() const;
    bool isDownloading() const;

    static const QList<ExperimentalLanguage>& supportedLanguages();
    static bool isSupportedLanguage(const QString& code);

   signals:
    void downloadProgress(int cachedCount, int totalCount, bool running);

   private slots:
    void flushPendingBatch();

   private:
    void loadCatalog();
    void loadCache();
    void saveCache() const;
    void enqueueKey(const QString& key) const;
    void notifyLanguageChanged();
    void emitProgress();

    QString m_targetLang;
    QString m_cacheFilePath;

    QStringList m_catalog;
    int m_priorityCount = 0;

    mutable QHash<QString, QString> m_cache;
    mutable QStringList m_pendingQueue;
    mutable QSet<QString> m_pendingSet;
    mutable QSet<QString> m_inFlightSet;
    mutable QTimer m_flushTimer;
    int m_activeRequests = 0;
    bool m_dirty = false;
};

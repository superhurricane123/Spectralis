/* Copyright 2013-2021 MultiMC Contributors
 * Copyright 2026 Spectralis Contributors
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <QWidget>

class QVBoxLayout;
class QTreeView;
class QLabel;
class Setting;
class QCheckBox;
class QFrame;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QProgressBar;
class QPushButton;
class QTimer;
class QToolButton;
class ExperimentalTranslator;

class LanguageSelectionWidget : public QWidget {
    Q_OBJECT
   public:
    explicit LanguageSelectionWidget(QWidget* parent = nullptr);
    ~LanguageSelectionWidget() override = default;

    QString getSelectedLanguageKey() const;
    void retranslate();

   protected slots:
    void languageRowChanged(const QModelIndex& current, const QModelIndex& previous);
    void languageSettingChanged(const Setting& /*unused*/, const QVariant& /*unused*/);
    void experimentalItemChanged(QListWidgetItem* current, QListWidgetItem* previous);
    void filterExperimentalLanguages(const QString& query);
    void downloadFullExperimentalTranslation();
    void bindExperimentalTranslator(ExperimentalTranslator* translator);
    void updateDownloadProgress(int cachedCount, int totalCount, bool running);

   private:
    QVBoxLayout* m_verticalLayout = nullptr;
    QTreeView* m_languageView = nullptr;
    QToolButton* m_experimentalToggle = nullptr;
    QFrame* m_experimentalPanel = nullptr;
    QLineEdit* m_experimentalSearch = nullptr;
    QTimer* m_searchTimer = nullptr;
    QListWidget* m_experimentalList = nullptr;
    QLabel* m_experimentalNote = nullptr;
    QPushButton* m_downloadFullBtn = nullptr;
    QProgressBar* m_downloadProgress = nullptr;
    QLabel* m_downloadStatus = nullptr;
    QLabel* m_helpUsLabel = nullptr;
    QCheckBox* m_formatCheckbox = nullptr;
    bool m_syncingSelection = false;
};

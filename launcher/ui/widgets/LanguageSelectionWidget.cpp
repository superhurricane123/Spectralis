#include "LanguageSelectionWidget.h"

#include <QCheckBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>
#include "Application.h"
#include "BuildConfig.h"
#include "settings/Setting.h"
#include "settings/SettingsObject.h"
#include "translations/ExperimentalTranslator.h"
#include "translations/TranslationsModel.h"

LanguageSelectionWidget::LanguageSelectionWidget(QWidget* parent)
    : QWidget(parent)
    , m_verticalLayout(new QVBoxLayout(this))
    , m_languageView(new QTreeView(this))
    , m_experimentalToggle(new QToolButton(this))
    , m_experimentalPanel(new QFrame(this))
    , m_experimentalSearch(new QLineEdit(m_experimentalPanel))
    , m_experimentalList(new QListWidget(m_experimentalPanel))
    , m_experimentalNote(new QLabel(m_experimentalPanel))
    , m_helpUsLabel(new QLabel(this))
    , m_formatCheckbox(new QCheckBox(this))
{
    m_verticalLayout->setObjectName(QStringLiteral("verticalLayout"));
    m_verticalLayout->setSpacing(8);

    m_languageView->setObjectName(QStringLiteral("languageView"));
    m_languageView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_languageView->setAlternatingRowColors(true);
    m_languageView->setRootIsDecorated(false);
    m_languageView->setItemsExpandable(false);
    m_languageView->setWordWrap(true);
    m_languageView->header()->setCascadingSectionResizes(true);
    m_languageView->header()->setStretchLastSection(false);
    m_verticalLayout->addWidget(m_languageView, 1);

    // Closed-by-default "Experimental" collapsible section for Google Translate world languages
    m_experimentalToggle->setObjectName(QStringLiteral("experimentalLangToggle"));
    m_experimentalToggle->setCheckable(true);
    m_experimentalToggle->setChecked(false);
    m_experimentalToggle->setArrowType(Qt::RightArrow);
    m_experimentalToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_experimentalToggle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_experimentalToggle->setCursor(Qt::PointingHandCursor);
    m_verticalLayout->addWidget(m_experimentalToggle);

    m_experimentalPanel->setObjectName(QStringLiteral("experimentalLangPanel"));
    m_experimentalPanel->setFrameShape(QFrame::StyledPanel);
    auto* expLayout = new QVBoxLayout(m_experimentalPanel);
    expLayout->setContentsMargins(10, 10, 10, 10);
    expLayout->setSpacing(6);

    m_experimentalNote->setWordWrap(true);
    m_experimentalNote->setProperty("muted", true);
    expLayout->addWidget(m_experimentalNote);

    m_experimentalSearch->setClearButtonEnabled(true);
    m_experimentalSearch->addAction(QIcon::fromTheme(QStringLiteral("search")), QLineEdit::LeadingPosition);
    expLayout->addWidget(m_experimentalSearch);

    m_experimentalList->setMinimumHeight(150);
    m_experimentalList->setMaximumHeight(200);
    m_experimentalList->setAlternatingRowColors(true);
    for (const auto& lang : ExperimentalTranslator::supportedLanguages()) {
        // English, Russian, and Ukrainian are bundled natively at 100% quality in the main list above
        if (lang.code == QStringLiteral("en") || lang.code == QStringLiteral("ru") || lang.code == QStringLiteral("uk")) {
            continue;
        }
        const QString display = (lang.englishName == lang.nativeName)
                                    ? QStringLiteral("%1 (%2)").arg(lang.englishName, lang.code)
                                    : QStringLiteral("%1 — %2 (%3)").arg(lang.englishName, lang.nativeName, lang.code);
        auto* item = new QListWidgetItem(display, m_experimentalList);
        item->setData(Qt::UserRole, TranslationsModel::makeExperimentalKey(lang.code));
    }
    expLayout->addWidget(m_experimentalList, 1);

    auto* dlRow = new QHBoxLayout();
    dlRow->setContentsMargins(0, 4, 0, 0);
    dlRow->setSpacing(8);

    m_downloadFullBtn = new QPushButton(m_experimentalPanel);
    m_downloadFullBtn->setProperty("accent", true);
    m_downloadFullBtn->setEnabled(false);
    connect(m_downloadFullBtn, &QPushButton::clicked, this, &LanguageSelectionWidget::downloadFullExperimentalTranslation);
    dlRow->addWidget(m_downloadFullBtn);

    m_downloadStatus = new QLabel(m_experimentalPanel);
    m_downloadStatus->setProperty("muted", true);
    dlRow->addWidget(m_downloadStatus, 1);
    expLayout->addLayout(dlRow);

    m_downloadProgress = new QProgressBar(m_experimentalPanel);
    m_downloadProgress->setMaximumHeight(8);
    m_downloadProgress->setTextVisible(false);
    m_downloadProgress->setVisible(false);
    expLayout->addWidget(m_downloadProgress);

    m_experimentalPanel->setVisible(false);
    m_verticalLayout->addWidget(m_experimentalPanel);

    connect(m_experimentalToggle, &QToolButton::toggled, this, [this](bool checked) {
        m_experimentalToggle->setArrowType(checked ? Qt::DownArrow : Qt::RightArrow);
        m_experimentalPanel->setVisible(checked);
    });
    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(300);
    connect(m_searchTimer, &QTimer::timeout, this, [this]() { filterExperimentalLanguages(m_experimentalSearch->text()); });
    connect(m_experimentalSearch, &QLineEdit::textChanged, this, [this](const QString& text) {
        if (text.isEmpty()) {
            m_searchTimer->stop();
            filterExperimentalLanguages(QString());
        } else {
            m_searchTimer->start();
        }
    });
    connect(m_experimentalList, &QListWidget::currentItemChanged, this, &LanguageSelectionWidget::experimentalItemChanged);

    m_helpUsLabel->setObjectName(QStringLiteral("helpUsLabel"));
    m_helpUsLabel->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
    m_helpUsLabel->setOpenExternalLinks(true);
    m_helpUsLabel->setWordWrap(true);
    m_verticalLayout->addWidget(m_helpUsLabel);

    m_formatCheckbox->setObjectName(QStringLiteral("formatCheckbox"));
    m_formatCheckbox->setCheckState(APPLICATION->settings()->get("UseSystemLocale").toBool() ? Qt::Checked : Qt::Unchecked);
    connect(m_formatCheckbox, &QCheckBox::checkStateChanged, this,
            [this]() { APPLICATION->translations()->setUseSystemLocale(m_formatCheckbox->isChecked()); });
    m_verticalLayout->addWidget(m_formatCheckbox);

    auto* translations = APPLICATION->translations();
    m_languageView->setModel(translations);
    m_languageView->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_languageView->header()->setSectionResizeMode(0, QHeaderView::Stretch);

    const QString currentLang = translations->selectedLanguage();
    if (TranslationsModel::isExperimentalKey(currentLang)) {
        m_syncingSelection = true;
        for (int i = 0; i < m_experimentalList->count(); ++i) {
            auto* item = m_experimentalList->item(i);
            if (item && item->data(Qt::UserRole).toString() == currentLang) {
                m_experimentalList->setCurrentItem(item);
                break;
            }
        }
        m_syncingSelection = false;
    } else {
        auto index = translations->selectedIndex();
        m_languageView->setCurrentIndex(index);
    }

    connect(m_languageView->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &LanguageSelectionWidget::languageRowChanged);
    m_verticalLayout->setContentsMargins(0, 0, 0, 0);

    auto languageSetting = APPLICATION->settings()->getSetting("Language");
    connect(languageSetting.get(), &Setting::SettingChanged, this, &LanguageSelectionWidget::languageSettingChanged);
    connect(translations, &TranslationsModel::activeExperimentalChanged, this, &LanguageSelectionWidget::bindExperimentalTranslator);
    bindExperimentalTranslator(translations->activeExperimentalTranslator());

    retranslate();
}

void LanguageSelectionWidget::downloadFullExperimentalTranslation()
{
    auto* translations = APPLICATION->translations();
    if (!translations) {
        return;
    }
    if (auto* exp = translations->activeExperimentalTranslator()) {
        exp->downloadFullTranslation();
    }
}

void LanguageSelectionWidget::bindExperimentalTranslator(ExperimentalTranslator* translator)
{
    if (!m_downloadFullBtn || !m_downloadStatus || !m_downloadProgress) {
        return;
    }
    if (!translator) {
        m_downloadFullBtn->setEnabled(false);
        m_downloadProgress->setVisible(false);
        m_downloadStatus->setText(tr("Select an experimental language first."));
        return;
    }

    connect(translator, &ExperimentalTranslator::downloadProgress, this, &LanguageSelectionWidget::updateDownloadProgress,
            Qt::UniqueConnection);
    updateDownloadProgress(translator->cachedCatalogCount(), translator->totalCatalogCount(), translator->isDownloading());
}

void LanguageSelectionWidget::updateDownloadProgress(int cachedCount, int totalCount, bool running)
{
    if (!m_downloadFullBtn || !m_downloadStatus || !m_downloadProgress) {
        return;
    }
    const bool complete = totalCount > 0 && cachedCount >= totalCount;
    m_downloadFullBtn->setEnabled(!running && !complete);
    m_downloadProgress->setVisible(running);
    if (totalCount > 0) {
        m_downloadProgress->setRange(0, totalCount);
        m_downloadProgress->setValue(cachedCount);
    }

    if (running) {
        m_downloadStatus->setText(tr("Downloading full translation... %1 / %2").arg(cachedCount).arg(totalCount));
    } else if (complete) {
        m_downloadStatus->setText(tr("Full translation cached (%1 strings)").arg(cachedCount));
    } else {
        m_downloadStatus->setText(tr("Cached: %1 / %2 strings").arg(cachedCount).arg(totalCount));
    }
}

QString LanguageSelectionWidget::getSelectedLanguageKey() const
{
    if (auto* expItem = m_experimentalList->currentItem()) {
        const QString expKey = expItem->data(Qt::UserRole).toString();
        if (!expKey.isEmpty() && !m_languageView->selectionModel()->hasSelection()) {
            return expKey;
        }
    }
    auto* translations = APPLICATION->translations();
    if (TranslationsModel::isExperimentalKey(translations->selectedLanguage())) {
        return translations->selectedLanguage();
    }
    const QString key = translations->data(m_languageView->currentIndex(), Qt::UserRole).toString();
    return key.isEmpty() ? QStringLiteral("en_US") : key;
}

void LanguageSelectionWidget::retranslate()
{
    m_experimentalToggle->setText(tr("Experimental — All World Languages (Google Translate)"));
    m_experimentalNote->setText(
        tr("Auto-translates the English interface into any Google Translate supported language and caches translations locally."));
    m_experimentalSearch->setPlaceholderText(tr("Search 130+ languages..."));
    if (m_downloadFullBtn) {
        m_downloadFullBtn->setText(tr("Download Full Translation"));
    }
    if (auto* translations = APPLICATION->translations()) {
        bindExperimentalTranslator(translations->activeExperimentalTranslator());
    }

    if (BuildConfig.TRANSLATIONS_URL.isEmpty()) {
        m_helpUsLabel->setVisible(false);
    } else {
        QString text = tr("Don't see your language or the quality is poor?<br/><a href=\"%1\">Help us with translations!</a>")
                           .arg(BuildConfig.TRANSLATIONS_URL);
        m_helpUsLabel->setText(text);
        m_helpUsLabel->setVisible(true);
    }
    m_formatCheckbox->setText(tr("Use system regional standards"));
}

void LanguageSelectionWidget::languageRowChanged(const QModelIndex& current, const QModelIndex& previous)
{
    if (m_syncingSelection || current == previous || !current.isValid()) {
        return;
    }
    m_syncingSelection = true;
    m_experimentalList->clearSelection();
    m_experimentalList->setCurrentRow(-1);
    m_syncingSelection = false;

    auto* translations = APPLICATION->translations();
    QString key = translations->data(current, Qt::UserRole).toString();
    translations->selectLanguage(key);
    translations->updateLanguage(key);
}

void LanguageSelectionWidget::experimentalItemChanged(QListWidgetItem* current, QListWidgetItem* previous)
{
    if (m_syncingSelection || current == previous || !current) {
        return;
    }
    m_syncingSelection = true;
    m_languageView->clearSelection();
    m_syncingSelection = false;

    const QString expKey = current->data(Qt::UserRole).toString();
    if (!expKey.isEmpty()) {
        APPLICATION->translations()->selectLanguage(expKey);
    }
}

void LanguageSelectionWidget::filterExperimentalLanguages(const QString& query)
{
    const QString needle = query.trimmed();
    for (int i = 0; i < m_experimentalList->count(); ++i) {
        auto* item = m_experimentalList->item(i);
        if (!item) {
            continue;
        }
        const bool match = needle.isEmpty() || item->text().contains(needle, Qt::CaseInsensitive);
        item->setHidden(!match);
    }
}

void LanguageSelectionWidget::languageSettingChanged(const Setting& /*unused*/, const QVariant& /*unused*/)
{
    auto* translations = APPLICATION->translations();
    const QString key = translations->selectedLanguage();
    m_syncingSelection = true;
    if (TranslationsModel::isExperimentalKey(key)) {
        m_languageView->clearSelection();
        for (int i = 0; i < m_experimentalList->count(); ++i) {
            auto* item = m_experimentalList->item(i);
            if (item && item->data(Qt::UserRole).toString() == key) {
                m_experimentalList->setCurrentItem(item);
                break;
            }
        }
    } else {
        m_experimentalList->clearSelection();
        m_experimentalList->setCurrentRow(-1);
        auto index = translations->selectedIndex();
        m_languageView->setCurrentIndex(index);
    }
    m_syncingSelection = false;
}

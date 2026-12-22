#include "ProjectDescriptionPage.h"

#include "DesktopServices.h"
#include "VariableSizedImageObject.h"

#include <QDebug>

ProjectDescriptionPage::ProjectDescriptionPage(QWidget* parent) : QTextBrowser(parent), m_image_text_object(new VariableSizedImageObject)
{
    m_image_text_object->setParent(this);
    document()->documentLayout()->registerHandler(QTextFormat::ImageObject, m_image_text_object.get());
}

void ProjectDescriptionPage::setMetaEntry(QString entry)
{
    if (m_image_text_object)
        m_image_text_object->setMetaEntry(entry);
}

void ProjectDescriptionPage::flush()
{
    if (m_image_text_object)
        m_image_text_object->flush();
}

void ProjectDescriptionPage::doSetSource(const QUrl& name, QTextDocument::ResourceType type)
{
    // Allow in-page anchor navigation (e.g. #section)
    if (name.isRelative() && name.path().isEmpty() && !name.fragment().isEmpty()) {
        QTextBrowser::doSetSource(name, type);
        return;
    }

    // Enforce strict http/https scheme validation for external links in mod/pack descriptions
    if (openLinks() && openExternalLinks()) {
        DesktopServices::openUrl(name);
        return;
    }

    qWarning() << "Blocked unsafe navigation in ProjectDescriptionPage:" << name.scheme();
}

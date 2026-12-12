/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "utils/AppIdentity.hpp"

#include <KAboutData>
#include <KLocalizedString>

namespace photobook::utils
{

const QString applicationId = QStringLiteral(PHOTOBOOK_APP_ID);
const QString applicationComponentName = QStringLiteral(PHOTOBOOK_COMPONENT_NAME);

void registerApplicationIdentity()
{
    // Must come first: the i18nc() calls below already need the translation domain.
    KLocalizedString::setApplicationDomain(translationDomain);

    const QString displayName =
        PHOTOBOOK_DEVEL ? i18nc("@title The development build's name", "Photobook Dev") : i18nc("@title", "Photobook");
    KAboutData aboutData(applicationComponentName,
                         displayName,
                         QStringLiteral(PHOTOBOOK_VERSION),
                         i18nc("@info:credit", "Photo and video viewer and library"),
                         KAboutLicense::Unknown,
                         i18nc("@info:credit", "© 2026 OesusDevelopmentStudios"));
    aboutData.setLicense(KAboutLicense::GPL_V3, KAboutLicense::OrLaterVersions);
    aboutData.addAuthor(i18nc("@info:credit", "OesusDevelopmentStudios"), i18nc("@info:credit", "Development"));
    aboutData.setHomepage(QStringLiteral("https://github.com/OesusDevelopmentStudios/photobook"));
    // Otherwise KDE's bug tracker, which About pages and crash reports would send users to
    aboutData.setBugAddress(QByteArrayLiteral("https://github.com/OesusDevelopmentStudios/photobook/issues"));
    aboutData.setDesktopFileName(applicationId);
    aboutData.setOrganizationDomain(organizationDomain);

    KAboutData::setApplicationData(aboutData);
}

}  // namespace photobook::utils

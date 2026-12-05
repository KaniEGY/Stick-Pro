/* SPDX-License-Identifier: LGPL-2.0-or-later */
#pragma once
#include <QCoreApplication>
#include <QString>

namespace StickProProfile {
// Set before the first default KSharedConfig or application-specific
// QStandardPaths lookup. Do not rename Krita's translation domain,
// resource formats or the shipped share/krita asset directories.
inline void initializeIdentity()
{
    QCoreApplication::setApplicationName(QStringLiteral("stickpro"));
    QCoreApplication::setOrganizationName(QString());
}
}

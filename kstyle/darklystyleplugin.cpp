
/*************************************************************************
 * Copyright (C) 2014 by Hugo Pereira Da Costa <hugo.pereira@free.fr>    *
 *                                                                       *
 * This program is free software; you can redistribute it and/or modify  *
 * it under the terms of the GNU General Public License as published by  *
 * the Free Software Foundation; either version 2 of the License, or     *
 * (at your option) any later version.                                   *
 *                                                                       *
 * This program is distributed in the hope that it will be useful,       *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 * GNU General Public License for more details.                          *
 *                                                                       *
 * You should have received a copy of the GNU General Public License     *
 * along with this program; if not, write to the                         *
 * Free Software Foundation, Inc.,                                       *
 * 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA .        *
 *************************************************************************/

#include "darklystyleplugin.h"
#include "darklystyle.h"

#include <QApplication>
#include <QCoreApplication>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QQuickStyle>
#endif

namespace Darkly
{

//_________________________________________________
QStyle *StylePlugin::create(const QString &key)
{
    if (key.compare(QStringLiteral("DMT"), Qt::CaseInsensitive) == 0) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        // Qt derives the Quick Controls style name from the QStyle name, so a
        // DMT Widgets app with no explicit Quick style resolves to the
        // nonexistent "DMT" Quick style and fails to load QtQuick.Controls.
        // Only fix that broken derivation: an explicit
        // QT_QUICK_CONTROLS_STYLE (honoured here) or a platform theme that
        // already picked a Quick style (e.g. KDE's org.kde.desktop) is left alone.
        if (QQuickStyle::name().compare(QStringLiteral("DMT"), Qt::CaseInsensitive) == 0) {
            const QString explicitStyle = qEnvironmentVariable("QT_QUICK_CONTROLS_STYLE");
            QQuickStyle::setStyle(explicitStyle.isEmpty() ? QStringLiteral("org.neikon.dmt") : explicitStyle);
        }
#endif
        return new Style;
    }
    return nullptr;
}

//_________________________________________________
QStringList StylePlugin::keys() const
{
    return QStringList(QStringLiteral("DMT"));
}

}

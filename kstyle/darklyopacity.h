// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef darklyopacity_h
#define darklyopacity_h

#include "darklystyleconfigdata.h"

#include <QDialog>
#include <QWidget>

namespace Darkly
{
//* true if QtWindowOpacity applies to this window: a main Qt::Window or a
//* standard (non-fullscreen) QDialog. Fullscreen dialogs keep their opaque
//* path and Dolphin/Konsole keep their own routes.
inline bool qtWindowOpacityApplies(const QWidget *widget, bool isDolphin, bool isKonsole)
{
    return widget && widget->isWindow()
        && (widget->windowType() == Qt::Window || widget->windowType() == Qt::Dialog)
        && !(qobject_cast<const QDialog *>(widget) && widget->isFullScreen())
        && !isDolphin && !isKonsole && StyleConfigData::qtWindowOpacity() < 100;
}
//* opacity (0-100) to paint a translucent area of widget's window with:
//* fully opaque while the window is inactive, if OpaqueInactiveWindows is set
inline int effectiveOpacity(int opacity, const QWidget *widget)
{
    return StyleConfigData::opaqueInactiveWindows() && widget && !widget->isActiveWindow() ? 100 : opacity;
}
}

#endif

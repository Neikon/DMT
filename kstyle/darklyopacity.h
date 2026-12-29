// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef darklyopacity_h
#define darklyopacity_h

#include "darklystyleconfigdata.h"

#include <QDialog>
#include <QWidget>

namespace Darkly
{
inline bool isQtOpacityWindow(const QWidget *widget, bool isDolphin, bool isKonsole)
{
    return widget && widget->isWindow()
        && (widget->windowType() == Qt::Window || widget->windowType() == Qt::Dialog)
        && !(widget->isFullScreen() && (widget->windowType() == Qt::Dialog || qobject_cast<const QDialog *>(widget)))
        && !isDolphin && !isKonsole;
}

inline bool qtWindowOpacityApplies(const QWidget *widget, bool isDolphin, bool isKonsole)
{
    return StyleConfigData::qtWindowOpacity() < 100 && isQtOpacityWindow(widget, isDolphin, isKonsole);
}

//* true when MenuOpacity should make a popup/combo/dialog surface translucent
inline bool menuOpacityTranslucent()
{
    return StyleConfigData::menuOpacity() < 100;
}

inline bool qtSurfaceOpacityApplies(const QWidget *widget, bool isDolphin, bool isKonsole)
{
    return (StyleConfigData::qtWindowOpacity() < 100 || StyleConfigData::qtItemViewOpacity() < 100)
        && isQtOpacityWindow(widget, isDolphin, isKonsole);
}

//* opacity (0-100) to paint a translucent area of widget's window with:
//* fully opaque while the window is inactive, if OpaqueInactiveWindows is set
inline int effectiveOpacity(int opacity, const QWidget *widget)
{
    return StyleConfigData::opaqueInactiveWindows() && widget && !widget->isActiveWindow() ? 100 : opacity;
}
}

#endif

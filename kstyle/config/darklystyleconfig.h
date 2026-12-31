#ifndef darklystyleconfig_h
#define darklystyleconfig_h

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

#include "gtkpalette.h"
#include "plasmapanelopacity.h"
#include "ui_darklystyleconfig.h"

class QComboBox;

namespace Darkly
{

class StyleConfig : public QWidget, Ui::DarklyStyleConfig
{
    Q_OBJECT

public:
    //* constructor
    explicit StyleConfig(QWidget *);

    //* destructor
    virtual ~StyleConfig()
    {
    }

private:
    void savePaletteMode();
    void saveGtkPalette();
    void applyPreset(int index);
    void applyPresetExtras(const QString &preset, const QString &mode, int paletteMode);
    void applyModeChange();
    bool applySchemeForMode(const QString &mode, int paletteMode);
    GtkSurfaceOpacity gtkOpacityControls() const;
    void setGtkOpacityControls(const GtkSurfaceOpacity &opacity);
    int m_savedPaletteMode = 0;
    PlasmaBackgroundOpacities m_savedPlasmaOpacities;
    bool m_savedGtkPaletteEnabled = false;
    bool m_savedVeilEnabled = true;
    QComboBox *_preset = nullptr;
    QComboBox *_mode = nullptr;
    bool m_loadingPreset = false;
    bool m_loading = false;
    std::list<QString> _shadowSizes = {"None", "Small", "Medium", "Large", "VeryLarge"};

Q_SIGNALS:

    //* emitted whenever one option is changed.
    void changed(bool);

public Q_SLOTS:

    //* load setup from config data
    void load();

    //* save current state
    void save();

    //* restore all default values
    void defaults();

    //* reset to saved configuration
    void reset();

protected Q_SLOTS:

    //* update modified state when option is checked/unchecked
    void updateChanged();
};

}
#endif

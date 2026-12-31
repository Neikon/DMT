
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

#include "darklystyleconfig.h"
#include "plasmapanelopacity.h"

#include "../config-darkly.h"
#include "../darkly.h"
#include "darklystyleconfigdata.h"
#include "darklystyleversion.h"
#include <KConfig>
#include <KConfigGroup>
#include <QDateTime>
#include <QDBusConnection>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QFontMetrics>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QStandardPaths>

#include <utility>
#include <KLocalizedString>

extern "C" {
Q_DECL_EXPORT QWidget *allocate_kstyle_config(QWidget *parent)
{
    return new Darkly::StyleConfig(parent);
}
}

namespace
{
constexpr auto veilGroup = "Effect-dmtmotion";
constexpr auto veilKey = "VeilEnabled";

Darkly::GtkSurfaceOpacity savedGtkOpacity()
{
    return {Darkly::StyleConfigData::gtkWindowOpacity(), Darkly::StyleConfigData::gtkHeaderOpacity(), Darkly::StyleConfigData::gtkPopupOpacity(),
            Darkly::StyleConfigData::gtkCardOpacity(), Darkly::StyleConfigData::gtkButtonOpacity(), Darkly::StyleConfigData::gtkInputOpacity(),
            Darkly::StyleConfigData::gtkTabOpacity(), Darkly::StyleConfigData::gtkSelectionOpacity(),
            Darkly::StyleConfigData::popupBackdropBlur()};
}

// The last preset+mode applied from DMT Settings, shown again on the next open.
QString storedPresetName()
{
    const KConfig config(QStringLiteral("dmt-presetrc"), KConfig::NoGlobals);
    return config.group(QStringLiteral("Preset")).readEntry(QStringLiteral("Name"), QString());
}

QString storedPresetMode()
{
    const KConfig config(QStringLiteral("dmt-presetrc"), KConfig::NoGlobals);
    return config.group(QStringLiteral("Preset")).readEntry(QStringLiteral("Mode"), QString());
}

void storePreset(const QString &preset, const QString &mode)
{
    KConfig config(QStringLiteral("dmt-presetrc"), KConfig::NoGlobals);
    auto group = config.group(QStringLiteral("Preset"));
    if (preset.isEmpty())
        group.deleteEntry(QStringLiteral("Name"));
    else
        group.writeEntry(QStringLiteral("Name"), preset);
    if (mode.isEmpty())
        group.deleteEntry(QStringLiteral("Mode"));
    else
        group.writeEntry(QStringLiteral("Mode"), mode);
    config.sync();
}

QString dmtBaseScheme(const QString &scheme)
{
    for (const auto &base : {QStringLiteral("DMTDark"), QStringLiteral("DMTLight")}) {
        if (scheme == base || scheme == base + QLatin1String("Pastel") || scheme == base + QLatin1String("Material"))
            return base;
    }
    return {};
}

// Preset templates are installed under dmt/variants (exposed to
// ~/.local/share/dmt/variants by install.sh, or /usr/share for packages).
QString presetTemplatePath(const QString &name)
{
    const QString rel = QStringLiteral("dmt/variants/") + name;
    const QString found = QStandardPaths::locate(QStandardPaths::GenericDataLocation, rel);
    if (!found.isEmpty())
        return found;
    const QString fallback = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QLatin1Char('/') + rel;
    return QFileInfo::exists(fallback) ? fallback : QString();
}

void backupPresetConfig(const QString &fileName)
{
    const QString src = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QLatin1Char('/') + fileName;
    if (!QFileInfo::exists(src))
        return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/dmt");
    QDir().mkpath(dir);
    const QString dst = dir + QLatin1Char('/') + fileName + QStringLiteral("-backup-")
        + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    QFile::remove(dst);
    QFile::copy(src, dst);
}

// Merge [file][group]key=value sections from a preset template into the
// matching ~/.config files. Plasma's look-and-feel engine ignores these
// files, so presets in DMT Settings write them directly.
bool writeTemplateSections(const QString &path, const QStringList &onlyFiles, const QMap<QString, QString> &replacements = {})
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    struct Entry {
        QString file;
        QString group;
        QString key;
        QString value;
    };
    QVector<Entry> entries;
    QString currentFile;
    QString currentGroup;
    const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            const QString inner = line.mid(1, line.size() - 2);
            const int sep = inner.indexOf(QStringLiteral("]["));
            if (sep < 0) {
                currentFile.clear();
                currentGroup.clear();
                continue;
            }
            currentFile = inner.left(sep);
            currentGroup = inner.mid(sep + 2);
            for (auto it = replacements.constBegin(); it != replacements.constEnd(); ++it)
                currentGroup.replace(it.key(), it.value());
        } else if (!currentFile.isEmpty() && line.contains(QLatin1Char('='))) {
            const int eq = line.indexOf(QLatin1Char('='));
            entries.push_back({currentFile, currentGroup, line.left(eq), line.mid(eq + 1)});
        }
    }

    QMap<QString, KSharedConfigPtr> configs;
    for (const Entry &entry : entries) {
        if (!onlyFiles.contains(entry.file))
            continue;
        if (!configs.contains(entry.file)) {
            backupPresetConfig(entry.file);
            configs.insert(entry.file, KSharedConfig::openConfig(entry.file));
        }
        KConfigGroup group(configs.value(entry.file), entry.group);
        group.writeEntry(entry.key, entry.value);
    }
    for (auto it = configs.constBegin(); it != configs.constEnd(); ++it)
        it.value()->sync();
    // The configs above are the shared cached instances; without a reparse
    // the next load() would resurrect pre-preset values from cache and a
    // later save() would write them back over the preset.
    for (auto it = configs.constBegin(); it != configs.constEnd(); ++it)
        it.value()->reparseConfiguration();
    return !configs.isEmpty();
}

struct PanelBlock {
    int start = -1;
    int end = -1;
};

PanelBlock findPanelBlock(const QStringList &lines)
{
    PanelBlock block;
    for (int i = 0; i < lines.size() && block.start < 0; ++i) {
        if (lines.at(i) != QStringLiteral("plugin=org.kde.panel"))
            continue;
        for (int j = i; j >= 0; --j) {
            const QString &candidate = lines.at(j);
            if (candidate.startsWith(QStringLiteral("[Containments][")) && candidate.endsWith(QLatin1Char(']'))) {
                block.start = j;
                break;
            }
        }
    }
    if (block.start < 0)
        return block;
    const QString header = lines.at(block.start);
    const int firstClose = header.indexOf(QLatin1Char(']'));
    const int secondClose = header.indexOf(QLatin1Char(']'), firstClose + 1);
    const QString prefix = header.left(secondClose + 1);
    block.end = lines.size();
    for (int i = block.start + 1; i < lines.size(); ++i) {
        if (lines.at(i).startsWith(QLatin1Char('[')) && !lines.at(i).startsWith(prefix)) {
            block.end = i;
            break;
        }
    }
    return block;
}

QString currentPanelContainmentId()
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/plasma-org.kde.plasma.desktop-appletsrc");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
    const PanelBlock block = findPanelBlock(lines);
    if (block.start < 0)
        return {};
    const QString header = lines.at(block.start);
    const int sep = header.indexOf(QStringLiteral("]["));
    return header.mid(sep + 2, header.size() - sep - 3);
}

// Replace the panel containment with the preset panel layout, preserving the
// user's pinned apps (launchers=). Returns true if the file changed.
bool applyPanelLayoutTemplate()
{
    const QString templatePath = presetTemplatePath(QStringLiteral("panel-layout"));
    if (templatePath.isEmpty())
        return false;
    QFile templateFile(templatePath);
    if (!templateFile.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    QStringList layoutLines = QString::fromUtf8(templateFile.readAll()).split(QLatin1Char('\n'));
    while (!layoutLines.isEmpty() && layoutLines.constLast().trimmed().isEmpty())
        layoutLines.removeLast();

    const QString appletsPath = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/plasma-org.kde.plasma.desktop-appletsrc");
    QFile appletsFile(appletsPath);
    if (!appletsFile.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    const QStringList oldLines = QString::fromUtf8(appletsFile.readAll()).split(QLatin1Char('\n'));
    const PanelBlock block = findPanelBlock(oldLines);
    if (block.start < 0)
        return false;

    QString launchers;
    for (const QString &line : oldLines) {
        if (line.startsWith(QStringLiteral("launchers=")) && line.size() > 10) {
            launchers = line.mid(10);
            break;
        }
    }
    if (launchers.isEmpty()) {
        QStringList filtered;
        for (const QString &line : layoutLines) {
            if (!line.startsWith(QStringLiteral("launchers=")))
                filtered.append(line);
        }
        layoutLines = filtered;
    } else {
        for (QString &line : layoutLines)
            line.replace(QStringLiteral("__DMT_LAUNCHERS__"), launchers);
    }

    QStringList newLines = oldLines.mid(0, block.start);
    newLines += layoutLines;
    newLines += oldLines.mid(block.end);
    while (!newLines.isEmpty() && newLines.constLast().trimmed().isEmpty())
        newLines.removeLast();
    QStringList oldTrimmed = oldLines;
    while (!oldTrimmed.isEmpty() && oldTrimmed.constLast().trimmed().isEmpty())
        oldTrimmed.removeLast();
    if (newLines == oldTrimmed)
        return false;

    backupPresetConfig(QStringLiteral("plasma-org.kde.plasma.desktop-appletsrc"));
    QFile out(appletsPath);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
        return false;
    out.write((newLines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8());
    return true;
}
}

namespace Darkly
{

//__________________________________________________________________
StyleConfig::StyleConfig(QWidget *parent)
    : QWidget(parent)
{
    setupUi(this);
    _buttonCornerRadius->setSpecialValueText(i18n("auto"));

    auto *presetLabel = new QLabel(i18n("Preset:"), this);
    _preset = new QComboBox(this);
    _preset->setObjectName(QStringLiteral("_preset"));
    presetLabel->setBuddy(_preset);
    _preset->addItem(i18n("Custom"));
    _preset->addItem(i18n("DMT"));
    _preset->addItem(i18n("DMT Frosty"));
    _preset->addItem(i18n("DMT Tokamak"));
    _preset->addItem(i18n("DMT Material"));
    _preset->setToolTip(i18n("Apply a complete DMT preset: every style option, KWin effects and the Plasma panel layout (pinned apps are kept)."));
    auto *modeLabel = new QLabel(i18n("Mode:"), this);
    _mode = new QComboBox(this);
    _mode->setObjectName(QStringLiteral("_mode"));
    modeLabel->setBuddy(_mode);
    _mode->addItem(i18n("Dark"));
    _mode->addItem(i18n("Light"));
    _mode->setToolTip(i18n("Base color scheme and icon pack. Every preset can be used in either mode."));
    auto *presetRow = new QHBoxLayout;
    presetRow->addWidget(presetLabel);
    presetRow->addWidget(_preset);
    presetRow->addWidget(modeLabel);
    presetRow->addWidget(_mode);
    presetRow->addStretch();
    verticalLayout_2->insertLayout(0, presetRow);

    // load setup from configData
    load();

    {
        static const QStringList presetNames = {QString(), QStringLiteral("dmt"), QStringLiteral("frosty"), QStringLiteral("tokamak"),
                                                QStringLiteral("material")};
        QString savedName = storedPresetName();
        QString savedMode = storedPresetMode();
        // Compatibility with presets stored by older versions, where Dark and
        // Light were presets of their own instead of a mode.
        if (savedName == QLatin1String("dark")) {
            savedName = QStringLiteral("dmt");
            savedMode = QStringLiteral("dark");
        } else if (savedName == QLatin1String("light")) {
            savedName = QStringLiteral("dmt");
            savedMode = QStringLiteral("light");
        }
        const int savedIndex = presetNames.indexOf(savedName);
        if (savedIndex > 0) {
            const QSignalBlocker blocker(_preset);
            _preset->setCurrentIndex(savedIndex);
        }
        // The mode follows the current base scheme unless it cannot be detected.
        const KConfig globals(QStringLiteral("kdeglobals"), KConfig::NoGlobals);
        const QString base = dmtBaseScheme(globals.group(QStringLiteral("General")).readEntry(QStringLiteral("ColorScheme"), QString()));
        if (!base.isEmpty())
            savedMode = base == QLatin1String("DMTLight") ? QStringLiteral("light") : QStringLiteral("dark");
        if (savedMode == QLatin1String("dark") || savedMode == QLatin1String("light")) {
            const QSignalBlocker blocker(_mode);
            _mode->setCurrentIndex(savedMode == QLatin1String("light") ? 1 : 0);
        }
    }

    connect(_tabDrawHighlight, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_unifiedTabBarKonsole, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_renderThinSeperatorBetweenTheScrollBar, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_viewDrawFocusIndicator, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_dockWidgetDrawFrame, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_titleWidgetDrawFrame, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_sidePanelDrawFrame, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_menuItemDrawThinFocus, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_roundedRubberBandFrame, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_mnemonicsMode, SIGNAL(currentIndexChanged(int)), SLOT(updateChanged()));
    connect(_animationsEnabled, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_veilEnabled, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_paletteMode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &StyleConfig::updateChanged);
    connect(_gtkPaletteEnabled, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_gtkPaletteEnabled, &QAbstractButton::toggled, _gtkOpacitySettings, &QWidget::setEnabled);
    connect(_popupBackdropBlur, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    for (const auto &[slider, percent] : {std::pair{_gtkWindowOpacity, _gtkWindowOpacityPercent},
                                          std::pair{_gtkHeaderOpacity, _gtkHeaderOpacityPercent},
                                          std::pair{_gtkPopupOpacity, _gtkPopupOpacityPercent},
                                          std::pair{_gtkCardOpacity, _gtkCardOpacityPercent},
                                          std::pair{_gtkButtonOpacity, _gtkButtonOpacityPercent},
                                          std::pair{_gtkInputOpacity, _gtkInputOpacityPercent},
                                          std::pair{_gtkTabOpacity, _gtkTabOpacityPercent},
                                          std::pair{_gtkSelectionOpacity, _gtkSelectionOpacityPercent}}) {
        connect(slider, &QSlider::valueChanged, percent, &QSpinBox::setValue);
        connect(percent, &QSpinBox::valueChanged, slider, &QSlider::setValue);
        connect(slider, &QSlider::valueChanged, this, &StyleConfig::updateChanged);
    }
    connect(_animationsDuration, SIGNAL(valueChanged(int)), SLOT(updateChanged()));
    connect(_lineEditFocusAnimation, SIGNAL(currentIndexChanged(int)), SLOT(updateChanged()));
    connect(_scrollBarAddLineButtons, SIGNAL(currentIndexChanged(int)), SLOT(updateChanged()));
    connect(_scrollBarSubLineButtons, SIGNAL(currentIndexChanged(int)), SLOT(updateChanged()));
    connect(_windowDragMode, SIGNAL(currentIndexChanged(int)), SLOT(updateChanged()));
    connect(_panelOpacity, &QSlider::valueChanged, _panelOpacityPercent, &QSpinBox::setValue);
    connect(_panelOpacityPercent, QOverload<int>::of(&QSpinBox::valueChanged), _panelOpacity, &QSlider::setValue);
    connect(_panelOpacity, &QSlider::valueChanged, this, &StyleConfig::updateChanged);
    connect(_popupOpacity, &QSlider::valueChanged, _popupOpacityPercent, &QSpinBox::setValue);
    connect(_popupOpacityPercent, QOverload<int>::of(&QSpinBox::valueChanged), _popupOpacity, &QSlider::setValue);
    connect(_popupOpacity, &QSlider::valueChanged, this, &StyleConfig::updateChanged);
    connect(_controlsOpacity, &QSlider::valueChanged, _controlsOpacityPercent, &QSpinBox::setValue);
    connect(_controlsOpacityPercent, QOverload<int>::of(&QSpinBox::valueChanged), _controlsOpacity, &QSlider::setValue);
    connect(_controlsOpacity, &QSlider::valueChanged, this, &StyleConfig::updateChanged);

    for (const auto &[slider, percent] : {std::pair{_qtWindowOpacity, _qtWindowOpacityPercent},
                                          std::pair{_qtItemViewOpacity, _qtItemViewOpacityPercent},
                                          std::pair{_qtButtonOpacity, _qtButtonOpacityPercent},
                                          std::pair{_qtInputOpacity, _qtInputOpacityPercent},
                                          std::pair{_qtTabOpacity, _qtTabOpacityPercent},
                                          std::pair{_qtSelectionOpacity, _qtSelectionOpacityPercent}}) {
        connect(slider, &QSlider::valueChanged, percent, &QSpinBox::setValue);
        connect(percent, qOverload<int>(&QSpinBox::valueChanged), slider, &QSlider::setValue);
        connect(slider, &QSlider::valueChanged, this, &StyleConfig::updateChanged);
    }
    connect(_menuOpacity, &QAbstractSlider::valueChanged, this, &StyleConfig::updateChanged);
    connect(_menuOpacity, SIGNAL(valueChanged(int)), _menuOpacitySpinBox, SLOT(setValue(int)));
    connect(_menuOpacitySpinBox, SIGNAL(valueChanged(int)), _menuOpacity, SLOT(setValue(int)));

    connect(_sidebarOpacity, &QAbstractSlider::valueChanged, this, &StyleConfig::updateChanged);
    connect(_sidebarOpacity, SIGNAL(valueChanged(int)), _sidebarOpacitySpinBox, SLOT(setValue(int)));
    connect(_sidebarOpacitySpinBox, SIGNAL(valueChanged(int)), _sidebarOpacity, SLOT(setValue(int)));

    connect(_viewOpacity, &QAbstractSlider::valueChanged, this, &StyleConfig::updateChanged);
    connect(_viewOpacity, SIGNAL(valueChanged(int)), _viewOpacitySpinBox, SLOT(setValue(int)));
    connect(_viewOpacitySpinBox, SIGNAL(valueChanged(int)), _viewOpacity, SLOT(setValue(int)));

    connect(_tabBarDrawCenteredTabs, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_menuBarOpacity, &QAbstractSlider::valueChanged, this, &StyleConfig::updateChanged);
    connect(_menuBarOpacity, SIGNAL(valueChanged(int)), _menuBarOpacitySpinBox, SLOT(setValue(int)));
    connect(_menuBarOpacitySpinBox, SIGNAL(valueChanged(int)), _menuBarOpacity, SLOT(setValue(int)));

    connect(_toolBarOpacity, &QAbstractSlider::valueChanged, this, &StyleConfig::updateChanged);
    connect(_toolBarOpacity, SIGNAL(valueChanged(int)), _toolBarOpacitySpinBox, SLOT(setValue(int)));
    connect(_toolBarOpacitySpinBox, SIGNAL(valueChanged(int)), _toolBarOpacity, SLOT(setValue(int)));

    connect(_tabBarOpacity, &QAbstractSlider::valueChanged, this, &StyleConfig::updateChanged);
    connect(_tabBarOpacity, SIGNAL(valueChanged(int)), _tabBarOpacitySpinBox, SLOT(setValue(int)));
    connect(_tabBarOpacitySpinBox, SIGNAL(valueChanged(int)), _tabBarOpacity, SLOT(setValue(int)));

    connect(_altRowOpacity, &QAbstractSlider::valueChanged, this, &StyleConfig::updateChanged);
    connect(_altRowOpacity, SIGNAL(valueChanged(int)), _altRowOpacitySpinBox, SLOT(setValue(int)));
    connect(_altRowOpacitySpinBox, SIGNAL(valueChanged(int)), _altRowOpacity, SLOT(setValue(int)));

    connect(_opaqueInactiveWindows, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);

    connect(_kTextEditDrawFrame, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);

    connect(_widgetDrawShadow, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_widgetToolBarShadow, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_shadowSize, SIGNAL(currentIndexChanged(int)), SLOT(updateChanged()));
    connect(_shadowColor, &KColorCombo::activated, this, &StyleConfig::updateChanged);
    connect(_shadowStrength, SIGNAL(valueChanged(int)), _shadowStrength, SLOT(setValue(int)));
    connect(_shadowIntensity, SIGNAL(currentIndexChanged(int)), SLOT(updateChanged()));

    connect(_scrollableMenu, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_oldTabbar, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_adjustToDarkThemes, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_tabBGColor, &KColorButton::changed, this, &StyleConfig::updateChanged);

    connect(_tabBarAltStyle, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_tabBarConnectedStyle, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_cornerRadius, SIGNAL(valueChanged(int)), SLOT(updateChanged()));
    connect(_buttonCornerRadius, SIGNAL(valueChanged(int)), SLOT(updateChanged()));
    connect(_tabUseHighlightColor, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_tabUseBrighterCloseIcon, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_disableDolphinUrlNavigatorBackground, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_tabsHeight, &QAbstractSlider::valueChanged, this, &StyleConfig::updateChanged);

    connect(_buttonHeight, SIGNAL(valueChanged(int)), SLOT(updateChanged()));
    connect(_buttonWidth, SIGNAL(valueChanged(int)), SLOT(updateChanged()));
    connect(_menuItemHeight, SIGNAL(valueChanged(int)), SLOT(updateChanged()));
    connect(_fancyMargins, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_useNewCheckBox, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_quickSwitchStyle, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_documentModeTabs, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_noOutline, &QAbstractButton::toggled, this, &StyleConfig::updateChanged);
    connect(_terminalInactiveTint, &KColorButton::changed, this, &StyleConfig::updateChanged);
    connect(_preset, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &StyleConfig::applyPreset);
    connect(_mode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &StyleConfig::applyModeChange);
}

//__________________________________________________________________
void StyleConfig::applyPreset(int index)
{
    static const QStringList variants = {QString(), QStringLiteral("dmt"), QStringLiteral("frosty"), QStringLiteral("tokamak"),
                                         QStringLiteral("material")};
    if (index <= 0 || index >= variants.size())
        return;
    const QString variant = variants.at(index);

    m_loadingPreset = true;
    if (variant == QLatin1String("dmt")) {
        StyleConfigData::self()->setDefaults();
        StyleConfigData::self()->save();
        defaults();
    } else {
        const QString path = presetTemplatePath(QStringLiteral("dmtrc-") + variant);
        if (path.isEmpty()) {
            QMessageBox::warning(this, i18n("DMT Settings"), i18n("Preset template not found: %1", QStringLiteral("dmtrc-") + variant));
            const QSignalBlocker blocker(_preset);
            _preset->setCurrentIndex(0);
            m_loadingPreset = false;
            return;
        }
        writeTemplateSections(path, {QStringLiteral("dmtrc"), QStringLiteral("darklyrc")});
        load();
        // load() cannot uncheck a checked exclusive radio via setChecked(false),
        // so select the tab-style radio the preset data asks for explicitly.
        if (StyleConfigData::tabBarConnectedStyle())
            _tabBarConnectedStyle->setChecked(true);
        else if (StyleConfigData::tabBarAltStyle())
            _tabBarAltStyle->setChecked(true);
        else if (StyleConfigData::oldTabbar())
            _oldTabbar->setChecked(true);
        else
            _defaultTabbar->setChecked(true);
    }

    const int paletteMode = variant == QLatin1String("material") ? 2
        : (variant == QLatin1String("frosty") || variant == QLatin1String("tokamak")) ? 1
                                                                                       : 0;
    _paletteMode->setCurrentIndex(paletteMode);

    PlasmaBackgroundOpacities panelOpacities{};
    if (variant == QLatin1String("frosty"))
        panelOpacities = {70, 70, 70};
    if (_panelOpacity->isEnabled()) {
        _panelOpacity->setValue(panelOpacities.panel);
        _panelOpacityPercent->setValue(panelOpacities.panel);
        _popupOpacity->setValue(panelOpacities.popup);
        _popupOpacityPercent->setValue(panelOpacities.popup);
        _controlsOpacity->setValue(panelOpacities.controls);
        _controlsOpacityPercent->setValue(panelOpacities.controls);
        if (applyPlasmaBackgroundOpacities(panelOpacities)) {
            m_savedPlasmaOpacities = panelOpacities;
        } else {
            _panelOpacity->setValue(m_savedPlasmaOpacities.panel);
            _panelOpacityPercent->setValue(m_savedPlasmaOpacities.panel);
            _popupOpacity->setValue(m_savedPlasmaOpacities.popup);
            _popupOpacityPercent->setValue(m_savedPlasmaOpacities.popup);
            _controlsOpacity->setValue(m_savedPlasmaOpacities.controls);
            _controlsOpacityPercent->setValue(m_savedPlasmaOpacities.controls);
            QMessageBox::warning(this, i18n("DMT Settings"), i18n("Could not apply the Plasma panel, popup and control opacity."));
        }
    }

    _veilEnabled->setChecked(false);
    const QString mode = _mode->currentIndex() == 1 ? QStringLiteral("light") : QStringLiteral("dark");
    applyPresetExtras(variant, mode, paletteMode);
    updateChanged();
    storePreset(variant, mode);
    m_loadingPreset = false;
}

// Switch the base (Dark/Light) while keeping the active preset's flavor:
// apply the shipped base scheme first, then let dmt-material-colors
// generate and apply the flavor scheme for that base.
bool StyleConfig::applySchemeForMode(const QString &mode, int paletteMode)
{
    const QString baseScheme = mode == QLatin1String("light") ? QStringLiteral("DMTLight") : QStringLiteral("DMTDark");
    QProcess applyBase;
    applyBase.start(QStringLiteral("plasma-apply-colorscheme"), {baseScheme});
    if (!(applyBase.waitForFinished(12000) && applyBase.exitStatus() == QProcess::NormalExit && applyBase.exitCode() == 0))
        return false;
    if (paletteMode == 0) {
        _paletteMode->setCurrentIndex(0);
        m_savedPaletteMode = 0;
        return true;
    }
    const QString flavor = paletteMode == 2 ? QStringLiteral("material") : QStringLiteral("pastel");
    QProcess applyFlavor;
    applyFlavor.start(QStringLiteral("dmt-material-colors"), {QStringLiteral("--select"), flavor});
    if (applyFlavor.waitForFinished(12000) && applyFlavor.exitStatus() == QProcess::NormalExit && applyFlavor.exitCode() == 0) {
        _paletteMode->setCurrentIndex(paletteMode);
        m_savedPaletteMode = paletteMode;
        return true;
    }
    return false;
}

void StyleConfig::applyModeChange()
{
    if (m_loadingPreset || m_loading)
        return;
    static const QStringList presetNames = {QString(), QStringLiteral("dmt"), QStringLiteral("frosty"), QStringLiteral("tokamak"),
                                            QStringLiteral("material")};
    const int presetIndex = _preset->currentIndex();
    const QString preset = presetIndex > 0 && presetIndex < presetNames.size() ? presetNames.at(presetIndex) : QString();
    const int flavor = preset == QLatin1String("frosty") || preset == QLatin1String("tokamak") ? 1
        : preset == QLatin1String("material") ? 2
                                              : _paletteMode->currentIndex();
    const QString mode = _mode->currentIndex() == 1 ? QStringLiteral("light") : QStringLiteral("dark");

    m_loadingPreset = true;
    if (!applySchemeForMode(mode, flavor))
        QMessageBox::warning(this, i18n("DMT Settings"), i18n("Could not apply the DMT color scheme."));
    {
        const QString iconTheme = mode == QLatin1String("light") ? QStringLiteral("DMT-Tokamak Light") : QStringLiteral("DMT-Tokamak Dark");
        auto iconsConfig = KSharedConfig::openConfig(QStringLiteral("kdeglobals"));
        KConfigGroup icons(iconsConfig, QStringLiteral("Icons"));
        icons.writeEntry(QStringLiteral("Theme"), iconTheme, KConfig::Notify);
        iconsConfig->sync();
    }
    storePreset(preset, mode);
    updateChanged();
    m_loadingPreset = false;
}

// Settings Plasma's Global Theme engine cannot apply (KWin effects, panel
// view, kdeglobals extras) plus the panel layout, whose pinned apps are kept.
void StyleConfig::applyPresetExtras(const QString &variant, const QString &mode, int paletteMode)
{
    const QVector<QStringList> sharedExtras = {
        {QStringLiteral("kwinrc"), QStringLiteral("Plugins"), QStringLiteral("better_blur_dxEnabled"), QStringLiteral("true")},
        {QStringLiteral("kwinrc"), QStringLiteral("Plugins"), QStringLiteral("blurEnabled"), QStringLiteral("false")},
        {QStringLiteral("kwinrc"), QStringLiteral("Plugins"), QStringLiteral("dialogparentEnabled"), QStringLiteral("false")},
        {QStringLiteral("kwinrc"), QStringLiteral("Plugins"), QStringLiteral("dmtmotionEnabled"), QStringLiteral("true")},
        {QStringLiteral("kwinrc"), QStringLiteral("Plugins"), QStringLiteral("maximizeEnabled"), QStringLiteral("false")},
        {QStringLiteral("kwinrc"), QStringLiteral("Plugins"), QStringLiteral("squashEnabled"), QStringLiteral("false")},
        {QStringLiteral("kwinrc"), QStringLiteral("Effect-dmtmotion"), QStringLiteral("VeilEnabled"), QStringLiteral("false")},
        {QStringLiteral("kwinrc"), QStringLiteral("Effect-better-blur-dx"), QStringLiteral("BlurDecorations"), QStringLiteral("true")},
        {QStringLiteral("kwinrc"), QStringLiteral("Effect-better-blur-dx"), QStringLiteral("BlurDocks"), QStringLiteral("true")},
        {QStringLiteral("kwinrc"), QStringLiteral("Effect-better-blur-dx"), QStringLiteral("BlurMatching"), QStringLiteral("false")},
        {QStringLiteral("kwinrc"), QStringLiteral("Effect-better-blur-dx"), QStringLiteral("BlurMenus"), QStringLiteral("true")},
        {QStringLiteral("kwinrc"), QStringLiteral("Effect-better-blur-dx"), QStringLiteral("BlurNonMatching"), QStringLiteral("true")},
        {QStringLiteral("kwinrc"), QStringLiteral("Effect-better-blur-dx"), QStringLiteral("BlurStrength"), QStringLiteral("12")},
        {QStringLiteral("kwinrc"), QStringLiteral("Effect-better-blur-dx"), QStringLiteral("CornerRadius"), QStringLiteral("12")},
        {QStringLiteral("kwinrc"), QStringLiteral("Effect-better-blur-dx"), QStringLiteral("WindowClasses"), QString()},
        {QStringLiteral("kwinrc"), QStringLiteral("org.kde.kdecoration2"), QStringLiteral("ButtonsOnLeft"), QStringLiteral("M")},
        {QStringLiteral("kwinrc"), QStringLiteral("org.kde.kdecoration2"), QStringLiteral("ButtonsOnRight"), QStringLiteral("IAX")},
        {QStringLiteral("kdeglobals"), QStringLiteral("KDE"), QStringLiteral("contrast"), QStringLiteral("7")},
        {QStringLiteral("kdeglobals"), QStringLiteral("KDE"), QStringLiteral("frameContrast"), QStringLiteral("0.2")},
        {QStringLiteral("kdeglobals"), QStringLiteral("KDE"), QStringLiteral("unionStyle"), QStringLiteral("tokamak")},
        {QStringLiteral("kdeglobals"), QStringLiteral("Plugins"), QStringLiteral("dmtmotionEnabled"), QStringLiteral("true")},
    };
    QMap<QString, KSharedConfigPtr> configs;
    for (const QStringList &row : sharedExtras) {
        if (!configs.contains(row.at(0))) {
            backupPresetConfig(row.at(0));
            configs.insert(row.at(0), KSharedConfig::openConfig(row.at(0)));
        }
        KConfigGroup group(configs.value(row.at(0)), row.at(1));
        group.writeEntry(row.at(2), row.at(3));
    }
    for (auto it = configs.constBegin(); it != configs.constEnd(); ++it)
        it.value()->sync();

    const QString path = presetTemplatePath(QStringLiteral("dmtrc-") + variant);
    if (!path.isEmpty()) {
        QMap<QString, QString> replacements;
        const QString panelId = currentPanelContainmentId();
        if (!panelId.isEmpty())
            replacements.insert(QStringLiteral("Panel 656"), QStringLiteral("Panel ") + panelId);
        writeTemplateSections(path, {QStringLiteral("plasmashellrc")}, replacements);
    }

    const bool panelChanged = applyPanelLayoutTemplate();

    if (!applySchemeForMode(mode, paletteMode))
        QMessageBox::warning(this, i18n("DMT Settings"), i18n("Could not apply the DMT color scheme."));

    _veilEnabled->setChecked(false);
    m_savedVeilEnabled = false;

    {
        const QString iconTheme = mode == QLatin1String("light") ? QStringLiteral("DMT-Tokamak Light") : QStringLiteral("DMT-Tokamak Dark");
        auto iconsConfig = KSharedConfig::openConfig(QStringLiteral("kdeglobals"));
        KConfigGroup icons(iconsConfig, QStringLiteral("Icons"));
        icons.writeEntry(QStringLiteral("Theme"), iconTheme, KConfig::Notify);
        iconsConfig->sync();
    }

    QDBusMessage reload = QDBusMessage::createSignal(QStringLiteral("/KWin"), QStringLiteral("org.kde.KWin"), QStringLiteral("reloadConfig"));
    QDBusConnection::sessionBus().send(reload);
    QDBusMessage reconfigure = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/Effects"),
                                                              QStringLiteral("org.kde.kwin.Effects"), QStringLiteral("reconfigureEffect"));
    reconfigure << QStringLiteral("dmtmotion");
    QDBusConnection::sessionBus().asyncCall(reconfigure);
    QDBusMessage reparse = QDBusMessage::createSignal(QStringLiteral("/DMTStyle"), QStringLiteral("org.kde.DMT.Style"),
                                                      QStringLiteral("reparseConfiguration"));
    QDBusConnection::sessionBus().send(reparse);

    if (panelChanged) {
        // Repeated preset applications must not trip systemd's start limit.
        QProcess::execute(QStringLiteral("systemctl"), {QStringLiteral("--user"), QStringLiteral("reset-failed"), QStringLiteral("plasma-plasmashell.service")});
        QProcess::startDetached(QStringLiteral("systemctl"), {QStringLiteral("--user"), QStringLiteral("restart"), QStringLiteral("plasma-plasmashell.service")});
    }
}

//__________________________________________________________________
void StyleConfig::save()
{
    // [Common] CornerRadius is also the decoration fallback, so a change
    // here must refresh the GTK CSS and tell KWin to reload afterwards.
    // ButtonCornerRadius only affects the GTK CSS, so it refreshes too but
    // never reloads KWin.
    const int previousCornerRadius = StyleConfigData::cornerRadius();
    const int previousButtonCornerRadius = StyleConfigData::buttonCornerRadius();
    StyleConfigData::setTabDrawHighlight(_tabDrawHighlight->isChecked());
    StyleConfigData::setUnifiedTabBarKonsole(_unifiedTabBarKonsole->isChecked());
    StyleConfigData::setRenderThinSeperatorBetweenTheScrollBar(_renderThinSeperatorBetweenTheScrollBar->isChecked());
    StyleConfigData::setViewDrawFocusIndicator(_viewDrawFocusIndicator->isChecked());
    StyleConfigData::setDockWidgetDrawFrame(_dockWidgetDrawFrame->isChecked());
    StyleConfigData::setTitleWidgetDrawFrame(_titleWidgetDrawFrame->isChecked());
    StyleConfigData::setSidePanelDrawFrame(_sidePanelDrawFrame->isChecked());
    StyleConfigData::setMenuItemDrawStrongFocus(!_menuItemDrawThinFocus->isChecked());
    StyleConfigData::setRoundedRubberBandFrame(_roundedRubberBandFrame->isChecked());
    StyleConfigData::setMnemonicsMode(_mnemonicsMode->currentIndex());
    StyleConfigData::setScrollBarAddLineButtons(_scrollBarAddLineButtons->currentIndex());
    StyleConfigData::setScrollBarSubLineButtons(_scrollBarSubLineButtons->currentIndex());
    StyleConfigData::setAnimationsEnabled(_animationsEnabled->isChecked());
    StyleConfigData::setTabBarDrawCenteredTabs(_tabBarDrawCenteredTabs->isChecked());
    StyleConfigData::setAnimationsDuration(_animationsDuration->value());
    StyleConfigData::setLineEditFocusAnimation(_lineEditFocusAnimation->currentIndex());
    StyleConfigData::setWindowDragMode(_windowDragMode->currentIndex());
    StyleConfigData::setQtWindowOpacity(_qtWindowOpacity->value());
    StyleConfigData::setQtItemViewOpacity(_qtItemViewOpacity->value());
    StyleConfigData::setQtButtonOpacity(_qtButtonOpacity->value());
    StyleConfigData::setQtInputOpacity(_qtInputOpacity->value());
    StyleConfigData::setQtTabOpacity(_qtTabOpacity->value());
    StyleConfigData::setQtSelectionOpacity(_qtSelectionOpacity->value());
    StyleConfigData::setMenuOpacity(_menuOpacity->value());
    StyleConfigData::setDolphinSidebarOpacity(_sidebarOpacity->value());
    StyleConfigData::setDolphinViewOpacity(_viewOpacity->value());
    StyleConfigData::setMenuBarOpacity(_menuBarOpacity->value());
    StyleConfigData::setToolBarOpacity(_toolBarOpacity->value());
    StyleConfigData::setTabBarOpacity(_tabBarOpacity->value());
    StyleConfigData::setDolphinAltRowOpacity(_altRowOpacity->value());
    StyleConfigData::setOpaqueInactiveWindows(_opaqueInactiveWindows->isChecked());
    StyleConfigData::setKTextEditDrawFrame(_kTextEditDrawFrame->isChecked());
    StyleConfigData::setWidgetDrawShadow(_widgetDrawShadow->isChecked());
    StyleConfigData::setWidgetToolBarShadow(_widgetToolBarShadow->isChecked());
    StyleConfigData::setShadowSize(_shadowSize->currentIndex());
    StyleConfigData::setShadowColor(_shadowColor->color());
    StyleConfigData::setShadowStrength(_shadowStrength->value());
    StyleConfigData::setShadowIntensity(_shadowIntensity->currentIndex());
    StyleConfigData::setScrollableMenu(_scrollableMenu->isChecked());
    StyleConfigData::setOldTabbar(_oldTabbar->isChecked());
    StyleConfigData::setAdjustToDarkThemes(_adjustToDarkThemes->isChecked());
    StyleConfigData::setTabBGColor(_tabBGColor->color());
    StyleConfigData::setTabBarAltStyle(_tabBarAltStyle->isChecked());
    StyleConfigData::setTabBarConnectedStyle(_tabBarConnectedStyle->isChecked());
    StyleConfigData::setCornerRadius(_cornerRadius->value());
    StyleConfigData::setButtonCornerRadius(_buttonCornerRadius->value());
    StyleConfigData::setTabUseHighlightColor(_tabUseHighlightColor->isChecked());
    StyleConfigData::setTabUseBrighterCloseIcon(_tabUseBrighterCloseIcon->isChecked());
    StyleConfigData::setDisableDolphinUrlNavigatorBackground(_disableDolphinUrlNavigatorBackground->isChecked());
    StyleConfigData::setTabsHeight(_tabsHeight->value());
    StyleConfigData::setButtonHeight(_buttonHeight->value());
    StyleConfigData::setButtonWidth(_buttonWidth->value());
    StyleConfigData::setMenuItemHeight(_menuItemHeight->value());
    StyleConfigData::setFancyMargins(_fancyMargins->isChecked());
    StyleConfigData::setUseNewCheckBox(_useNewCheckBox->isChecked());
    StyleConfigData::setQuickSwitchStyle(_quickSwitchStyle->isChecked());
    StyleConfigData::setDocumentModeTabs(_documentModeTabs->isChecked());
    StyleConfigData::setNoOutline(_noOutline->isChecked());
    StyleConfigData::setTerminalInactiveTint(_terminalInactiveTint->color());

    saveGtkPalette();
    StyleConfigData::self()->save();
    if (_cornerRadius->value() != previousCornerRadius || _buttonCornerRadius->value() != previousButtonCornerRadius) {
        refreshGtkPalette();
    }
    if (_cornerRadius->value() != previousCornerRadius) {
        QDBusMessage message = QDBusMessage::createSignal(QStringLiteral("/KWin"), QStringLiteral("org.kde.KWin"), QStringLiteral("reloadConfig"));
        QDBusConnection::sessionBus().send(message);
    }
    savePaletteMode();
    const PlasmaBackgroundOpacities plasmaOpacities{_panelOpacity->value(), _popupOpacity->value(), _controlsOpacity->value()};
    if (_panelOpacity->isEnabled() && plasmaOpacities != m_savedPlasmaOpacities) {
        if (applyPlasmaBackgroundOpacities(plasmaOpacities)) {
            m_savedPlasmaOpacities = plasmaOpacities;
        } else {
            _panelOpacity->setValue(m_savedPlasmaOpacities.panel);
            _panelOpacityPercent->setValue(m_savedPlasmaOpacities.panel);
            _popupOpacity->setValue(m_savedPlasmaOpacities.popup);
            _popupOpacityPercent->setValue(m_savedPlasmaOpacities.popup);
            _controlsOpacity->setValue(m_savedPlasmaOpacities.controls);
            _controlsOpacityPercent->setValue(m_savedPlasmaOpacities.controls);
            QMessageBox::warning(this, i18n("DMT Settings"), i18n("Could not apply the Plasma panel, popup and control opacity."));
        }
    }

    const bool veilEnabled = _veilEnabled->isChecked();
    if (veilEnabled != m_savedVeilEnabled) {
        KConfig config(QStringLiteral("kwinrc"), KConfig::NoGlobals);
        auto group = config.group(veilGroup);
        group.writeEntry(veilKey, veilEnabled);
        if (group.readEntry(veilKey, true) == veilEnabled && config.sync()) {
            m_savedVeilEnabled = veilEnabled;
            QDBusMessage reconfigure = QDBusMessage::createMethodCall(
                QStringLiteral("org.kde.KWin"), QStringLiteral("/Effects"),
                QStringLiteral("org.kde.kwin.Effects"), QStringLiteral("reconfigureEffect"));
            reconfigure << QStringLiteral("dmtmotion");
            QDBusConnection::sessionBus().asyncCall(reconfigure);
        } else {
            _veilEnabled->setChecked(m_savedVeilEnabled);
            QMessageBox::warning(this, i18n("DMT Settings"), i18n("Could not save the Veil setting."));
        }
    }

    // emit dbus signal
    QDBusMessage message(
        QDBusMessage::createSignal(QStringLiteral("/DMTStyle"), QStringLiteral("org.kde.DMT.Style"), QStringLiteral("reparseConfiguration")));
    QDBusConnection::sessionBus().send(message);
}

GtkSurfaceOpacity StyleConfig::gtkOpacityControls() const
{
    return {_gtkWindowOpacity->value(), _gtkHeaderOpacity->value(), _gtkPopupOpacity->value(), _gtkCardOpacity->value(),
            _gtkButtonOpacity->value(), _gtkInputOpacity->value(), _gtkTabOpacity->value(), _gtkSelectionOpacity->value(),
            _popupBackdropBlur->isChecked()};
}

void StyleConfig::setGtkOpacityControls(const GtkSurfaceOpacity &opacity)
{
    _gtkWindowOpacity->setValue(opacity.window);
    _gtkWindowOpacityPercent->setValue(opacity.window);
    _gtkHeaderOpacity->setValue(opacity.header);
    _gtkHeaderOpacityPercent->setValue(opacity.header);
    _gtkPopupOpacity->setValue(opacity.popup);
    _gtkPopupOpacityPercent->setValue(opacity.popup);
    _gtkCardOpacity->setValue(opacity.card);
    _gtkCardOpacityPercent->setValue(opacity.card);
    _gtkButtonOpacity->setValue(opacity.button);
    _gtkButtonOpacityPercent->setValue(opacity.button);
    _gtkInputOpacity->setValue(opacity.input);
    _gtkInputOpacityPercent->setValue(opacity.input);
    _gtkTabOpacity->setValue(opacity.tab);
    _gtkTabOpacityPercent->setValue(opacity.tab);
    _gtkSelectionOpacity->setValue(opacity.selection);
    _gtkSelectionOpacityPercent->setValue(opacity.selection);
    _popupBackdropBlur->setChecked(opacity.popupBackdropBlur);
}

void StyleConfig::saveGtkPalette()
{
    const bool enabled = _gtkPaletteEnabled->isChecked();
    const auto opacity = gtkOpacityControls();
    const auto previous = savedGtkOpacity();
    if ((enabled != m_savedGtkPaletteEnabled || (enabled && opacity != previous))
        && !applyGtkPalette(enabled, opacity)) {
        _gtkPaletteEnabled->setChecked(m_savedGtkPaletteEnabled);
        setGtkOpacityControls(previous);
        QMessageBox::warning(this, i18n("DMT Settings"),
                             i18n("Could not update the GTK stylesheets. Make sure Plasma’s GTK integration is installed and the user stylesheets are writable."));
        return;
    }

    m_savedGtkPaletteEnabled = enabled;
    StyleConfigData::setPopupBackdropBlur(opacity.popupBackdropBlur);
    StyleConfigData::setGtkWindowOpacity(opacity.window);
    StyleConfigData::setGtkHeaderOpacity(opacity.header);
    StyleConfigData::setGtkPopupOpacity(opacity.popup);
    StyleConfigData::setGtkCardOpacity(opacity.card);
    StyleConfigData::setGtkButtonOpacity(opacity.button);
    StyleConfigData::setGtkInputOpacity(opacity.input);
    StyleConfigData::setGtkTabOpacity(opacity.tab);
    StyleConfigData::setGtkSelectionOpacity(opacity.selection);
}

void StyleConfig::savePaletteMode()
{
    const int mode = _paletteMode->currentIndex();
    if (mode == m_savedPaletteMode)
        return;

    const QStringList modes{QStringLiteral("fixed"), QStringLiteral("pastel"), QStringLiteral("material")};
    QProcess apply;
    apply.start(QStringLiteral("dmt-material-colors"), {QStringLiteral("--select"), modes.at(mode)});
    if (apply.waitForFinished(12000) && apply.exitStatus() == QProcess::NormalExit && apply.exitCode() == 0) {
        m_savedPaletteMode = mode;
        return;
    }

    _paletteMode->setCurrentIndex(m_savedPaletteMode);
    QMessageBox::warning(this, i18n("DMT Settings"), i18n("Could not apply the DMT color scheme."));
}

//__________________________________________________________________
void StyleConfig::defaults()
{
    StyleConfigData::self()->setDefaults();
    load();
    // load() reloads from disk, resurrecting a previously saved radio; the
    // default tab style is Darkly (no tab-style flag set).
    _defaultTabbar->setChecked(true);
    _oldTabbar->setChecked(false);
    _tabBarAltStyle->setChecked(false);
    _tabBarConnectedStyle->setChecked(false);
    _quickSwitchStyle->setChecked(true);
    if (_veilEnabled->isEnabled())
        _veilEnabled->setChecked(true);
    if (_paletteMode->isEnabled())
        _paletteMode->setCurrentIndex(0);
    _gtkPaletteEnabled->setChecked(false);
    setGtkOpacityControls({});
    _qtWindowOpacity->setValue(100);
    _qtItemViewOpacity->setValue(100);
    _qtButtonOpacity->setValue(100);
    _qtInputOpacity->setValue(100);
    _qtTabOpacity->setValue(100);
    _qtSelectionOpacity->setValue(100);
    if (_panelOpacity->isEnabled()) {
        _panelOpacity->setValue(defaultPanelOpacity);
        _popupOpacity->setValue(defaultPopupOpacity);
        _controlsOpacity->setValue(defaultControlsOpacity);
    }
}

//__________________________________________________________________
void StyleConfig::reset()
{
    // reparse configuration
    load();
}

//__________________________________________________________________
void StyleConfig::updateChanged()
{
    if (!m_loadingPreset && !m_loading && _preset && _preset->currentIndex() > 0) {
        const QSignalBlocker blocker(_preset);
        _preset->setCurrentIndex(0);
        storePreset(QString(), QString());
    }

    bool modified(false);

    // check if any value was modified
    if (_tabDrawHighlight->isChecked() != StyleConfigData::tabDrawHighlight())
        modified = true;
    else if (_unifiedTabBarKonsole->isChecked() != StyleConfigData::unifiedTabBarKonsole())
        modified = true;
    else if (_renderThinSeperatorBetweenTheScrollBar->isChecked() != StyleConfigData::renderThinSeperatorBetweenTheScrollBar())
        modified = true;
    else if (_viewDrawFocusIndicator->isChecked() != StyleConfigData::viewDrawFocusIndicator())
        modified = true;
    else if (_dockWidgetDrawFrame->isChecked() != StyleConfigData::dockWidgetDrawFrame())
        modified = true;
    else if (_titleWidgetDrawFrame->isChecked() != StyleConfigData::titleWidgetDrawFrame())
        modified = true;
    else if (_sidePanelDrawFrame->isChecked() != StyleConfigData::sidePanelDrawFrame())
        modified = true;
    else if (_menuItemDrawThinFocus->isChecked() == StyleConfigData::menuItemDrawStrongFocus())
        modified = true;
    else if (_roundedRubberBandFrame->isChecked() == StyleConfigData::roundedRubberBandFrame())
        modified = true;
    else if (_mnemonicsMode->currentIndex() != StyleConfigData::mnemonicsMode())
        modified = true;
    else if (_scrollBarAddLineButtons->currentIndex() != StyleConfigData::scrollBarAddLineButtons())
        modified = true;
    else if (_scrollBarSubLineButtons->currentIndex() != StyleConfigData::scrollBarSubLineButtons())
        modified = true;
    else if (_animationsEnabled->isChecked() != StyleConfigData::animationsEnabled())
        modified = true;
    else if (_animationsDuration->value() != StyleConfigData::animationsDuration())
        modified = true;
    else if (_lineEditFocusAnimation->currentIndex() != StyleConfigData::lineEditFocusAnimation())
        modified = true;
    else if (_windowDragMode->currentIndex() != StyleConfigData::windowDragMode())
        modified = true;
    else if (_qtWindowOpacity->value() != StyleConfigData::qtWindowOpacity()
             || _qtItemViewOpacity->value() != StyleConfigData::qtItemViewOpacity()
             || _qtButtonOpacity->value() != StyleConfigData::qtButtonOpacity()
             || _qtInputOpacity->value() != StyleConfigData::qtInputOpacity()
             || _qtTabOpacity->value() != StyleConfigData::qtTabOpacity()
             || _qtSelectionOpacity->value() != StyleConfigData::qtSelectionOpacity())
        modified = true;
    else if (_menuOpacity->value() != StyleConfigData::menuOpacity()) {
        modified = true;
        _menuOpacitySpinBox->setValue(_menuOpacity->value());
    } else if (_buttonHeight->value() != StyleConfigData::buttonHeight()) {
        modified = true;
    } else if (_buttonWidth->value() != StyleConfigData::buttonWidth()) {
        modified = true;
    } else if (_sidebarOpacity->value() != StyleConfigData::dolphinSidebarOpacity()) {
        modified = true;
        _sidebarOpacitySpinBox->setValue(_sidebarOpacity->value());
    } else if (_viewOpacity->value() != StyleConfigData::dolphinViewOpacity()) {
        modified = true;
        _viewOpacitySpinBox->setValue(_viewOpacity->value());
    } else if (_menuBarOpacity->value() != StyleConfigData::menuBarOpacity()) {
        modified = true;
        _menuBarOpacitySpinBox->setValue(_menuBarOpacity->value());
    } else if (_toolBarOpacity->value() != StyleConfigData::toolBarOpacity()) {
        modified = true;
        _toolBarOpacitySpinBox->setValue(_toolBarOpacity->value());
    } else if (_tabBarOpacity->value() != StyleConfigData::tabBarOpacity()) {
        modified = true;
        _tabBarOpacitySpinBox->setValue(_tabBarOpacity->value());
    } else if (_altRowOpacity->value() != StyleConfigData::dolphinAltRowOpacity()) {
        modified = true;
        _altRowOpacitySpinBox->setValue(_altRowOpacity->value());
    } else if (_opaqueInactiveWindows->isChecked() != StyleConfigData::opaqueInactiveWindows()) {
        modified = true;
    } else if (_kTextEditDrawFrame->isChecked() != StyleConfigData::kTextEditDrawFrame())
        modified = true;
    else if (_tabBarDrawCenteredTabs->isChecked() != StyleConfigData::tabBarDrawCenteredTabs())
        modified = true;
    else if (_widgetDrawShadow->isChecked() != StyleConfigData::widgetDrawShadow())
        modified = true;
    else if (_widgetToolBarShadow->isChecked() != StyleConfigData::widgetToolBarShadow())
        modified = true;
    else if (_shadowSize->currentIndex() != StyleConfigData::shadowSize()) {
        modified = true;
    } else if (_shadowColor->color() != StyleConfigData::shadowColor())
        modified = true;
    else if (_shadowStrength->value() != StyleConfigData::shadowStrength())
        modified = true;
    else if (_shadowIntensity->currentIndex() != StyleConfigData::shadowIntensity())
        modified = true;
    else if (_scrollableMenu->isChecked() != StyleConfigData::scrollableMenu())
        modified = true;
    else if (_oldTabbar->isChecked() != StyleConfigData::oldTabbar())
        modified = true;
    else if (_adjustToDarkThemes->isChecked() != StyleConfigData::adjustToDarkThemes())
        modified = true;
    else if (_tabBarAltStyle->isChecked() != StyleConfigData::tabBarAltStyle())
        modified = true;
    else if (_tabBarConnectedStyle->isChecked() != StyleConfigData::tabBarConnectedStyle())
        modified = true;
    else if (_cornerRadius->value() != StyleConfigData::cornerRadius())
        modified = true;
    else if (_buttonCornerRadius->value() != StyleConfigData::buttonCornerRadius())
        modified = true;
    else if (_tabBGColor->color() != StyleConfigData::tabBGColor())
        modified = true;
    else if (_tabUseHighlightColor->isChecked() != StyleConfigData::tabUseHighlightColor())
        modified = true;
    else if (_tabUseBrighterCloseIcon->isChecked() != StyleConfigData::tabUseBrighterCloseIcon())
        modified = true;
    else if (_disableDolphinUrlNavigatorBackground->isChecked() != StyleConfigData::disableDolphinUrlNavigatorBackground())
        modified = true;
    else if (_tabsHeight->value() != StyleConfigData::tabsHeight())
        modified = true;
    else if (_menuItemHeight->value() != StyleConfigData::menuItemHeight())
        modified = true;
    else if (_fancyMargins->isChecked() != StyleConfigData::fancyMargins())
        modified = true;
    else if (_useNewCheckBox->isChecked() != StyleConfigData::useNewCheckBox())
        modified = true;
    else if (_quickSwitchStyle->isChecked() != StyleConfigData::quickSwitchStyle())
        modified = true;
    else if (_documentModeTabs->isChecked() != StyleConfigData::documentModeTabs())
        modified = true;
    else if (_noOutline->isChecked() != StyleConfigData::noOutline())
        modified = true;
    else if (_terminalInactiveTint->color() != StyleConfigData::terminalInactiveTint())
        modified = true;


    if (_shadowSize->currentIndex() == 0) {
        _shadowColor->setEnabled(false);
        _shadowIntensity->setEnabled(false);
        _shadowStrength->setEnabled(false);
    } else {
        _shadowColor->setEnabled(true);
        _shadowIntensity->setEnabled(true);
        _shadowStrength->setEnabled(true);
    }

    if (!_widgetDrawShadow->isChecked()) {
        _widgetToolBarShadow->setEnabled(false);
    } else {
        _widgetToolBarShadow->setEnabled(true);
    }

    if (_adjustToDarkThemes->isChecked()) {
        _tabBGColor->setEnabled(true);
    } else {
        _tabBGColor->setEnabled(false);
    }

    emit changed(modified || _veilEnabled->isChecked() != m_savedVeilEnabled
                 || _paletteMode->currentIndex() != m_savedPaletteMode
                 || _gtkPaletteEnabled->isChecked() != m_savedGtkPaletteEnabled
                 || gtkOpacityControls() != savedGtkOpacity()
                 || PlasmaBackgroundOpacities{_panelOpacity->value(), _popupOpacity->value(), _controlsOpacity->value()}
                        != m_savedPlasmaOpacities);
}

//__________________________________________________________________
void StyleConfig::load()
{
    // The KCM framework calls load() again after construction; widget
    // signals fired below must not reset the preset selector to Custom.
    m_loading = true;
    StyleConfigData::self()->load();

    m_savedGtkPaletteEnabled = gtkPaletteEnabled();
    _gtkPaletteEnabled->setChecked(m_savedGtkPaletteEnabled);
    _gtkOpacitySettings->setEnabled(m_savedGtkPaletteEnabled);
    setGtkOpacityControls(savedGtkOpacity());

    const auto opacities = plasmaBackgroundOpacities();
    m_savedPlasmaOpacities = opacities.value_or(PlasmaBackgroundOpacities{});
    _panelOpacity->setValue(m_savedPlasmaOpacities.panel);
    _panelOpacityPercent->setValue(m_savedPlasmaOpacities.panel);
    _popupOpacity->setValue(m_savedPlasmaOpacities.popup);
    _popupOpacityPercent->setValue(m_savedPlasmaOpacities.popup);
    _controlsOpacity->setValue(m_savedPlasmaOpacities.controls);
    _controlsOpacityPercent->setValue(m_savedPlasmaOpacities.controls);
    _panelOpacitySettings->setEnabled(opacities.has_value());

    const KConfig globals(QStringLiteral("kdeglobals"), KConfig::NoGlobals);
    const QString scheme = globals.group("General").readEntry("ColorScheme", QString{});
    const QString base = dmtBaseScheme(scheme);
    m_savedPaletteMode = scheme == base + QLatin1String("Material") ? 2 : scheme == base + QLatin1String("Pastel") ? 1 : 0;
    _paletteMode->setCurrentIndex(m_savedPaletteMode);
    _paletteMode->setEnabled(!base.isEmpty() && !QStandardPaths::findExecutable(QStringLiteral("dmt-material-colors")).isEmpty()
                             && !QStandardPaths::findExecutable(QStringLiteral("plasma-apply-colorscheme")).isEmpty());

    const KConfig config(QStringLiteral("kwinrc"), KConfig::NoGlobals);
    const auto group = config.group(veilGroup);
    m_savedVeilEnabled = group.readEntry(veilKey, true);
    _veilEnabled->setChecked(m_savedVeilEnabled);
    _veilEnabled->setEnabled(!group.isEntryImmutable(veilKey));

    _tabDrawHighlight->setChecked(StyleConfigData::tabDrawHighlight());
    _unifiedTabBarKonsole->setChecked(StyleConfigData::unifiedTabBarKonsole());
    _renderThinSeperatorBetweenTheScrollBar->setChecked(StyleConfigData::renderThinSeperatorBetweenTheScrollBar());
    _viewDrawFocusIndicator->setChecked(StyleConfigData::viewDrawFocusIndicator());
    _dockWidgetDrawFrame->setChecked(StyleConfigData::dockWidgetDrawFrame());
    _titleWidgetDrawFrame->setChecked(StyleConfigData::titleWidgetDrawFrame());
    _sidePanelDrawFrame->setChecked(StyleConfigData::sidePanelDrawFrame());
    _menuItemDrawThinFocus->setChecked(!StyleConfigData::menuItemDrawStrongFocus());
    _roundedRubberBandFrame->setChecked(StyleConfigData::roundedRubberBandFrame());
    _mnemonicsMode->setCurrentIndex(StyleConfigData::mnemonicsMode());
    _scrollBarAddLineButtons->setCurrentIndex(StyleConfigData::scrollBarAddLineButtons());
    _scrollBarSubLineButtons->setCurrentIndex(StyleConfigData::scrollBarSubLineButtons());
    _animationsEnabled->setChecked(StyleConfigData::animationsEnabled());
    _animationsDuration->setValue(StyleConfigData::animationsDuration());
    _lineEditFocusAnimation->setCurrentIndex(StyleConfigData::lineEditFocusAnimation());
    _windowDragMode->setCurrentIndex(StyleConfigData::windowDragMode());
    _qtWindowOpacity->setValue(StyleConfigData::qtWindowOpacity());
    _qtWindowOpacityPercent->setValue(_qtWindowOpacity->value());
    _qtItemViewOpacity->setValue(StyleConfigData::qtItemViewOpacity());
    _qtItemViewOpacityPercent->setValue(_qtItemViewOpacity->value());
    _qtButtonOpacity->setValue(StyleConfigData::qtButtonOpacity());
    _qtButtonOpacityPercent->setValue(_qtButtonOpacity->value());
    _qtInputOpacity->setValue(StyleConfigData::qtInputOpacity());
    _qtInputOpacityPercent->setValue(_qtInputOpacity->value());
    _qtTabOpacity->setValue(StyleConfigData::qtTabOpacity());
    _qtTabOpacityPercent->setValue(_qtTabOpacity->value());
    _qtSelectionOpacity->setValue(StyleConfigData::qtSelectionOpacity());
    _qtSelectionOpacityPercent->setValue(_qtSelectionOpacity->value());
    _menuOpacity->setValue(StyleConfigData::menuOpacity());
    _menuOpacitySpinBox->setValue(StyleConfigData::menuOpacity());
    _sidebarOpacity->setValue(StyleConfigData::dolphinSidebarOpacity());
    _sidebarOpacitySpinBox->setValue(StyleConfigData::dolphinSidebarOpacity());

    // Migration: convert deprecated TransparentDolphinView checkbox to DolphinViewOpacity slider
    // Only migrate if the old setting is true AND the new setting hasn't been touched (default 100)
    // NOTE: This applies in-memory only. We do NOT call save() here to avoid writing to disk
    // during the load phase, which can cause crashes or overwrite user edits unexpectedly.
    if (StyleConfigData::transparentDolphinView() && StyleConfigData::dolphinViewOpacity() == 100) {
        StyleConfigData::setDolphinViewOpacity(0);
        StyleConfigData::setTransparentDolphinView(false);
    }

    _viewOpacity->setValue(StyleConfigData::dolphinViewOpacity());
    _viewOpacitySpinBox->setValue(StyleConfigData::dolphinViewOpacity());
    _tabBarDrawCenteredTabs->setChecked(StyleConfigData::tabBarDrawCenteredTabs());
    _menuBarOpacity->setValue(StyleConfigData::menuBarOpacity());
    _menuBarOpacitySpinBox->setValue(StyleConfigData::menuBarOpacity());
    _toolBarOpacity->setValue(StyleConfigData::toolBarOpacity());
    _toolBarOpacitySpinBox->setValue(StyleConfigData::toolBarOpacity());
    _tabBarOpacity->setValue(StyleConfigData::tabBarOpacity());
    _tabBarOpacitySpinBox->setValue(StyleConfigData::tabBarOpacity());
    _altRowOpacity->setValue(StyleConfigData::dolphinAltRowOpacity());
    _altRowOpacitySpinBox->setValue(StyleConfigData::dolphinAltRowOpacity());
    _opaqueInactiveWindows->setChecked(StyleConfigData::opaqueInactiveWindows());
    _buttonHeight->setValue(StyleConfigData::buttonHeight());
    _buttonWidth->setValue(StyleConfigData::buttonWidth());
    _kTextEditDrawFrame->setChecked(StyleConfigData::kTextEditDrawFrame());
    _widgetDrawShadow->setChecked(StyleConfigData::widgetDrawShadow());
    _widgetToolBarShadow->setChecked(StyleConfigData::widgetToolBarShadow());
    _menuItemHeight->setValue(StyleConfigData::menuItemHeight());
    _fancyMargins->setChecked(StyleConfigData::fancyMargins());
    _useNewCheckBox->setChecked(StyleConfigData::useNewCheckBox());
    _quickSwitchStyle->setChecked(StyleConfigData::quickSwitchStyle());
    _documentModeTabs->setChecked(StyleConfigData::documentModeTabs());
    _fullOutline->setChecked(!StyleConfigData::noOutline());
    _noOutline->setChecked(StyleConfigData::noOutline());

    if (!_widgetDrawShadow->isChecked()) {
        _widgetToolBarShadow->setEnabled(false);
    }

    _shadowSize->clear();
    for (QString &item : _shadowSizes) {
        if (item == "None") {
            _shadowSize->addItem(i18nc("@item:inlistbox Shadow size:", "None"), "ShadowNone");
        } else if (item == "Small") {
            _shadowSize->addItem(i18nc("@item:inlistbox Shadow size:", "Small"), "ShadowSmall");
        } else if (item == "Medium") {
            _shadowSize->addItem(i18nc("@item:inlistbox Shadow size:", "Medium"), "ShadowMedium");
        } else if (item == "Large") {
            _shadowSize->addItem(i18nc("@item:inlistbox Shadow size:", "Large"), "ShadowLarge");
        } else if (item == "VeryLarge") {
            _shadowSize->addItem(i18nc("@item:inlistbox Shadow size:", "Very Large"), "ShadowVeryLarge");
        }
    }
    _shadowSize->setCurrentIndex(StyleConfigData::shadowSize());
    if (_shadowSize->currentIndex() == 0) {
        _shadowColor->setEnabled(false);
        _shadowIntensity->setEnabled(false);
        _shadowStrength->setEnabled(false);
    }

    _adjustToDarkThemes->setChecked(StyleConfigData::adjustToDarkThemes());

    if (_adjustToDarkThemes->isChecked()) {
        _tabBGColor->setEnabled(true);
    } else {
        _tabBGColor->setEnabled(false);
    }

    _shadowColor->setColor(StyleConfigData::shadowColor());
    _shadowStrength->setValue(StyleConfigData::shadowStrength());
    _shadowIntensity->setCurrentIndex(StyleConfigData::shadowIntensity());
    _scrollableMenu->setChecked(StyleConfigData::scrollableMenu());
    _oldTabbar->setChecked(StyleConfigData::oldTabbar());

    _tabBarAltStyle->setChecked(StyleConfigData::tabBarAltStyle());
    _tabBarConnectedStyle->setChecked(StyleConfigData::tabBarConnectedStyle());
    // Darkly is the no-flag state; show it when no flag is set, and clear it
    // when one is (the tab radios have no QButtonGroup to do this for us).
    _defaultTabbar->setChecked(!_oldTabbar->isChecked() && !_tabBarAltStyle->isChecked() && !_tabBarConnectedStyle->isChecked());
    _tabBGColor->setColor(StyleConfigData::tabBGColor());
    _cornerRadius->setValue(StyleConfigData::cornerRadius());
    _buttonCornerRadius->setValue(StyleConfigData::buttonCornerRadius());
    _tabUseHighlightColor->setChecked(StyleConfigData::tabUseHighlightColor());
    _tabUseBrighterCloseIcon->setChecked(StyleConfigData::tabUseBrighterCloseIcon());
    _disableDolphinUrlNavigatorBackground->setChecked(StyleConfigData::disableDolphinUrlNavigatorBackground());
    _versionNumber->setText(DARKLY_VERSION_STRING);
    _tabsHeight->setValue(StyleConfigData::tabsHeight());
    _terminalInactiveTint->setColor(StyleConfigData::terminalInactiveTint());
    m_loading = false;
}

}

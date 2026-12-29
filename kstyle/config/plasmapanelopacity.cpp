// SPDX-License-Identifier: GPL-2.0-or-later
#include "plasmapanelopacity.h"

#include <KConfig>
#include <KConfigGroup>

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QXmlStreamReader>

namespace Darkly
{
namespace
{
const QString themeRoot = QStringLiteral("plasma/desktoptheme/");
const QString baseTheme = QStringLiteral("dmt");
const QString themePrefix = QStringLiteral("dmt-panel-v11-");
const QString v10Prefix = QStringLiteral("dmt-panel-v10-");
const QStringList legacyPanelPrefixes = {
    QStringLiteral("dmt-panel-"), QStringLiteral("dmt-panel-v2-"), QStringLiteral("dmt-panel-v3-"),
    QStringLiteral("dmt-panel-v4-"), QStringLiteral("dmt-panel-v5-"), QStringLiteral("dmt-panel-v6-"),
};
const QString panelAsset = QStringLiteral("widgets/panel-background.svg");
const QString popupAsset = QStringLiteral("dialogs/background.svg");
const QString buttonAsset = QStringLiteral("button.svg");
const QString lineeditAsset = QStringLiteral("lineedit.svg");
const QString switchAsset = QStringLiteral("switch.svg");
const QString sliderAsset = QStringLiteral("slider.svg");
const QString tooltipAsset = QStringLiteral("tooltip.svg");
const QString metadataFile = QStringLiteral("metadata.json");
const QString opacityKey = QStringLiteral("X-DMT-Panel-Opacity");
const QString popupOpacityKey = QStringLiteral("X-DMT-Popup-Opacity");
const QString controlsOpacityKey = QStringLiteral("X-DMT-Controls-Opacity");

QDir userThemes()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QLatin1Char('/') + themeRoot);
}

QString basePanelPath()
{
    return QStandardPaths::locate(QStandardPaths::GenericDataLocation, themeRoot + baseTheme + QLatin1Char('/') + panelAsset);
}

QString basePopupPath()
{
    return QStandardPaths::locate(QStandardPaths::GenericDataLocation, themeRoot + baseTheme + QLatin1Char('/') + popupAsset);
}

QJsonObject metadata(const QDir &theme)
{
    QFile file(theme.filePath(metadataFile));
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject{};
}

bool parsePercent(const QString &text, int &value)
{
    bool valid = false;
    const int parsed = text.toInt(&valid);
    if (!valid || parsed < 0 || parsed > 100 || text != QString::number(parsed))
        return false;
    value = parsed;
    return true;
}

bool metadataMatches(const QDir &folder, const QString &key, int expected)
{
    return !QFileInfo(folder.absolutePath()).isSymLink() && metadata(folder).value(key).toInt(-1) == expected;
}

bool isContentHash(const QString &text)
{
    if (text.size() != 12)
        return false;
    for (const QChar &c : text) {
        if ((c < QLatin1Char('0') || c > QLatin1Char('9')) && (c < QLatin1Char('a') || c > QLatin1Char('f')))
            return false;
    }
    return true;
}

// Read-only recognition of every managed format. v1-v6 carry only a panel
// value, v7 adds a popup value, v10 reports the pair with default controls,
// and v8/v9/v11 carry an explicit controls value. Current v11 names append
// a content hash of the rewritten base assets, so a base edit mints a new
// variant ID instead of reusing a stale directory.
std::optional<PlasmaBackgroundOpacities> managedOpacities(const QString &name)
{
    const auto pairPrefix = [](const QString &prefix, const QString &name, PlasmaBackgroundOpacities &opacities) {
        const auto parts = name.mid(prefix.size()).split(QLatin1Char('-'));
        return parts.size() == 2 && parsePercent(parts.at(0), opacities.panel) && parsePercent(parts.at(1), opacities.popup);
    };
    const auto triplePrefix = [](const QString &prefix, const QString &name, PlasmaBackgroundOpacities &opacities) {
        const auto parts = name.mid(prefix.size()).split(QLatin1Char('-'));
        return parts.size() == 3 && parsePercent(parts.at(0), opacities.panel) && parsePercent(parts.at(1), opacities.popup)
            && parsePercent(parts.at(2), opacities.controls);
    };
    const auto matchesAll = [](const QDir &folder, const PlasmaBackgroundOpacities &opacities, bool checkControls) {
        return metadataMatches(folder, opacityKey, opacities.panel) && metadataMatches(folder, popupOpacityKey, opacities.popup)
            && (!checkControls || metadataMatches(folder, controlsOpacityKey, opacities.controls));
    };
    if (name.startsWith(themePrefix)) {
        PlasmaBackgroundOpacities opacities;
        const auto parts = name.mid(themePrefix.size()).split(QLatin1Char('-'));
        if (parts.size() != 3 && parts.size() != 4)
            return std::nullopt;
        if (!parsePercent(parts.at(0), opacities.panel) || !parsePercent(parts.at(1), opacities.popup)
            || !parsePercent(parts.at(2), opacities.controls)
            || (parts.size() == 4 && !isContentHash(parts.at(3))))
            return std::nullopt;
        if (!matchesAll(userThemes().filePath(name), opacities, true))
            return std::nullopt;
        return opacities;
    }
    if (name.startsWith(v10Prefix)) {
        PlasmaBackgroundOpacities opacities;
        if (!pairPrefix(v10Prefix, name, opacities) || !matchesAll(userThemes().filePath(name), opacities, false))
            return std::nullopt;
        return opacities;
    }
    for (const auto &prefix : {QStringLiteral("dmt-panel-v7-"), QStringLiteral("dmt-panel-v8-"), QStringLiteral("dmt-panel-v9-")}) {
        if (!name.startsWith(prefix))
            continue;
        PlasmaBackgroundOpacities opacities;
        const bool checkControls = !prefix.endsWith(QLatin1String("v7-"));
        if ((checkControls ? triplePrefix(prefix, name, opacities) : pairPrefix(prefix, name, opacities))
            && matchesAll(userThemes().filePath(name), opacities, checkControls))
            return opacities;
        return std::nullopt;
    }
    const auto prefix = name.left(name.lastIndexOf(QLatin1Char('-')) + 1);
    if (!legacyPanelPrefixes.contains(prefix))
        return std::nullopt;
    PlasmaBackgroundOpacities opacities;
    if (!parsePercent(name.mid(prefix.size()), opacities.panel))
        return std::nullopt;
    if (!metadataMatches(userThemes().filePath(name), opacityKey, opacities.panel))
        return std::nullopt;
    return opacities;
}

bool linkAssets(const QDir &source, const QDir &target, const QStringList &excluded)
{
    for (const auto &entry : source.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot)) {
        if (!excluded.contains(entry.fileName()) && !QFile::link(entry.absoluteFilePath(), target.filePath(entry.fileName())))
            return false;
    }
    return true;
}

bool writeFile(const QString &path, const QByteArray &contents)
{
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size() && file.commit();
}

bool writeSvg(const QString &path, const QByteArray &contents)
{
    QXmlStreamReader xml(contents);
    if (!xml.readNextStartElement() || xml.name() != QLatin1String("svg"))
        return false;
    while (!xml.atEnd())
        xml.readNext();
    return !xml.hasError() && writeFile(path, contents);
}

int countOccurrences(const QByteArray &haystack, const QByteArray &needle)
{
    int count = 0;
    int offset = 0;
    while ((offset = haystack.indexOf(needle, offset)) != -1) {
        ++count;
        offset += needle.size();
    }
    return count;
}

bool replaceToken(QByteArray &svg, const QByteArray &needle, const QByteArray &replacement, int expected)
{
    if (countOccurrences(svg, needle) != expected)
        return false;
    svg.replace(needle, replacement);
    return true;
}

QByteArray withScaledFillOpacity(const QByteArray &needle, const QByteArray &scaledFillOpacity)
{
    const QByteArray suffix = "fill-opacity:1";
    return needle.left(needle.size() - suffix.size()) + scaledFillOpacity;
}

bool readAsset(const QDir &sourceWidgets, const QString &asset, QByteArray &contents)
{
    QFile file(sourceWidgets.filePath(asset));
    if (!file.open(QIODevice::ReadOnly))
        return false;
    contents = file.readAll();
    return true;
}

// Include copied contents and the origins of the links in the variant ID.
// A linked file follows edits at its existing path.
std::optional<QString> baseFingerprint(const PlasmaBackgroundOpacities &opacities, const QString &panelPath,
                                       const QString &popupPath)
{
    const QDir sourceWidgets(QFileInfo(panelPath).absoluteDir());
    QDir source = sourceWidgets;
    if (!source.cdUp())
        return std::nullopt;
    QCryptographicHash hash(QCryptographicHash::Sha256);
    const auto addName = [&hash](const QString &name) {
        hash.addData(QFile::encodeName(name));
        hash.addData(QByteArrayLiteral("\0"));
    };
    for (const auto &directory : {source, sourceWidgets, QFileInfo(popupPath).absoluteDir()}) {
        addName(directory.absolutePath());
        for (const auto &name : directory.entryList(QDir::AllEntries | QDir::NoDotAndDotDot, QDir::Name))
            addName(name);
        hash.addData(QByteArrayLiteral("\0"));
    }
    const auto add = [&hash, &addName](const QString &label, const QString &path) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return false;
        addName(label);
        if (!hash.addData(&file))
            return false;
        hash.addData(QByteArrayLiteral("\0"));
        return true;
    };
    if (!add(metadataFile, source.filePath(metadataFile)))
        return std::nullopt;
    if (opacities.panel != defaultPanelOpacity && !add(panelAsset, panelPath))
        return std::nullopt;
    if (opacities.popup != defaultPopupOpacity
        && (!add(popupAsset, popupPath) || !add(QStringLiteral("widgets/") + tooltipAsset, sourceWidgets.filePath(tooltipAsset))))
        return std::nullopt;
    if (opacities.controls != defaultControlsOpacity
        && (!add(QStringLiteral("widgets/") + buttonAsset, sourceWidgets.filePath(buttonAsset))
            || !add(QStringLiteral("widgets/") + lineeditAsset, sourceWidgets.filePath(lineeditAsset))
            || !add(QStringLiteral("widgets/") + switchAsset, sourceWidgets.filePath(switchAsset))
            || !add(QStringLiteral("widgets/") + sliderAsset, sourceWidgets.filePath(sliderAsset))))
        return std::nullopt;
    return QString::fromLatin1(hash.result().toHex()).left(12);
}

bool prepareTheme(const QString &name, const PlasmaBackgroundOpacities &opacities, const QString &panelPath, const QString &popupPath)
{
    QDir root = userThemes();
    if (!QDir().mkpath(root.absolutePath()))
        return false;
    if (QFileInfo::exists(root.filePath(name))) {
        if (managedOpacities(name) != opacities)
            return false;
        QStringList assets = {panelAsset, popupAsset};
        if (opacities.popup != defaultPopupOpacity)
            assets << QStringLiteral("widgets/") + tooltipAsset;
        if (opacities.controls != defaultControlsOpacity)
            assets << QStringLiteral("widgets/") + buttonAsset << QStringLiteral("widgets/") + lineeditAsset
                    << QStringLiteral("widgets/") + switchAsset << QStringLiteral("widgets/") + sliderAsset;
        for (const auto &asset : assets) {
            if (!QFileInfo(root.filePath(name + QLatin1Char('/') + asset)).isFile())
                return false;
        }
        return true;
    }

    QTemporaryDir staging(root.filePath(QStringLiteral(".dmt-panel-XXXXXX")));
    if (!staging.isValid())
        return false;
    QDir target(staging.path());
    const QDir sourceWidgets = QFileInfo(panelPath).dir();
    QDir source = sourceWidgets;
    if (!source.cdUp() || !target.mkdir(QStringLiteral("widgets")) || !target.mkdir(QStringLiteral("dialogs")))
        return false;
    const QDir sourceDialogs = QFileInfo(popupPath).dir();

    const bool customPanel = opacities.panel != defaultPanelOpacity;
    const bool customPopup = opacities.popup != defaultPopupOpacity;
    QByteArray panelSvg;
    QByteArray popupSvg;
    QByteArray tooltipSvg;
    if (customPanel) {
        QFile panel(panelPath);
        if (!panel.open(QIODevice::ReadOnly))
            return false;
        panelSvg = panel.readAll();
        const QByteArray originalFill = "opacity:0.9;fill:currentColor";
        if (!panelSvg.contains(originalFill))
            return false;
        panelSvg.replace(originalFill, "opacity:" + QByteArray::number(opacities.panel / 100.0) + ";fill:currentColor");
    }
    if (customPopup) {
        QFile popup(popupPath);
        if (!popup.open(QIODevice::ReadOnly))
            return false;
        popupSvg = popup.readAll();
        const QByteArray originalFill = "opacity:0.92;fill:currentColor";
        if (countOccurrences(popupSvg, originalFill) != 9)
            return false;
        popupSvg.replace(originalFill,
                         "opacity:" + QByteArray::number(0.92 * opacities.popup / 100.0) + ";fill:currentColor");
        // Tooltips share the popup slider, but keep a minimum tint for the
        // small-text surface; foreground, borders and mask are untouched.
        const int tooltipOpacity = qMax(opacities.popup, 45);
        if (!readAsset(sourceWidgets, tooltipAsset, tooltipSvg)
            || !replaceToken(tooltipSvg, "opacity:0.94;fill:currentColor",
                             "opacity:" + QByteArray::number(0.94 * tooltipOpacity / 100.0) + ";fill:currentColor", 9))
            return false;
    }

    // Only background/track fills fade: switch active Highlight, slider
    // Highlight/thumb/hover and all strokes stay intact, so state remains
    // visible at 0% controls opacity.
    const bool customControls = opacities.controls != defaultControlsOpacity;
    QByteArray buttonSvg;
    QByteArray lineeditSvg;
    QByteArray switchSvg;
    QByteArray sliderSvg;
    if (customControls) {
        const QByteArray scaledFillOpacity = "fill-opacity:" + QByteArray::number(opacities.controls / 100.0);
        if (!readAsset(sourceWidgets, buttonAsset, buttonSvg)
            || !replaceToken(buttonSvg, "opacity:0.94;fill:currentColor",
                             "opacity:" + QByteArray::number(0.94 * opacities.controls / 100.0) + ";fill:currentColor", 9)
            || !readAsset(sourceWidgets, lineeditAsset, lineeditSvg)
            || !replaceToken(lineeditSvg, "opacity:0.92;fill:currentColor",
                             "opacity:" + QByteArray::number(0.92 * opacities.controls / 100.0) + ";fill:currentColor", 9))
            return false;
        if (!readAsset(sourceWidgets, switchAsset, switchSvg))
            return false;
        const QByteArray viewOpacity = "class=\"ColorScheme-ViewBackground\" style=\"opacity:1;fill:currentColor;fill-opacity:1";
        const QByteArray viewPlain = "class=\"ColorScheme-ViewBackground\" style=\"fill:currentColor;fill-opacity:1";
        if (!replaceToken(switchSvg, viewOpacity, withScaledFillOpacity(viewOpacity, scaledFillOpacity), 5)
            || !replaceToken(switchSvg, viewPlain, withScaledFillOpacity(viewPlain, scaledFillOpacity), 3))
            return false;
        if (!readAsset(sourceWidgets, sliderAsset, sliderSvg))
            return false;
        const QByteArray sliderGroove = "class=\"ColorScheme-ButtonBackground\" style=\"fill:currentColor;fill-opacity:1";
        const QByteArray sliderRail = "style=\"fill:#666666;fill-opacity:1";
        if (!replaceToken(sliderSvg, sliderGroove, withScaledFillOpacity(sliderGroove, scaledFillOpacity), 2)
            // The highlighted center carries an opacity:1 prefix, so this
            // needle reaches only the inactive groove-center rail.
            || !replaceToken(sliderSvg, sliderRail, withScaledFillOpacity(sliderRail, scaledFillOpacity), 1))
            return false;
    }

    auto information = metadata(source);
    auto plugin = information.value(QStringLiteral("KPlugin")).toObject();
    if (plugin.isEmpty())
        return false;
    plugin.insert(QStringLiteral("Id"), name);
    plugin.insert(QStringLiteral("Name"), QStringLiteral("DMT (Custom panel, popup and controls opacity)"));
    information.insert(QStringLiteral("KPlugin"), plugin);
    information.insert(opacityKey, opacities.panel);
    information.insert(popupOpacityKey, opacities.popup);
    information.insert(controlsOpacityKey, opacities.controls);

    QStringList excludedWidgets;
    if (customPanel)
        excludedWidgets << QStringLiteral("panel-background.svg");
    if (customPopup)
        excludedWidgets << tooltipAsset;
    if (customControls)
        excludedWidgets << buttonAsset << lineeditAsset << switchAsset << sliderAsset;

    if (!linkAssets(source, target, {metadataFile, QStringLiteral("widgets"), QStringLiteral("dialogs")})
        || !linkAssets(sourceWidgets, QDir(target.filePath(QStringLiteral("widgets"))), excludedWidgets)
        || (customPanel && !writeSvg(target.filePath(panelAsset), panelSvg))
        || (customControls && (!writeSvg(target.filePath(QStringLiteral("widgets/") + buttonAsset), buttonSvg)
                               || !writeSvg(target.filePath(QStringLiteral("widgets/") + lineeditAsset), lineeditSvg)
                               || !writeSvg(target.filePath(QStringLiteral("widgets/") + switchAsset), switchSvg)
                               || !writeSvg(target.filePath(QStringLiteral("widgets/") + sliderAsset), sliderSvg)))
        || (customPopup && !writeSvg(target.filePath(QStringLiteral("widgets/") + tooltipAsset), tooltipSvg))
        || !linkAssets(sourceDialogs, QDir(target.filePath(QStringLiteral("dialogs"))),
                       customPopup ? QStringList{QStringLiteral("background.svg")} : QStringList{})
        || (customPopup && !writeSvg(target.filePath(popupAsset), popupSvg))
        || !writeFile(target.filePath(metadataFile), QJsonDocument(information).toJson())
        || !root.rename(staging.path(), root.filePath(name)))
        return false;
    staging.setAutoRemove(false);
    return true;
}
}

std::optional<PlasmaBackgroundOpacities> plasmaBackgroundOpacities()
{
    if (basePanelPath().isEmpty() || basePopupPath().isEmpty())
        return std::nullopt;
    const KConfig config(QStringLiteral("plasmarc"), KConfig::NoGlobals);
    const auto name = config.group("Theme").readEntry("name", QString{});
    if (name == baseTheme)
        return PlasmaBackgroundOpacities{};
    return managedOpacities(name);
}

bool applyPlasmaBackgroundOpacities(PlasmaBackgroundOpacities opacities)
{
    if (opacities.panel < 0 || opacities.panel > 100 || opacities.popup < 0 || opacities.popup > 100
        || opacities.controls < 0 || opacities.controls > 100)
        return false;
    QLockFile lock(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/dmt-panel-opacity.lock"));
    if (!lock.tryLock())
        return false;
    const auto panelSource = basePanelPath();
    const auto popupSource = basePopupPath();
    if (panelSource.isEmpty() || popupSource.isEmpty())
        return false;
    KConfig config(QStringLiteral("plasmarc"), KConfig::NoGlobals);
    auto theme = config.group("Theme");
    const auto current = theme.readEntry("name", QString{});
    if (current != baseTheme && !managedOpacities(current))
        return false;

    const bool defaults = opacities.panel == defaultPanelOpacity && opacities.popup == defaultPopupOpacity
        && opacities.controls == defaultControlsOpacity;
    QString target = baseTheme;
    if (!defaults) {
        const auto fingerprint = baseFingerprint(opacities, panelSource, popupSource);
        if (!fingerprint)
            return false;
        target = themePrefix + QString::number(opacities.panel) + QLatin1Char('-') + QString::number(opacities.popup)
            + QLatin1Char('-') + QString::number(opacities.controls) + QLatin1Char('-') + *fingerprint;
    }
    if (current != target) {
        if (target != baseTheme && !prepareTheme(target, opacities, panelSource, popupSource))
            return false;

        // A different ID makes Plasma reload the SVG before keeping just the newly selected variant.
        theme.writeEntry("name", target, KConfig::Notify);
        if (theme.readEntry("name", QString{}) != target || !config.sync())
            return false;
    }

    // Only provably generated released variants (v10/v11) are pruned, using
    // the same metadata validation as recognition; experimental v1-v9
    // directories stay so a setup remains intact for display and migration.
    const QDir root = userThemes();
    for (const auto &name : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (name != target && (name.startsWith(themePrefix) || name.startsWith(v10Prefix)) && managedOpacities(name))
            QDir(root.filePath(name)).removeRecursively();
    }
    return true;
}

void refreshPlasmaPanelStyle()
{
    const KConfig config(QStringLiteral("plasmarc"), KConfig::NoGlobals);
    const auto name = config.group("Theme").readEntry("name", QString{});
    if (name == baseTheme) {
        applyPlasmaBackgroundOpacities({});
    } else if (name.startsWith(themePrefix) || name.startsWith(v10Prefix)) {
        // v10 migrates to the v11 format with default controls; the old
        // directory is pruned as a provably generated released variant.
        if (const auto opacities = managedOpacities(name))
            applyPlasmaBackgroundOpacities(*opacities);
    }
    // Experimental v1-v9 variants are left untouched; their controls value
    // is preserved when the user changes a value in DMT Settings.
}
}

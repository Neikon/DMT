// SPDX-License-Identifier: GPL-2.0-or-later
#include "plasmapanelopacity.h"

#include <KConfig>
#include <KConfigGroup>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>

namespace Darkly
{
namespace
{
const QString themeRoot = QStringLiteral("plasma/desktoptheme/");
const QString baseTheme = QStringLiteral("dmt");
const QString themePrefix = QStringLiteral("dmt-panel-v10-");
const QStringList legacyPanelPrefixes = {
    QStringLiteral("dmt-panel-"), QStringLiteral("dmt-panel-v2-"), QStringLiteral("dmt-panel-v3-"),
    QStringLiteral("dmt-panel-v4-"), QStringLiteral("dmt-panel-v5-"), QStringLiteral("dmt-panel-v6-"),
};
const QString panelAsset = QStringLiteral("widgets/panel-background.svg");
const QString popupAsset = QStringLiteral("dialogs/background.svg");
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

// Read-only recognition of every managed format. v1-v6 carry only a panel
// value, v7 adds a popup value, and v8/v9 also carry an out-of-scope
// controls value; all report the panel/popup pair they were generated with.
std::optional<PlasmaBackgroundOpacities> managedOpacities(const QString &name)
{
    const auto pairPrefix = [](const QString &prefix, const QString &name, PlasmaBackgroundOpacities &opacities) {
        const auto parts = name.mid(prefix.size()).split(QLatin1Char('-'));
        return parts.size() == 2 && parsePercent(parts.at(0), opacities.panel) && parsePercent(parts.at(1), opacities.popup);
    };
    if (name.startsWith(themePrefix)) {
        PlasmaBackgroundOpacities opacities;
        if (!pairPrefix(themePrefix, name, opacities))
            return std::nullopt;
        const QDir folder(userThemes().filePath(name));
        if (!metadataMatches(folder, opacityKey, opacities.panel) || !metadataMatches(folder, popupOpacityKey, opacities.popup))
            return std::nullopt;
        return opacities;
    }
    for (const auto &prefix : {QStringLiteral("dmt-panel-v7-"), QStringLiteral("dmt-panel-v8-"), QStringLiteral("dmt-panel-v9-")}) {
        if (!name.startsWith(prefix))
            continue;
        const auto parts = name.mid(prefix.size()).split(QLatin1Char('-'));
        PlasmaBackgroundOpacities opacities;
        if (prefix.endsWith(QLatin1String("v7-"))) {
            if (!pairPrefix(prefix, name, opacities))
                return std::nullopt;
        } else if (parts.size() == 3) {
            int controls = -1;
            if (!parsePercent(parts.at(0), opacities.panel) || !parsePercent(parts.at(1), opacities.popup)
                || !parsePercent(parts.at(2), controls))
                return std::nullopt;
            const QDir folder(userThemes().filePath(name));
            if (!metadataMatches(folder, controlsOpacityKey, controls))
                return std::nullopt;
        } else {
            return std::nullopt;
        }
        const QDir folder(userThemes().filePath(name));
        if (!metadataMatches(folder, opacityKey, opacities.panel) || !metadataMatches(folder, popupOpacityKey, opacities.popup))
            return std::nullopt;
        return opacities;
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

bool prepareTheme(const QString &name, const PlasmaBackgroundOpacities &opacities, const QString &panelPath, const QString &popupPath)
{
    QDir root = userThemes();
    if (!QDir().mkpath(root.absolutePath()))
        return false;
    if (QFileInfo::exists(root.filePath(name)))
        return managedOpacities(name) == opacities && QFileInfo(root.filePath(name + QLatin1Char('/') + panelAsset)).isFile()
            && QFileInfo(root.filePath(name + QLatin1Char('/') + popupAsset)).isFile();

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
    }

    auto information = metadata(source);
    auto plugin = information.value(QStringLiteral("KPlugin")).toObject();
    if (plugin.isEmpty())
        return false;
    plugin.insert(QStringLiteral("Id"), name);
    plugin.insert(QStringLiteral("Name"), QStringLiteral("DMT (Custom panel and popup opacity)"));
    information.insert(QStringLiteral("KPlugin"), plugin);
    information.insert(opacityKey, opacities.panel);
    information.insert(popupOpacityKey, opacities.popup);

    if (!linkAssets(source, target, {metadataFile, QStringLiteral("widgets"), QStringLiteral("dialogs")})
        || !linkAssets(sourceWidgets, QDir(target.filePath(QStringLiteral("widgets"))),
                       customPanel ? QStringList{QStringLiteral("panel-background.svg")} : QStringList{})
        || (customPanel && !writeFile(target.filePath(panelAsset), panelSvg))
        || !linkAssets(sourceDialogs, QDir(target.filePath(QStringLiteral("dialogs"))),
                       customPopup ? QStringList{QStringLiteral("background.svg")} : QStringList{})
        || (customPopup && !writeFile(target.filePath(popupAsset), popupSvg))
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
    if (opacities.panel < 0 || opacities.panel > 100 || opacities.popup < 0 || opacities.popup > 100)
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

    const bool defaults = opacities.panel == defaultPanelOpacity && opacities.popup == defaultPopupOpacity;
    const QString target = defaults ? baseTheme : themePrefix + QString::number(opacities.panel) + QLatin1Char('-') + QString::number(opacities.popup);
    if (current != target) {
        if (target != baseTheme && !prepareTheme(target, opacities, panelSource, popupSource))
            return false;

        // A different ID makes Plasma reload the SVG before keeping just the newly selected variant.
        theme.writeEntry("name", target, KConfig::Notify);
        if (theme.readEntry("name", QString{}) != target || !config.sync())
            return false;
    }

    // Only current-format variants are pruned; legacy v1-v9 directories stay
    // so an experimental setup remains intact for display and migration.
    const QDir root = userThemes();
    for (const auto &name : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (name != target && name.startsWith(themePrefix) && managedOpacities(name))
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
    } else if (name.startsWith(themePrefix)) {
        if (const auto opacities = managedOpacities(name))
            applyPlasmaBackgroundOpacities(*opacities);
    }
    // Legacy v1-v9 variants are left untouched: their panel/popup pair is
    // still readable, but regenerating them would drop the controls value.
}
}

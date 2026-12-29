#include "../../kstyle/config/gtkpalette.h"
#include "../../kstyle/config/plasmapanelopacity.h"

#include <KConfig>
#include <KConfigGroup>

#include <QColor>
#include <QCoreApplication>
#include <QDateTime>
#include <QGuiApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QImageReader>
#include <QJSEngine>
#include <QLockFile>
#include <QLoggingCategory>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include <tuple>

namespace
{
const QString globalsFile = QStringLiteral("kdeglobals");
const QString materialSuffix = QStringLiteral("Material");
const QString pastelSuffix = QStringLiteral("Pastel");
const QString schemeDir = QStringLiteral("color-schemes/");
constexpr quint32 fallbackSeed = 0xff6750a4;

QString activeScheme()
{
    KConfig globals(globalsFile, KConfig::NoGlobals);
    globals.reparseConfiguration();
    return globals.group("General").readEntry("ColorScheme", QString{});
}

QString baseScheme(const QString &scheme)
{
    for (const auto &base : {QStringLiteral("DMTDark"), QStringLiteral("DMTLight")}) {
        if (scheme == base || scheme == base + pastelSuffix || scheme == base + materialSuffix)
            return base;
    }
    return {};
}

bool isMaterialScheme(const QString &scheme)
{
    return !baseScheme(scheme).isEmpty() && scheme.endsWith(materialSuffix);
}

bool isPastelScheme(const QString &scheme)
{
    return !baseScheme(scheme).isEmpty() && scheme.endsWith(pastelSuffix);
}

bool isDynamicScheme(const QString &scheme)
{
    return isMaterialScheme(scheme) || isPastelScheme(scheme);
}

QVariantMap wallpaper()
{
    auto message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.plasmashell"),
                                                  QStringLiteral("/PlasmaShell"),
                                                  QStringLiteral("org.kde.PlasmaShell"),
                                                  QStringLiteral("wallpaper"));
    message << uint(0);
    const QDBusReply<QVariantMap> reply = QDBusConnection::sessionBus().call(message, QDBus::Block, 1500);
    return reply.value();
}

QString wallpaperImage(const QVariantMap &source, bool dark)
{
    const QString image = source.value(QStringLiteral("Image")).toString();
    const QUrl url(image);
    const QString path = url.isLocalFile() ? url.toLocalFile() : image;
    const QFileInfo file(path);
    if (file.isFile())
        return file.absoluteFilePath();
    if (path.isEmpty() || !file.isDir())
        return {};

    const QDir package(path);
    for (const auto &folder : {dark ? QStringLiteral("contents/images_dark") : QString{}, QStringLiteral("contents/images")}) {
        if (folder.isEmpty())
            continue;
        QString best;
        qint64 largest = 0;
        QDir images(package.filePath(folder));
        for (const auto &candidate : images.entryInfoList(QDir::Files | QDir::Readable)) {
            QImageReader reader(candidate.absoluteFilePath());
            const QSize size = reader.size();
            const qint64 area = qint64(size.width()) * size.height();
            if (size.isValid() && area > largest) {
                best = candidate.absoluteFilePath();
                largest = area;
            }
        }
        if (!best.isEmpty())
            return best;
    }
    return {};
}

QColor solidColor(const QVariant &value)
{
    if (value.metaType() == QMetaType::fromType<QDBusArgument>()) {
        const auto argument = value.value<QDBusArgument>();
        if (argument.currentSignature() == QLatin1String("(u)")) {
            quint32 rgb = 0;
            argument.beginStructure();
            argument >> rgb;
            argument.endStructure();
            return QColor::fromRgb(rgb);
        }
    }
    return value.value<QColor>();
}

class Palette
{
public:
    bool load()
    {
        QFile library(QStringLiteral(":/dmt/material-color-utilities.js"));
        if (!library.open(QIODevice::ReadOnly)) {
            qWarning("Cannot open Material Color Utilities: %s", qPrintable(library.errorString()));
            return false;
        }
        const auto result = engine.evaluate(QString::fromUtf8(library.readAll()), library.fileName());
        if (result.isError())
            qWarning("%s", qPrintable(result.toString()));
        return !result.isError();
    }

    quint32 seed(const QVariantMap &source, bool dark)
    {
        const QFileInfo file(wallpaperImage(source, dark));
        const bool imagePlugin = source.value(QStringLiteral("wallpaperPlugin")) == QLatin1String("org.kde.image");
        const auto color = imagePlugin ? QColor{} : solidColor(source.value(QStringLiteral("Color")));
        const QString signature = file.filePath() + QLatin1Char('|') + QString::number(file.lastModified().toMSecsSinceEpoch())
            + QLatin1Char('|') + color.name(QColor::HexArgb);
        if (signature == lastSource)
            return lastSeed;
        lastSource = signature;
        lastSeed = color.isValid() ? color.rgb() : fallbackSeed;
        if (!file.isFile())
            return lastSeed;

        QImageReader reader(file.filePath());
        const QSize size = reader.size();
        if (size.isValid())
            reader.setScaledSize(size.scaled(QSize(128, 128), Qt::KeepAspectRatio).expandedTo(QSize(1, 1)));
        auto image = reader.read();
        if (image.isNull())
            return lastSeed;
        if (image.width() > 128 || image.height() > 128)
            image = image.scaled(128, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        image = image.convertToFormat(QImage::Format_ARGB32);

        QVariantList pixels;
        pixels.reserve(image.width() * image.height());
        for (int y = 0; y < image.height(); ++y) {
            const auto *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
            for (int x = 0; x < image.width(); ++x) {
                if (qAlpha(line[x]) == 255)
                    pixels.append(line[x]);
            }
        }
        if (!pixels.isEmpty()) {
            const auto result = engine.globalObject().property(QStringLiteral("DmtMaterial")).property(QStringLiteral("pickSeed"))
                                    .call({engine.toScriptValue(pixels)});
            if (result.isNumber())
                lastSeed = result.toUInt();
            else
                qWarning("%s", qPrintable(result.toString()));
        }
        return lastSeed;
    }

    QJSValue roles(quint32 seed, bool dark)
    {
        return engine.globalObject().property(QStringLiteral("DmtMaterial")).property(QStringLiteral("scheme"))
            .call({QJSValue(seed), QJSValue(dark)});
    }

private:
    QJSEngine engine;
    QString lastSource;
    quint32 lastSeed = fallbackSeed;
};

bool writeScheme(const QString &base, quint32 seed, const QJSValue &roles)
{
    if (!roles.isObject() || roles.isError()) {
        qWarning("%s", qPrintable(roles.toString()));
        return false;
    }
    const QString root = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!QDir(root).mkpath(schemeDir)) {
        qWarning("Cannot create the color scheme directory in %s", qPrintable(root));
        return false;
    }
    const QString name = base + materialSuffix;
    const QString path = root + QLatin1Char('/') + schemeDir + name + QStringLiteral(".colors");
    const QString templatePath = QStandardPaths::locate(QStandardPaths::GenericDataLocation, schemeDir + base + QStringLiteral(".colors"));
    if (templatePath.isEmpty()) {
        qWarning("Cannot find the base scheme %s", qPrintable(base));
        return false;
    }

    const KConfig original(templatePath, KConfig::SimpleConfig);
    KConfig scheme(path, KConfig::SimpleConfig);
    original.copyTo(path, &scheme);
    auto general = scheme.group("General");
    general.writeEntry("ColorScheme", name);
    general.writeEntry("DMTMaterialSeed", QColor::fromRgb(seed).name());
    general.writeEntry("Name", base.endsWith(QLatin1String("Dark")) ? QStringLiteral("DMT Dark Material 3") : QStringLiteral("DMT Light Material 3"));

    const auto color = [&roles](const char *role) {
        const QRgb rgb = roles.property(QLatin1String(role)).toUInt();
        return QList<int>{qRed(rgb), qGreen(rgb), qBlue(rgb)};
    };
    const auto surface = [&](KConfigGroup group, const char *background, const char *alternate) {
        group.writeEntry("BackgroundNormal", color(background));
        group.writeEntry("BackgroundAlternate", color(alternate));
        group.writeEntry("ForegroundNormal", color("onSurface"));
        group.writeEntry("ForegroundInactive", color("onSurfaceVariant"));
        group.writeEntry("ForegroundActive", color("primary"));
        group.writeEntry("ForegroundLink", color("primary"));
        group.writeEntry("ForegroundVisited", color("tertiary"));
        group.writeEntry("ForegroundNegative", color("error"));
        group.writeEntry("DecorationFocus", color("primary"));
        group.writeEntry("DecorationHover", color("secondary"));
    };
    surface(scheme.group("Colors:Window"), "surface", "surfaceContainer");
    surface(scheme.group("Colors:View"), "surfaceContainerLowest", "surfaceContainerLow");
    surface(scheme.group("Colors:Button"), "surfaceContainerHigh", "secondaryContainer");
    surface(scheme.group("Colors:Header"), "surfaceContainerHigh", "surfaceContainer");
    surface(scheme.group("Colors:Header").group("Inactive"), "surfaceContainer", "surfaceContainerLow");
    surface(scheme.group("Colors:Tooltip"), "surfaceContainerHighest", "surfaceContainerHigh");
    surface(scheme.group("Colors:Complementary"), "surfaceContainer", "surfaceContainerHigh");

    auto selection = scheme.group("Colors:Selection");
    selection.writeEntry("BackgroundNormal", color("primary"));
    selection.writeEntry("BackgroundAlternate", color("primary"));
    for (const auto &key : {"ForegroundNormal", "ForegroundInactive", "ForegroundActive", "ForegroundLink",
                            "ForegroundVisited", "ForegroundNegative", "ForegroundNeutral", "ForegroundPositive"})
        selection.writeEntry(key, color("onPrimary"));
    selection.writeEntry("DecorationFocus", color("onPrimary"));
    selection.writeEntry("DecorationHover", color("onPrimary"));

    auto wm = scheme.group("WM");
    wm.writeEntry("activeBackground", color("surfaceContainerHigh"));
    wm.writeEntry("inactiveBackground", color("surfaceContainer"));
    wm.writeEntry("activeForeground", color("onSurface"));
    wm.writeEntry("inactiveForeground", color("onSurfaceVariant"));
    if (!scheme.sync()) {
        qWarning("Cannot write the generated color scheme to %s", qPrintable(path));
        return false;
    }
    return true;
}

bool applyScheme(const QStringList &arguments)
{
    QProcess process;
    process.setProcessChannelMode(QProcess::ForwardedChannels);
    process.start(QStringLiteral("plasma-apply-colorscheme"), arguments);
    return process.waitForFinished(5000) && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
}

void notifyColorScheme()
{
    // Older Plasma GTK modules watch this key even when the scheme ID stays the same.
    using ChangedKeys = QHash<QString, QList<QByteArray>>;
    qDBusRegisterMetaType<QList<QByteArray>>();
    qDBusRegisterMetaType<ChangedKeys>();
    auto message = QDBusMessage::createSignal(QStringLiteral("/kdeglobals"),
                                              QStringLiteral("org.kde.kconfig.notify"),
                                              QStringLiteral("ConfigChanged"));
    message << QVariant::fromValue(ChangedKeys{{QStringLiteral("General"), {QByteArrayLiteral("ColorScheme")}}});
    QDBusConnection::sessionBus().send(message);
}

void restoreAccent(KConfigGroup &general, const KConfigGroup &saved)
{
    for (const auto &key : {"AccentColor", "accentColorFromWallpaper"}) {
        if (saved.hasKey(key))
            general.writeEntry(key, saved.readEntry(key, QString{}), KConfig::Notify);
        else
            general.deleteEntry(key, KConfig::Notify);
    }
}

bool hasTemporaryAccent(const KConfigGroup &general)
{
    return !general.readEntry("accentColorFromWallpaper", false)
        && general.readEntry("AccentColor", QList<int>{}) == QList<int>{0, 0, 0, 0};
}

QMap<QByteArray, QString> accentKeys(const KConfigGroup &general)
{
    QMap<QByteArray, QString> keys;
    for (const auto &key : {"AccentColor", "accentColorFromWallpaper"}) {
        if (general.hasKey(key))
            keys.insert(key, general.readEntry(key, QString{}));
    }
    return keys;
}

bool sameAccentKey(const KConfigGroup &general, const KConfigGroup &saved, const char *key)
{
    return general.hasKey(key) == saved.hasKey(key)
        && general.readEntry(key, QString{}) == saved.readEntry(key, QString{});
}

bool sameAccentKeys(const KConfigGroup &general, const KConfigGroup &saved)
{
    return sameAccentKey(general, saved, "AccentColor") && sameAccentKey(general, saved, "accentColorFromWallpaper");
}

bool applyAccent(const QList<int> &rgb)
{
    const QColor accent = rgb.size() >= 3 ? QColor(rgb[0], rgb[1], rgb[2], rgb.value(3, 255)) : QColor(Qt::transparent);
    return applyScheme({QStringLiteral("--accent-color"), accent.name(QColor::HexArgb)});
}

void reapplyCurrentAccent(const KConfigGroup &general)
{
    const auto current = general.readEntry("AccentColor", QList<int>{});
    const bool wallpaper = general.readEntry("accentColorFromWallpaper", false);
    const bool hasColor = current.size() >= 3 && current.value(3, 255) != 0;
    if ((!wallpaper || hasColor) && !applyAccent(current))
        qWarning("Cannot reapply the newly selected Plasma accent");
}

bool finishFixedFromPastel(KConfig &globals, const KConfigGroup &pending, const KConfigGroup &saved)
{
    const QString target = baseScheme(pending.readEntry("SourceScheme", QString{}));
    globals.reparseConfiguration();
    auto general = globals.group("General");
    if (general.readEntry("ColorScheme", QString{}) != target || !sameAccentKeys(general, pending))
        return true;
    if (!applyAccent(saved.readEntry("AccentColor", QList<int>{}))) {
        qWarning("Cannot apply the original accent for Fixed DMT");
        return false;
    }
    globals.reparseConfiguration();
    if (general.readEntry("ColorScheme", QString{}) != target || !sameAccentKeys(general, pending)) {
        reapplyCurrentAccent(general);
        return true;
    }
    restoreAccent(general, saved);
    if (!globals.sync()) {
        qWarning("Cannot restore the original accent for Fixed DMT");
        return false;
    }
    return true;
}

// Finish a managed Material -> Pastel switch only once Pastel is active.
// If the keys changed after the snapshot (a newer manual edit), leave them.
bool finishPastelFromMaterial(KConfig &globals, const KConfigGroup &pending, const KConfigGroup &saved)
{
    globals.reparseConfiguration();
    auto general = globals.group("General");
    if (!isPastelScheme(general.readEntry("ColorScheme", QString{})) || !sameAccentKeys(general, pending))
        return true;
    restoreAccent(general, saved);
    general.writeEntry("accentColorFromWallpaper", true, KConfig::Notify);
    if (!globals.sync()) {
        qWarning("Cannot restore the Pastel accent after Material");
        return false;
    }
    return true;
}

bool changeMode(const QString &mode, KConfig &state)
{
    const QString current = activeScheme();
    const QString base = baseScheme(current);
    if (base.isEmpty()) {
        qWarning("An active DMT color scheme is required (found %s)", qPrintable(current));
        return false;
    }

    const bool material = mode == QLatin1String("material");
    const bool pastel = mode == QLatin1String("pastel");
    const QString target = material ? base + materialSuffix : pastel ? base + pastelSuffix : base;
    if (target == current)
        return true;

    if (material) {
        Palette palette;
        const bool dark = base.endsWith(QLatin1String("Dark"));
        if (!palette.load())
            return false;
        const quint32 seed = palette.seed(wallpaper(), dark);
        if (!writeScheme(base, seed, palette.roles(seed, dark)))
            return false;
    }

    KConfig globals(globalsFile, KConfig::NoGlobals);
    auto general = globals.group("General");
    // The group name predates Pastel; it now holds the common pre-dynamic
    // baseline for both Pastel and Material 3, so existing Material
    // records are reused as-is.
    auto saved = state.group("AccentBeforeMaterial");
    auto pending = state.group("AccentBeforePaletteTransition");
    const bool wasDynamic = isDynamicScheme(current);
    // Existing records without an ownership flag were created for Material.
    const bool materialOwnedAccent = wasDynamic && saved.readEntry("Recorded", false)
        && saved.readEntry("MaterialOwnsAccent", true);
    const auto previous = accentKeys(general);

    const bool enteringDynamic = (material || pastel) && !wasDynamic;
    const bool staleLegacyFallback = isPastelScheme(current) && saved.readEntry("LegacyPastelFallback", false)
        && !hasTemporaryAccent(general);
    const bool legacyPastelToMaterial = material && isPastelScheme(current)
        && (!saved.readEntry("Recorded", false) || staleLegacyFallback);
    if (enteringDynamic || legacyPastelToMaterial) {
        // Old Pastel installs have no pre-Pastel baseline. Save their
        // observable accent before Material takes temporary ownership.
        saved.deleteGroup();
        for (auto entry = previous.cbegin(); entry != previous.cend(); ++entry)
            saved.writeEntry(entry.key().constData(), entry.value());
        saved.writeEntry("Recorded", true);
        saved.writeEntry("MaterialOwnsAccent", material);
        if (legacyPastelToMaterial)
            saved.writeEntry("LegacyPastelFallback", true);
    } else if (material && saved.readEntry("Recorded", false)) {
        saved.writeEntry("MaterialOwnsAccent", true);
    }
    // Snapshot the current values before a first entry or a managed Pastel exit.
    // The pre-dynamic baseline remains reserved for a completed Fixed exit.
    const bool fixedFromPastel = !material && !pastel && isPastelScheme(current)
        && saved.readEntry("Recorded", false) && !staleLegacyFallback;
    const bool pastelFromMaterial = pastel && isMaterialScheme(current)
        && saved.readEntry("Recorded", false) && !saved.readEntry("LegacyPastelFallback", false);
    const bool managedPastelExit = (material && isPastelScheme(current)) || fixedFromPastel;
    if (managedPastelExit || enteringDynamic || pastelFromMaterial) {
        pending.deleteGroup();
        for (auto entry = previous.cbegin(); entry != previous.cend(); ++entry)
            pending.writeEntry(entry.key().constData(), entry.value());
        pending.writeEntry("PendingPaletteTransition", true);
        pending.writeEntry("SourceScheme", current);
        pending.writeEntry("ToMaterial", material);
        if (enteringDynamic)
            pending.writeEntry("FirstDynamicFrom", current);
    }
    if (!state.sync()) {
        qWarning("Cannot save the previous Plasma accent settings");
        return false;
    }

    if (material) {
        general.writeEntry("AccentColor", QList<int>{0, 0, 0, 0}, KConfig::Notify);
        general.writeEntry("accentColorFromWallpaper", false, KConfig::Notify);
    } else if (pastel && !pastelFromMaterial) {
        if (isMaterialScheme(current) && saved.readEntry("Recorded", false))
            restoreAccent(general, saved);
        general.writeEntry("accentColorFromWallpaper", true, KConfig::Notify);
    } else if (!pastel && !fixedFromPastel && saved.readEntry("Recorded", false) && !staleLegacyFallback) {
        // Pastel keeps its own accent until Plasma confirms the Fixed scheme.
        restoreAccent(general, saved);
    }

    const auto attempted = accentKeys(general);
    const bool synced = fixedFromPastel || pastelFromMaterial || globals.sync();
    const QString applied = synced && applyScheme({target}) ? target : activeScheme();
    // Plasma may already have switched between light and dark variants of
    // the requested dynamic mode by the time a delayed helper reports back.
    const bool reachedMode = material ? isMaterialScheme(applied) : pastel ? isPastelScheme(applied) : applied == target;
    if (!synced || !reachedMode) {
        if (fixedFromPastel || pastelFromMaterial)
            return false;
        globals.reparseConfiguration();
        if (accentKeys(general) == attempted) {
            for (const auto &key : {"AccentColor", "accentColorFromWallpaper"}) {
                if (previous.contains(key))
                    general.writeEntry(key, previous.value(key), KConfig::Notify);
                else
                    general.deleteEntry(key, KConfig::Notify);
            }
        }
        const bool rolledBack = globals.sync();
        if (rolledBack && (managedPastelExit || enteringDynamic)) {
            pending.deleteGroup();
            if (enteringDynamic)
                saved.deleteGroup();
            if (!state.sync())
                qWarning("Cannot clear the pending DMT palette transition snapshot");
        }
        if (rolledBack && material && saved.readEntry("Recorded", false)) {
            if (legacyPastelToMaterial)
                saved.deleteGroup();
            else
                saved.writeEntry("MaterialOwnsAccent", materialOwnedAccent);
            if (!state.sync())
                qWarning("Cannot roll back the Plasma accent ownership record");
        }
        return false;
    }
    if (fixedFromPastel && !finishFixedFromPastel(globals, pending, saved))
        return false;
    if (pastelFromMaterial && !finishPastelFromMaterial(globals, pending, saved))
        return false;
    pending.deleteGroup();
    if (pastel && saved.readEntry("Recorded", false) && !saved.readEntry("LegacyPastelFallback", false))
        saved.writeEntry("MaterialOwnsAccent", false);
    else if (!material)
        saved.deleteGroup();
    if (!state.sync())
        qWarning("Cannot update the Plasma accent ownership record");
    return true;
}

// A selector can be interrupted after Plasma applies Material but before
// it clears the pending record. Recognize the applied scheme under the lock.
void finishMaterialEntry(KConfig &state)
{
    state.reparseConfiguration();
    auto pending = state.group("AccentBeforePaletteTransition");
    if (!pending.readEntry("PendingPaletteTransition", false))
        return;
    // A Material -> Pastel snapshot is not finished while Material is
    // still active; its keys must stay temporary until Pastel applies.
    if (isMaterialScheme(pending.readEntry("SourceScheme", QString{}))
        && !pending.readEntry("ToMaterial", false)
        && pending.readEntry("FirstDynamicFrom", QString{}).isEmpty())
        return;
    pending.deleteGroup();
    if (!state.sync())
        qWarning("Cannot finish the pending Material entry snapshot");
}

// Caller holds the update lock. Return false when Material is active and
// the watcher should continue.
bool recoverPendingAccent(KConfig &state)
{
    KConfig globals(globalsFile, KConfig::NoGlobals);
    globals.reparseConfiguration();
    auto general = globals.group("General");
    const QString scheme = general.readEntry("ColorScheme", QString{});
    if (isMaterialScheme(scheme)) {
        finishMaterialEntry(state);
        return false;
    }

    state.reparseConfiguration();
    auto saved = state.group("AccentBeforeMaterial");
    auto pending = state.group("AccentBeforePaletteTransition");
    bool interruptedMaterial = false;
    bool interruptedFirstMaterial = false;
    if (pending.readEntry("PendingPaletteTransition", false)) {
        const QString schemeNow = general.readEntry("ColorScheme", QString{});
        const QString firstDynamicFrom = pending.readEntry("FirstDynamicFrom", QString{});
        const bool toMaterial = pending.readEntry("ToMaterial", false);
        // Keep the existing Material recovery even if Plasma left DMT before
        // applying Material. A newer accent is handled as an abandoned entry.
        interruptedMaterial = toMaterial && hasTemporaryAccent(general);
        interruptedFirstMaterial = !firstDynamicFrom.isEmpty() && interruptedMaterial;
        if (!firstDynamicFrom.isEmpty() && !interruptedFirstMaterial) {
            const bool enteredMode = toMaterial ? hasTemporaryAccent(general) : general.readEntry("accentColorFromWallpaper", false);
            const bool wroteAccent = enteredMode && (toMaterial || sameAccentKey(general, pending, "AccentColor"));
            if (schemeNow == firstDynamicFrom && wroteAccent) {
                restoreAccent(general, pending);
                if (!globals.sync()) {
                    qWarning("Cannot restore the accent after an interrupted DMT palette entry");
                    return true;
                }
            }
            // Material was handled above. A Pastel variant also confirms
            // entry, even if Plasma changed the variant during the attempt.
            if (toMaterial || !isPastelScheme(schemeNow) || !enteredMode)
                saved.deleteGroup();
            pending.deleteGroup();
            if (!state.sync())
                qWarning("Cannot clear the pending DMT palette entry snapshot");
            return true;
        }
        const QString sourceScheme = pending.readEntry("SourceScheme", QString{});
        const bool fixedFromPastel = !toMaterial && isPastelScheme(sourceScheme);
        if (fixedFromPastel && saved.readEntry("Recorded", false) && !isPastelScheme(schemeNow)) {
            if (!finishFixedFromPastel(globals, pending, saved))
                return true;
            pending.deleteGroup();
            saved.deleteGroup();
            if (!state.sync())
                qWarning("Cannot clear the completed Pastel exit snapshot");
            return !isMaterialScheme(general.readEntry("ColorScheme", QString{}));
        }
        if (!toMaterial && isMaterialScheme(sourceScheme) && firstDynamicFrom.isEmpty()
            && isPastelScheme(schemeNow) && saved.readEntry("Recorded", false)
            && !saved.readEntry("LegacyPastelFallback", false)) {
            // A Pastel variant confirms the switch; finish it unless the
            // keys were edited after the snapshot was taken.
            if (!finishPastelFromMaterial(globals, pending, saved))
                return true; // Keep the snapshot for the next startup.
            pending.deleteGroup();
            saved.writeEntry("MaterialOwnsAccent", false);
            if (!state.sync())
                qWarning("Cannot clear the pending DMT palette transition snapshot");
            return true;
        }
        if (!interruptedFirstMaterial && isPastelScheme(schemeNow) && saved.readEntry("Recorded", false)) {
            // Only undo our interrupted write. Keep any later user edit.
            const bool wroteAccent = toMaterial && hasTemporaryAccent(general);
            if (wroteAccent) {
                restoreAccent(general, pending);
                if (!globals.sync()) {
                    qWarning("Cannot restore the pending DMT palette transition snapshot");
                    return true; // Keep the snapshot for the next startup.
                }
            }
            pending.deleteGroup();
            if (saved.readEntry("LegacyPastelFallback", false))
                saved.deleteGroup();
            else
                saved.writeEntry("MaterialOwnsAccent", false);
            if (!state.sync())
                qWarning("Cannot clear the pending DMT palette transition snapshot");
            return true;
        }
        // Keep the observed snapshot until the interrupted write is recovered.
        if (!interruptedMaterial) {
            pending.deleteGroup();
            if (!state.sync())
                qWarning("Cannot clear the pending DMT palette transition snapshot");
        }
    }
    if (!saved.readEntry("Recorded", false))
        return true;
    if (saved.readEntry("MaterialOwnsAccent", true) && hasTemporaryAccent(general)) {
        // Keep the temporary values until Plasma applies the accent, so a
        // failed command remains eligible for recovery at the next startup.
        const auto recovery = interruptedMaterial ? pending : saved;
        if (!applyAccent(recovery.readEntry("AccentColor", QList<int>{}))) {
            qWarning("Cannot reapply the previous Plasma accent");
            return true;
        }
        globals.reparseConfiguration();
        if (isMaterialScheme(general.readEntry("ColorScheme", QString{})))
            return false;
        if (hasTemporaryAccent(general)) {
            restoreAccent(general, recovery);
            if (!interruptedMaterial && isPastelScheme(general.readEntry("ColorScheme", QString{})))
                general.writeEntry("accentColorFromWallpaper", true, KConfig::Notify);
            if (!globals.sync()) {
                qWarning("Cannot restore the previous Plasma accent settings");
                return true;
            }
        } else {
            // The helper may have painted the old accent after a new selection.
            reapplyCurrentAccent(general);
        }
    }

    if (interruptedMaterial)
        pending.deleteGroup();
    if (!interruptedFirstMaterial && isPastelScheme(general.readEntry("ColorScheme", QString{}))
        && !saved.readEntry("LegacyPastelFallback", false))
        saved.writeEntry("MaterialOwnsAccent", false);
    else
        saved.deleteGroup();
    if (!state.sync())
        qWarning("Cannot update the Plasma accent ownership record");
    return true;
}

// Pastel entered through DMT with a live baseline. Unmanaged (external
// or legacy) Pastel gets no lingering watcher.
bool isManagedPastel(KConfig &state)
{
    if (!isPastelScheme(activeScheme()))
        return false;
    state.reparseConfiguration();
    const auto saved = state.group("AccentBeforeMaterial");
    const auto pending = state.group("AccentBeforePaletteTransition");
    const bool provisionalMaterial = pending.readEntry("PendingPaletteTransition", false)
        && pending.readEntry("ToMaterial", false) && !pending.readEntry("FirstDynamicFrom", QString{}).isEmpty();
    return saved.readEntry("Recorded", false) && !saved.readEntry("LegacyPastelFallback", false) && !provisionalMaterial;
}

bool watchPalette(KConfig &state, QCoreApplication &app)
{
    const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    QLockFile updateLock(runtime + QStringLiteral("/dmt-material-update.lock"));
    if (updateLock.tryLock(3000)) {
        const bool nonMaterial = recoverPendingAccent(state);
        updateLock.unlock();
        if (nonMaterial && !isManagedPastel(state))
            return true;
    } else if (!isMaterialScheme(activeScheme())) {
        return true; // A --select owns the transition.
    }
    QLockFile singleton(runtime + QStringLiteral("/dmt-material-watch.lock"));
    if (!singleton.tryLock())
        return true;
    Palette palette;
    if (!palette.load())
        return false;

    QTimer timer;
    timer.setInterval(3000);
    QFileSystemWatcher configWatcher;
    configWatcher.addPath(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation));
    QString lastScheme;
    quint32 lastSeed = 0;
    const auto update = [&](bool refreshPalette) {
        if (!updateLock.tryLock())
            return;
        const QString current = activeScheme();
        if (isPastelScheme(current)) {
            // Stay through managed Pastel without palette work; only
            // pending snapshots need recovery. Unmanaged Pastel exits.
            if (!isManagedPastel(state)) {
                const bool recovered = recoverPendingAccent(state);
                updateLock.unlock();
                if (recovered)
                    app.quit();
                return;
            }
            state.reparseConfiguration();
            if (state.group("AccentBeforePaletteTransition").readEntry("PendingPaletteTransition", false))
                recoverPendingAccent(state);
            updateLock.unlock();
            return;
        }
        if (!isMaterialScheme(current)) {
            const bool recovered = recoverPendingAccent(state);
            updateLock.unlock();
            if (recovered)
                app.quit();
            return;
        }

        finishMaterialEntry(state);
        if (!refreshPalette) {
            updateLock.unlock();
            return;
        }
        const QString base = baseScheme(current);
        const bool dark = base.endsWith(QLatin1String("Dark"));
        const auto source = wallpaper();
        if (!source.isEmpty()) {
            const quint32 seed = palette.seed(source, dark);
            if ((current != lastScheme || seed != lastSeed) && activeScheme() == current
                && writeScheme(base, seed, palette.roles(seed, dark))
                && applyScheme({QStringLiteral("--accent-color"), QStringLiteral("transparent")})) {
                notifyColorScheme();
                lastScheme = current;
                lastSeed = seed;
            }
        }
        updateLock.unlock();
    };
    const auto refresh = [&update] { update(true); };
    QObject::connect(&timer, &QTimer::timeout, &app, refresh);
    QObject::connect(&configWatcher, &QFileSystemWatcher::directoryChanged, &app,
                     [&update](const QString &) { update(false); });
    QTimer::singleShot(0, &app, refresh);
    timer.start();
    return app.exec() == 0;
}
}

#ifdef DMT_PALETTE_SELF_TEST
static bool selfTest()
{
    QTemporaryDir directory;
    if (!directory.isValid())
        return false;
    const QString path = directory.filePath(QStringLiteral("wallpaper.png"));
    const quint32 expected = 0xff4285f4;
    QImage image(64, 32, QImage::Format_RGB32);
    image.fill(expected);
    if (!image.save(path))
        return false;

    const QVariantMap source{{QStringLiteral("Image"), QUrl::fromLocalFile(path).toString()}};
    Palette palette;
    if (!palette.load() || palette.seed(source, false) != expected)
        return false;
    const auto light = palette.roles(expected, false);
    const auto dark = palette.roles(expected, true);
    const quint32 lightSurface = light.property(QStringLiteral("surface")).toUInt();
    const quint32 darkSurface = dark.property(QStringLiteral("surface")).toUInt();
    return qAlpha(lightSurface) == 255 && qRed(lightSurface) > 200 && qAlpha(darkSurface) == 255 && qRed(darkSurface) < 70
        && light.property(QStringLiteral("primary")).toUInt() != dark.property(QStringLiteral("primary")).toUInt();
}

static bool accentSelfTest(QCoreApplication &app)
{
    const auto fail = [](int line) {
        qWarning("Accent recovery self-test failed at line %d", line);
        return false;
    };
    QTemporaryDir root;
    if (!root.isValid())
        return fail(__LINE__);
    const QString configDir = root.filePath(QStringLiteral("config"));
    const QString runtimeDir = root.filePath(QStringLiteral("runtime"));
    const QString stubDir = root.filePath(QStringLiteral("bin"));
    const QString stubLog = root.filePath(QStringLiteral("plasma-apply-colorscheme.log"));
    if (!QDir().mkpath(configDir) || !QDir().mkpath(runtimeDir) || !QDir().mkpath(stubDir))
        return fail(__LINE__);
    if (!QFile::setPermissions(runtimeDir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner))
        return fail(__LINE__);
    qputenv("XDG_CONFIG_HOME", QFile::encodeName(configDir));
    qputenv("XDG_RUNTIME_DIR", QFile::encodeName(runtimeDir));
    qputenv("DMT_STUB_LOG", QFile::encodeName(stubLog));
    qputenv("PATH", QFile::encodeName(stubDir) + ':' + qgetenv("PATH"));
    {
        QFile stub(stubDir + QStringLiteral("/plasma-apply-colorscheme"));
        if (!stub.open(QIODevice::WriteOnly))
            return fail(__LINE__);
        stub.write("#!/bin/sh\nprintf '%s\\n' \"$*\" >> \"$DMT_STUB_LOG\"\n"
                   "if [ \"${DMT_STUB_CHANGES_ACCENT:-0}\" = 1 ] && [ \"$2\" = '#ff0a141e' ]; then\n"
                   "    printf '%s\\n' '[General]' 'ColorScheme=BreezeDark' 'AccentColor=50,60,70' 'accentColorFromWallpaper=false' > \"$XDG_CONFIG_HOME/kdeglobals\"\n"
                   "fi\n"
                   "test \"${DMT_STUB_FAIL:-0}\" = 0\n");
        stub.close();
        QFile::setPermissions(stub.fileName(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }

    const QList<int> temporary{0, 0, 0, 0};
    const QList<int> original{10, 20, 30, 255};
    const auto clear = [&] {
        QFile::remove(configDir + QStringLiteral("/kdeglobals"));
        QFile::remove(configDir + QStringLiteral("/dmt-material-colorsrc"));
        QFile::remove(runtimeDir + QStringLiteral("/dmt-material-update.lock"));
        QFile::remove(runtimeDir + QStringLiteral("/dmt-material-watch.lock"));
        QFile::remove(stubLog);
    };
    const auto seed = [&](const QString &scheme, const QList<int> &accent, bool wallpaper,
                          const QList<int> &savedAccent, bool savedWallpaper, bool saveWallpaper) {
        clear();
        KConfig globals(globalsFile, KConfig::NoGlobals);
        globals.reparseConfiguration();
        auto general = globals.group("General");
        general.writeEntry("ColorScheme", scheme);
        general.writeEntry("AccentColor", accent);
        general.writeEntry("accentColorFromWallpaper", wallpaper);
        if (!globals.sync())
            return fail(__LINE__);
        KConfig state(QStringLiteral("dmt-material-colorsrc"), KConfig::SimpleConfig);
        state.reparseConfiguration();
        auto saved = state.group("AccentBeforeMaterial");
        saved.writeEntry("AccentColor", savedAccent);
        if (saveWallpaper)
            saved.writeEntry("accentColorFromWallpaper", savedWallpaper);
        saved.writeEntry("Recorded", true);
        return state.sync();
    };
    const auto readGlobals = [&] {
        KConfig globals(globalsFile, KConfig::NoGlobals);
        globals.reparseConfiguration();
        const auto general = globals.group("General");
        return std::tuple<QList<int>, bool, bool>(general.readEntry("AccentColor", QList<int>{}),
                                                  general.readEntry("accentColorFromWallpaper", false),
                                                  general.hasKey("accentColorFromWallpaper"));
    };
    const auto recorded = [&] {
        KConfig state(QStringLiteral("dmt-material-colorsrc"), KConfig::SimpleConfig);
        state.reparseConfiguration();
        return state.group("AccentBeforeMaterial").readEntry("Recorded", false);
    };
    const auto runWatch = [&] {
        KConfig state(QStringLiteral("dmt-material-colorsrc"), KConfig::SimpleConfig);
        return watchPalette(state, app);
    };

    // Startup restores the recorded accent and applies it.
    if (!seed(QStringLiteral("DMTDark"), temporary, false, original, true, true) || !runWatch())
        return fail(__LINE__);
    if (std::get<0>(readGlobals()) != original || !std::get<1>(readGlobals()) || recorded())
        return fail(__LINE__);
    {
        QFile log(stubLog);
        if (!log.open(QIODevice::ReadOnly) || !QString::fromUtf8(log.readAll()).contains(QStringLiteral("--accent-color #ff0a141e")))
            return fail(__LINE__);
    }
    // A recorded accent without the wallpaper key restores absence.
    if (!seed(QStringLiteral("DMTDark"), temporary, false, original, true, false) || !runWatch())
        return fail(__LINE__);
    if (std::get<0>(readGlobals()) != original || std::get<2>(readGlobals()) || recorded())
        return fail(__LINE__);
    // A manually changed accent is preserved and the record retired.
    if (!seed(QStringLiteral("DMTDark"), {1, 2, 3, 255}, false, original, true, true) || !runWatch())
        return fail(__LINE__);
    if (std::get<0>(readGlobals()) != QList<int>{1, 2, 3, 255} || std::get<1>(readGlobals()) || recorded())
        return fail(__LINE__);
    // A manually changed wallpaper flag is preserved likewise.
    if (!seed(QStringLiteral("DMTDark"), temporary, true, original, true, true) || !runWatch())
        return fail(__LINE__);
    if (std::get<0>(readGlobals()) != temporary || !std::get<1>(readGlobals()) || recorded())
        return fail(__LINE__);
    // An active Material scheme leaves the record alone.
    if (!seed(QStringLiteral("DMTDarkMaterial"), temporary, false, original, true, true))
        return fail(__LINE__);
    {
        KConfig state(QStringLiteral("dmt-material-colorsrc"), KConfig::SimpleConfig);
        QLockFile lock(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)
                       + QStringLiteral("/dmt-material-update.lock"));
        if (!lock.tryLock() || recoverPendingAccent(state) || !recorded())
            return fail(__LINE__);
    }
    // A failed kdeglobals write retains the record.
    if (!seed(QStringLiteral("DMTDark"), temporary, false, original, true, true))
        return fail(__LINE__);
    const auto originalPermissions = QFile::permissions(configDir);
    if (!QFile::setPermissions(configDir, originalPermissions & ~QFile::WriteOwner))
        return fail(__LINE__);
    // Privileged package builders may be able to write despite the mode.
    QTemporaryFile probe(configDir + QStringLiteral("/write-probe-XXXXXX"));
    const bool writeDenied = !probe.open();
    if (writeDenied)
        runWatch();
    if (!QFile::setPermissions(configDir, originalPermissions))
        return fail(__LINE__);
    if (writeDenied && (std::get<0>(readGlobals()) != temporary || !recorded())) {
        qWarning("Accent recovery self-test lost the pending accent after a failed write");
        return fail(__LINE__);
    }
    // A failed Plasma apply can be retried on the next startup.
    if (!seed(QStringLiteral("DMTDark"), temporary, false, original, true, true))
        return fail(__LINE__);
    qputenv("DMT_STUB_FAIL", "1");
    runWatch();
    qunsetenv("DMT_STUB_FAIL");
    if (std::get<0>(readGlobals()) != temporary || !recorded()) {
        qWarning("Accent recovery self-test lost the pending accent after a failed apply");
        return fail(__LINE__);
    }
    if (!runWatch() || std::get<0>(readGlobals()) != original || recorded()) {
        qWarning("Accent recovery self-test could not retry the apply");
        return fail(__LINE__);
    }
    // A selection made while the helper runs must win in the palette too.
    if (!seed(QStringLiteral("DMTDark"), temporary, false, original, true, true))
        return fail(__LINE__);
    qputenv("DMT_STUB_CHANGES_ACCENT", "1");
    const bool recovered = runWatch();
    qunsetenv("DMT_STUB_CHANGES_ACCENT");
    QFile changedAccentLog(stubLog);
    if (!recovered || std::get<0>(readGlobals()) != QList<int>{50, 60, 70} || recorded()
        || !changedAccentLog.open(QIODevice::ReadOnly)
        || !changedAccentLog.readAll().endsWith("--accent-color #ff323c46\n"))
        return fail(__LINE__);
    // A held update lock (racing --select) blocks recovery. The holder must
    // be a separate process: flock locks are per-process, so an in-process
    // QLockFile would not block the watcher.
    if (!seed(QStringLiteral("DMTDark"), temporary, false, original, true, true))
        return fail(__LINE__);
    QProcess holder;
    holder.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--hold-update-lock")});
    if (!holder.waitForReadyRead(5000) || holder.readAllStandardOutput().trimmed() != "locked") {
        qWarning("Accent recovery self-test could not acquire the update lock in the holder");
        return fail(__LINE__);
    }
    const bool watched = runWatch();
    holder.kill();
    holder.waitForFinished(5000);
    const bool held = watched && std::get<0>(readGlobals()) == temporary && recorded();
    if (!held)
        qWarning("Accent recovery self-test changed the accent while another process held the update lock");
    return held;
}
#endif

int main(int argc, char **argv)
{
    // --watch refreshes the GTK CSS, which derives the window corner radius
    // from the title font; that needs a GUI application. The other modes
    // stay headless on QCoreApplication.
    if (argc == 2 && QString::fromLocal8Bit(argv[1]) == QLatin1String("--watch")) {
        QGuiApplication app(argc, argv);
        QLoggingCategory::setFilterRules(QStringLiteral("qt.qml.usedbeforedeclared.warning=false"));
        KConfig state(QStringLiteral("dmt-material-colorsrc"), KConfig::SimpleConfig);
        Darkly::refreshPlasmaPanelStyle();
        Darkly::refreshGtkPalette();
        return watchPalette(state, app) ? 0 : 1;
    }
    QCoreApplication app(argc, argv);
    QLoggingCategory::setFilterRules(QStringLiteral("qt.qml.usedbeforedeclared.warning=false"));
    const QStringList args = app.arguments().mid(1);
#ifdef DMT_PALETTE_SELF_TEST
    if (args == QStringList{QStringLiteral("--self-test")})
        return selfTest() ? 0 : 1;
    if (args == QStringList{QStringLiteral("--self-test-accent")})
        return accentSelfTest(app) ? 0 : 1;
    if (args == QStringList{QStringLiteral("--hold-update-lock")}) {
        QLockFile lock(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)
                       + QStringLiteral("/dmt-material-update.lock"));
        if (!lock.tryLock())
            return 1;
        QTextStream(stdout) << "locked" << Qt::endl;
        QTimer::singleShot(10000, &app, &QCoreApplication::quit);
        return app.exec();
    }
#endif
    KConfig state(QStringLiteral("dmt-material-colorsrc"), KConfig::SimpleConfig);
    if (args.size() == 2 && args.first() == QLatin1String("--select")
        && (args.last() == QLatin1String("fixed") || args.last() == QLatin1String("pastel") || args.last() == QLatin1String("material"))) {
        const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
        QLockFile lock(runtime + QStringLiteral("/dmt-material-update.lock"));
        if (!lock.tryLock(3000)) {
            qWarning("Cannot lock the DMT palette update: %d", int(lock.error()));
            return 1;
        }
        state.reparseConfiguration();
        if (!isMaterialScheme(activeScheme()) && state.group("AccentBeforePaletteTransition").readEntry("PendingPaletteTransition", false)) {
            recoverPendingAccent(state);
            if (state.group("AccentBeforePaletteTransition").readEntry("PendingPaletteTransition", false))
                return 1;
        }
        if (!changeMode(args.last(), state))
            return 1;
        if (args.last() == QLatin1String("material")
            || (args.last() == QLatin1String("pastel") && isManagedPastel(state))) {
            QProcess watcher;
            watcher.setProgram(app.applicationFilePath());
            watcher.setArguments({QStringLiteral("--watch")});
            watcher.setStandardOutputFile(QProcess::nullDevice());
            watcher.setStandardErrorFile(QProcess::nullDevice());
            if (!watcher.startDetached())
                return 1;
        }
        return 0;
    }
    qWarning("Usage: dmt-material-colors --select fixed|pastel|material or --watch");
    return 2;
}

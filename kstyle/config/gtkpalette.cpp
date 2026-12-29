// SPDX-License-Identifier: GPL-2.0-or-later
#include "gtkpalette.h"

#include <KConfig>
#include <KConfigGroup>
#include <QFile>
#include <QFileInfo>
#include <QCoreApplication>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QLockFile>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <array>
#include <filesystem>

namespace Darkly
{
namespace
{
const QByteArray beginMarker = "\n/* DMT palette: begin */\n";
const QByteArray endMarker = "\n/* DMT palette: end */";

QString gtkConfigDir(int version)
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/gtk-%1.0/").arg(version);
}

struct Stylesheet {
    QString path;
    QByteArray original;
    QByteArray updated;
};

int decorationSmallSpacing()
{
    // Match KDecoration3::DecorationSettings: the title font's 'M' height,
    // rounded up to even, quartered with a minimum of 2. QFontDatabase needs
    // a GUI application, so headless callers (QCoreApplication) use the minimum.
    // QGuiApplication::instance() is inherited and non-null for a QCoreApplication.
    if (!qobject_cast<QGuiApplication *>(QCoreApplication::instance()))
        return 2;
    int gridUnit = QFontMetrics(QFontDatabase::systemFont(QFontDatabase::TitleFont)).boundingRect(QLatin1Char('M')).height();
    if (gridUnit % 2 != 0)
        gridUnit++;
    return std::max(2, gridUnit / 4);
}

QByteArray windowCornerRadius()
{
    // Same selection as Darkly::Decoration::setScaledCornerRadius: the
    // Windeco override when set, otherwise the Common fallback. Logical
    // pixels only; the decoration snaps the scaled value, GTK scales CSS.
    const KConfig config(QStringLiteral("dmtrc"), KConfig::NoGlobals);
    const int other = config.group(QStringLiteral("Windeco")).readEntry(QStringLiteral("OtherCornerRadius"), -1);
    const int effective = other < 0 ? std::clamp(config.group(QStringLiteral("Common")).readEntry(QStringLiteral("CornerRadius"), 8), 1, 8)
                                   : std::clamp(other, 0, 8);
    return QByteArray::number(effective * decorationSmallSpacing()) + "px";
}

QByteArray buttonCornerRadius()
{
    // [Common] ButtonCornerRadius: -1 = auto (current GTK capsule), 0 = square,
    // otherwise the given logical pixel radius.
    const int radius = KConfig(QStringLiteral("dmtrc"), KConfig::NoGlobals)
                           .group(QStringLiteral("Common"))
                           .readEntry(QStringLiteral("ButtonCornerRadius"), -1);
    if (radius < 0)
        return "999px";
    return QByteArray::number(std::clamp(radius, 0, 32)) + "px";
}

bool writeStylesheet(const QString &path, const QByteArray &contents)
{
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size() && file.commit();
}

QByteArray alpha(int percent)
{
    return QByteArray::number(std::clamp(percent, 0, 100) / 100.0);
}

QByteArray surfaceColors(const GtkSurfaceOpacity &opacity)
{
    const auto window = alpha(opacity.window);
    const auto header = alpha(opacity.header);
    const auto popup = alpha(opacity.popup);
    const auto card = alpha(opacity.card);
    return "@define-color dmt_window_bg alpha(@theme_bg_color_breeze, " + window + ");\n"
        + "@define-color dmt_view_bg alpha(@theme_base_color_breeze, " + window + ");\n"
        + "@define-color dmt_header_bg alpha(@theme_header_background_breeze, " + header + ");\n"
        + "@define-color dmt_header_backdrop alpha(@theme_header_background_backdrop_breeze, " + header + ");\n"
        + "@define-color dmt_popup_bg alpha(@tooltip_background_breeze, " + popup + ");\n"
        + "@define-color dmt_card_bg alpha(@theme_button_background_normal_breeze, " + card + ");\n";
}

QByteArray popupBackdropCss(const GtkSurfaceOpacity &opacity)
{
    // Opt-in only, and only on translucent surfaces: popovers key off
    // GtkPopupOpacity, dialogs off GtkWindowOpacity. GTK 4.22 filters
    // in-window; >= 4.24 forwards it as a compositor background effect.
    if (!opacity.popupBackdropBlur)
        return {};
    QByteArray css;
    if (opacity.popup < 100)
        css += "popover > contents {\n  backdrop-filter: blur(12px);\n}\n";
    if (opacity.window < 100)
        css += "window.csd.dialog.message {\n  backdrop-filter: blur(12px);\n}\n"
               "dialog sheet.background {\n  backdrop-filter: blur(12px);\n}\n";
    return css;
}

QByteArray controlColors(QByteArray style, const GtkSurfaceOpacity &opacity)
{
    style.replace("@DMT_BUTTON_ALPHA@", alpha(opacity.button));
    // Leave the scroll thumb visible even when button fills are transparent.
    const auto button = std::clamp(opacity.button, 0, 100) / 100.0;
    style.replace("@DMT_SCROLL_THUMB_ALPHA@", QByteArray::number(0.35 + 0.65 * button));
    style.replace("@DMT_BUTTON_ACCENT_FG@", opacity.button < 50 ? "@theme_fg_color" : "@theme_selected_fg_color_breeze");
    style.replace("@DMT_INPUT_ALPHA@", alpha(opacity.input));
    style.replace("@DMT_TAB_ALPHA@", alpha(opacity.tab));
    style.replace("@DMT_SELECTION_ALPHA@", alpha(opacity.selection));
    style.replace("@DMT_SELECTION_FG@", opacity.selection < 50 ? "@theme_fg_color" : "@theme_selected_fg_color_breeze");
    style.replace("@DMT_WINDOW_ALPHA@", alpha(opacity.window));
    style.replace("@DMT_HEADER_ALPHA@", alpha(opacity.header));
    style.replace("@DMT_CARD_ALPHA@", alpha(opacity.card));
    return style;
}

enum class PrepareResult {
    Prepared, // Readable; updated holds the new contents (possibly unchanged).
    Skipped,  // Absent or, when enabling, not Plasma-integrated: leave untouched.
    Failed,   // Real read/prepare failure: abort the whole update.
};

bool pathIsMissing(const QString &path)
{
    std::error_code error;
    const auto status = std::filesystem::symlink_status(QFile::encodeName(path).constData(), error);
    return status.type() == std::filesystem::file_type::not_found
        && (!error || error == std::errc::no_such_file_or_directory);
}

PrepareResult prepareStylesheet(int version, bool enabled, const GtkSurfaceOpacity &opacity, Stylesheet &style)
{
    const QString directory = gtkConfigDir(version);
    style.path = directory + QStringLiteral("gtk.css");
    QFile file(style.path);
    if (!file.open(QIODevice::ReadOnly))
        return pathIsMissing(style.path) ? PrepareResult::Skipped : PrepareResult::Failed;

    style.original = file.readAll();
    if (file.error() != QFileDevice::NoError)
        return PrepareResult::Failed;

    style.updated = style.original;
    const auto start = style.updated.indexOf(beginMarker);
    if (start >= 0) {
        const auto end = style.updated.indexOf(endMarker, start + beginMarker.size());
        if (end < 0)
            return PrepareResult::Failed;
        style.updated.remove(start, end + endMarker.size() - start);
    }

    if (enabled) {
        // KDE owns colors.css and updates its named colors whenever the Plasma palette changes.
        if (!style.updated.contains("colors.css"))
            return PrepareResult::Skipped;
        const QFileInfo exportFile(directory + QStringLiteral("colors.css"));
        if (!exportFile.isFile() || !exportFile.isReadable())
            return pathIsMissing(exportFile.filePath()) ? PrepareResult::Skipped : PrepareResult::Failed;

        QFile common(QStringLiteral(":/dmt/gtk/common.css"));
        if (!common.open(QIODevice::ReadOnly))
            return PrepareResult::Failed;
        style.updated += beginMarker + surfaceColors(opacity) + controlColors(common.readAll().trimmed(), opacity);
        if (version == 4) {
            QFile gtk4(QStringLiteral(":/dmt/gtk/gtk4.css"));
            if (!gtk4.open(QIODevice::ReadOnly))
                return PrepareResult::Failed;
            auto gtk4Style = controlColors(gtk4.readAll().trimmed(), opacity);
            gtk4Style.replace("@DMT_WINDOW_CORNER_RADIUS@", windowCornerRadius());
            gtk4Style.replace("@DMT_BUTTON_CORNER_RADIUS@", buttonCornerRadius());
            style.updated += '\n' + gtk4Style;
            const auto backdrop = popupBackdropCss(opacity);
            if (!backdrop.isEmpty())
                style.updated += '\n' + backdrop;
        }
        style.updated += endMarker;
    }
    return PrepareResult::Prepared;
}
}

bool gtkPaletteEnabled()
{
    for (const int version : {3, 4}) {
        QFile file(gtkConfigDir(version) + QStringLiteral("gtk.css"));
        if (file.open(QIODevice::ReadOnly) && file.readAll().contains(beginMarker))
            return true;
    }
    return false;
}

static bool updateGtkPalette(bool enabled, const GtkSurfaceOpacity &opacity, bool refreshOnly)
{
    QLockFile lock(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/dmt-gtk-palette.lock"));
    if (!lock.tryLock(500))
        return false;
    if (refreshOnly && !gtkPaletteEnabled())
        return true;
    std::array<Stylesheet, 2> styles;
    std::array<bool, 2> prepared{};
    for (int i = 0; i < 2; ++i) {
        const auto result = prepareStylesheet(i == 0 ? 3 : 4, enabled, opacity, styles[i]);
        if (result == PrepareResult::Failed)
            return false;
        prepared[i] = result == PrepareResult::Prepared;
    }
    if (!prepared[0] && !prepared[1])
        return refreshOnly || !enabled; // Enabling with no integrated version fails; disable/refresh are no-ops.

    for (std::size_t i = 0; i < styles.size(); ++i) {
        if (!prepared[i] || styles[i].updated == styles[i].original)
            continue;
        if (!writeStylesheet(styles[i].path, styles[i].updated)) {
            for (std::size_t previous = 0; previous < i; ++previous) {
                if (prepared[previous] && styles[previous].updated != styles[previous].original)
                    writeStylesheet(styles[previous].path, styles[previous].original);
            }
            return false;
        }
    }
    return true;
}
bool applyGtkPalette(bool enabled, const GtkSurfaceOpacity &opacity)
{
    return updateGtkPalette(enabled, opacity, false);
}

void refreshGtkPalette()
{
    const KConfig config(QStringLiteral("dmtrc"), KConfig::NoGlobals);
    const auto style = config.group("Style");
    updateGtkPalette(true,
                     {style.readEntry("GtkWindowOpacity", 100), style.readEntry("GtkHeaderOpacity", 100), style.readEntry("GtkPopupOpacity", 100),
                      style.readEntry("GtkCardOpacity", 100), style.readEntry("GtkButtonOpacity", 100),
                      style.readEntry("GtkInputOpacity", 100), style.readEntry("GtkTabOpacity", 100), style.readEntry("GtkSelectionOpacity", 100),
                      style.readEntry("PopupBackdropBlur", false)},
                     true);
}
}

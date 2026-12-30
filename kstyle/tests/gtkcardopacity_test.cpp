// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Regression check for GtkCardOpacity: applyGtkPalette() must generate
 * dmt_card_bg with the card alpha (and only that alpha), and
 * refreshGtkPalette() must default a pre-existing config without the
 * key to opaque. Runs entirely in a temp XDG_CONFIG_HOME.
 */

#include <QTest>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include "gtkpalette.h"

class GtkCardOpacityTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_configDir;

    void seedGtkCss();
    void seedGtkCssVersion(int version, const QString &contents);
    void removeGtkDir(int version);
    void writeGtkCss(int version, const QString &contents);
    QString readGtkCss(int version);
    void writeDmtrc(const QByteArray &body);

private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    void init();

    void testCardAlphaGenerated();
    void testSidebarBorderRemoved();
    void testLegacyConfigDefaultsToOpaque();
    void testDisableRestoresPrefix();
    void testControlAlphasOnRefresh();
    void testWindowCornerRadius();
    void testButtonCornerRadius();
    void testPopupBackdropBlur();
    void testGtk4OnlyApplyAndRefresh();
    void testGtk3OnlyApplyAndRefresh();
    void testApplyFailsWhenNoVersionEligible();
    void testPrepareFailureBlocksOtherVersion();
    void testDisableCleansNonIntegratedManagedBlock();
};

void GtkCardOpacityTest::initTestCase()
{
    QVERIFY(m_configDir.isValid());
    qputenv("XDG_CONFIG_HOME", QFile::encodeName(m_configDir.path()));
}

void GtkCardOpacityTest::cleanupTestCase()
{
    qunsetenv("XDG_CONFIG_HOME");
}

void GtkCardOpacityTest::seedGtkCss()
{
    for (const int version : {3, 4}) {
        const QString dir = m_configDir.path() + QStringLiteral("/gtk-%1.0/").arg(version);
        QVERIFY(QDir().mkpath(dir));
        QFile colors(dir + QStringLiteral("colors.css"));
        QVERIFY(colors.open(QIODevice::WriteOnly));
        colors.close();
        QFile css(dir + QStringLiteral("gtk.css"));
        QVERIFY(css.open(QIODevice::WriteOnly));
        css.write("@import 'colors.css';\n");
        css.close();
    }
}

void GtkCardOpacityTest::seedGtkCssVersion(int version, const QString &contents)
{
    const QString dir = m_configDir.path() + QStringLiteral("/gtk-%1.0/").arg(version);
    QVERIFY(QDir().mkpath(dir));
    QFile colors(dir + QStringLiteral("colors.css"));
    QVERIFY(colors.open(QIODevice::WriteOnly));
    colors.close();
    writeGtkCss(version, contents);
}

void GtkCardOpacityTest::removeGtkDir(int version)
{
    QVERIFY(QDir(m_configDir.path() + QStringLiteral("/gtk-%1.0/").arg(version)).removeRecursively());
}

void GtkCardOpacityTest::writeGtkCss(int version, const QString &contents)
{
    const QString dir = m_configDir.path() + QStringLiteral("/gtk-%1.0/").arg(version);
    QVERIFY(QDir().mkpath(dir));
    QFile css(dir + QStringLiteral("gtk.css"));
    QVERIFY(css.open(QIODevice::WriteOnly));
    QCOMPARE(css.write(QFile::encodeName(contents)), qint64(QFile::encodeName(contents).size()));
    css.close();
}

QString GtkCardOpacityTest::readGtkCss(int version)
{
    QFile file(m_configDir.path() + QStringLiteral("/gtk-%1.0/gtk.css").arg(version));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

void GtkCardOpacityTest::writeDmtrc(const QByteArray &body)
{
    QFile file(m_configDir.path() + QStringLiteral("/dmtrc"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(body), body.size());
}

void GtkCardOpacityTest::init()
{
    seedGtkCss();
    QFile::remove(m_configDir.path() + QStringLiteral("/dmtrc"));
}

void GtkCardOpacityTest::testCardAlphaGenerated()
{
    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 0}));
    const QString css = readGtkCss(4);
    QVERIFY(css.contains(QStringLiteral("dmt_card_bg alpha(@theme_button_background_normal_breeze, 0)")));
    QVERIFY(css.contains(QStringLiteral("@define-color card_bg_color @dmt_card_bg")));
    QVERIFY(css.contains(QStringLiteral("dmt_window_bg alpha(@theme_bg_color_breeze, 0.48)")));
    QVERIFY(css.contains(QStringLiteral("dmt_header_bg alpha(@theme_header_background_breeze, 0.45)")));
    QVERIFY(css.contains(QStringLiteral("dmt_popup_bg alpha(@tooltip_background_breeze, 0.45)")));
    QVERIFY(css.contains(QStringLiteral("0 0 0 1px alpha(alpha(@theme_fg_color, 0.18), 0.48)")));

    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 45}));
    QVERIFY(readGtkCss(4).contains(QStringLiteral("dmt_card_bg alpha(@theme_button_background_normal_breeze, 0.45)")));

    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 100}));
    QVERIFY(readGtkCss(4).contains(QStringLiteral("dmt_card_bg alpha(@theme_button_background_normal_breeze, 1)")));
}

void GtkCardOpacityTest::testSidebarBorderRemoved()
{
    QVERIFY(Darkly::applyGtkPalette(true, {}));
    // libadwaita .sidebar-pane border (Flatseal NavigationSplitView) via variable, GTK 4 only.
    const QString gtk4 = readGtkCss(4);
    QVERIFY(gtk4.contains(QStringLiteral("@define-color sidebar_border_color transparent;")));
    QVERIFY(gtk4.contains(QStringLiteral("--sidebar-border-color: transparent;")));
    QVERIFY(gtk4.contains(QStringLiteral("--secondary-sidebar-border-color: transparent;")));
    // Stock .sidebar pane border (Lutris), shared by GTK 3 and GTK 4.
    const QString sidebarRule = QStringLiteral(".sidebar:not(separator) {\n  border-left: none;\n  border-right: none;\n}");
    QVERIFY(gtk4.contains(sidebarRule));
    QVERIFY(readGtkCss(3).contains(sidebarRule));
}

void GtkCardOpacityTest::testLegacyConfigDefaultsToOpaque()
{
    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 0}));
    writeDmtrc("[Style]\nGtkWindowOpacity=48\nGtkHeaderOpacity=45\nGtkPopupOpacity=45\n");
    Darkly::refreshGtkPalette();
    const QString css = readGtkCss(4);
    QVERIFY(css.contains(QStringLiteral("dmt_card_bg alpha(@theme_button_background_normal_breeze, 1)")));
    QVERIFY(css.contains(QStringLiteral("dmt_window_bg alpha(@theme_bg_color_breeze, 0.48)")));
}

void GtkCardOpacityTest::testDisableRestoresPrefix()
{
    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 0}));
    QVERIFY(readGtkCss(4).contains(QStringLiteral("dmt_card_bg")));
    QVERIFY(Darkly::applyGtkPalette(false, {48, 45, 45, 0}));
    QCOMPARE(readGtkCss(4), QStringLiteral("@import 'colors.css';\n"));
}

void GtkCardOpacityTest::testControlAlphasOnRefresh()
{
    QVERIFY(Darkly::applyGtkPalette(true, {}));
    QVERIFY(readGtkCss(4).contains(QStringLiteral("alpha(@theme_base_color, 1)")));
    writeDmtrc("[Style]\nGtkButtonOpacity=25\nGtkInputOpacity=35\nGtkTabOpacity=45\nGtkSelectionOpacity=55\n");
    Darkly::refreshGtkPalette();
    for (const int version : {3, 4}) {
        const auto css = readGtkCss(version);
        QVERIFY(css.contains(QStringLiteral("alpha(mix(@theme_bg_color, @theme_fg_color, 0.08), 0.25)")));
        QVERIFY(css.contains(QStringLiteral("alpha(@theme_base_color, 0.35)")));
        QVERIFY(css.contains(QStringLiteral("alpha(@theme_selected_bg_color, 0.55)")));
        QVERIFY(!css.contains(QStringLiteral("@DMT_")));
    }
    QVERIFY(readGtkCss(4).contains(QStringLiteral("alpha(@dmt_header_bg, 0.45)")));
    QVERIFY(readGtkCss(4).contains(QStringLiteral("alpha(@theme_fg_color, 0.5125)")));
}

void GtkCardOpacityTest::testWindowCornerRadius()
{
    // Independent expectation: KDecoration3 smallSpacing from the title font.
    int gridUnit = QFontMetrics(QFontDatabase::systemFont(QFontDatabase::TitleFont)).boundingRect(QLatin1Char('M')).height();
    if (gridUnit % 2 != 0)
        gridUnit++;
    const int spacing = qMax(2, gridUnit / 4);
    QVERIFY(spacing >= 2);
    const auto radius = [spacing](int units) {
        return QStringLiteral("border-radius: %1px;").arg(units * spacing);
    };

    // No dmtrc: Windeco unset (-1) falls back to Common default 8.
    QVERIFY(Darkly::applyGtkPalette(true, {}));
    QVERIFY(readGtkCss(4).contains(radius(8)));
    QVERIFY(!readGtkCss(4).contains(QStringLiteral("@DMT_WINDOW_CORNER_RADIUS@")));

    // Square corners via the explicit override.
    writeDmtrc("[Windeco]\nOtherCornerRadius=0\n");
    Darkly::refreshGtkPalette();
    QVERIFY(readGtkCss(4).contains(radius(0)));

    // Explicit override wins over the Common fallback.
    writeDmtrc("[Windeco]\nOtherCornerRadius=2\n[Common]\nCornerRadius=8\n");
    Darkly::refreshGtkPalette();
    QVERIFY(readGtkCss(4).contains(radius(2)));

    // Unset override falls back to the configured Common value.
    writeDmtrc("[Windeco]\nOtherCornerRadius=-1\n[Common]\nCornerRadius=3\n");
    Darkly::refreshGtkPalette();
    QVERIFY(readGtkCss(4).contains(radius(3)));
}

void GtkCardOpacityTest::testButtonCornerRadius()
{
    const QString rule = QStringLiteral(":not(windowcontrols):not(menubutton):not(dropdown):not(spinbutton) > button.text-button:not(.flat):not(.image-button) {\n  border-radius: %1px;\n}");

    // No dmtrc: unset ButtonCornerRadius defaults to auto (capsule).
    QVERIFY(Darkly::applyGtkPalette(true, {}));
    QVERIFY(readGtkCss(4).contains(rule.arg(999)));
    QVERIFY(!readGtkCss(4).contains(QStringLiteral("@DMT_BUTTON_CORNER_RADIUS@")));
    QVERIFY(!readGtkCss(3).contains(QStringLiteral("button.text-button")));
    QVERIFY(!readGtkCss(3).contains(QStringLiteral("@DMT_BUTTON_CORNER_RADIUS@")));

    // Square corners.
    writeDmtrc("[Common]\nButtonCornerRadius=0\n");
    Darkly::refreshGtkPalette();
    QVERIFY(readGtkCss(4).contains(rule.arg(0)));
    QVERIFY(!readGtkCss(3).contains(QStringLiteral("button.text-button")));

    // Explicit positive radius, then back to auto.
    writeDmtrc("[Common]\nButtonCornerRadius=8\n");
    Darkly::refreshGtkPalette();
    QVERIFY(readGtkCss(4).contains(rule.arg(8)));

    writeDmtrc("[Common]\nButtonCornerRadius=-1\n");
    Darkly::refreshGtkPalette();
    QVERIFY(readGtkCss(4).contains(rule.arg(999)));
}

void GtkCardOpacityTest::testPopupBackdropBlur()
{
    const auto popoverRule = QStringLiteral("popover > contents {\n  backdrop-filter: blur(12px);\n}");
    const auto messageRule = QStringLiteral("window.csd.dialog.message {\n  backdrop-filter: blur(12px);\n}");
    const auto sheetRule = QStringLiteral("dialog sheet.background {\n  backdrop-filter: blur(12px);\n}");

    // Off by default: no backdrop-filter in either stylesheet, and the #64 rim stays.
    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 45}));
    QVERIFY(!readGtkCss(4).contains(QStringLiteral("backdrop-filter")));
    QVERIFY(!readGtkCss(3).contains(QStringLiteral("backdrop-filter")));
    QVERIFY(readGtkCss(4).contains(QStringLiteral("window.csd.dialog.message {\n  box-shadow:")));

    // Enabled with both surfaces translucent: all three selectors, GTK 4 only.
    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 45, 100, 100, 100, 100, true}));
    QVERIFY(readGtkCss(4).contains(popoverRule));
    QVERIFY(readGtkCss(4).contains(messageRule));
    QVERIFY(readGtkCss(4).contains(sheetRule));
    QVERIFY(!readGtkCss(3).contains(QStringLiteral("backdrop-filter")));
    QVERIFY(readGtkCss(4).contains(QStringLiteral("window.csd.dialog.message {\n  box-shadow:")));

    // Opaque surfaces never get the filter, even when enabled.
    QVERIFY(Darkly::applyGtkPalette(true, {100, 100, 100, 100, 100, 100, 100, 100, true}));
    QVERIFY(!readGtkCss(4).contains(QStringLiteral("backdrop-filter")));

    // Each opacity gates only its own selectors.
    QVERIFY(Darkly::applyGtkPalette(true, {100, 100, 45, 100, 100, 100, 100, 100, true}));
    QVERIFY(readGtkCss(4).contains(popoverRule));
    QVERIFY(!readGtkCss(4).contains(messageRule));
    QVERIFY(!readGtkCss(4).contains(sheetRule));

    QVERIFY(Darkly::applyGtkPalette(true, {48, 100, 100, 100, 100, 100, 100, 100, true}));
    QVERIFY(!readGtkCss(4).contains(popoverRule));
    QVERIFY(readGtkCss(4).contains(messageRule));
    QVERIFY(readGtkCss(4).contains(sheetRule));

    // Refresh reads the persisted key, toggling it with unchanged opacities.
    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 45}));
    writeDmtrc("[Style]\nGtkWindowOpacity=48\nGtkHeaderOpacity=45\nGtkPopupOpacity=45\nGtkCardOpacity=45\nPopupBackdropBlur=true\n");
    Darkly::refreshGtkPalette();
    QVERIFY(readGtkCss(4).contains(popoverRule));
    QVERIFY(readGtkCss(4).contains(messageRule));
    QVERIFY(readGtkCss(4).contains(sheetRule));

    writeDmtrc("[Style]\nGtkWindowOpacity=48\nGtkHeaderOpacity=45\nGtkPopupOpacity=45\nGtkCardOpacity=45\nPopupBackdropBlur=false\n");
    Darkly::refreshGtkPalette();
    QVERIFY(!readGtkCss(4).contains(QStringLiteral("backdrop-filter")));

    // Legacy config without the key defaults to off.
    writeDmtrc("[Style]\nGtkWindowOpacity=48\nGtkPopupOpacity=45\n");
    Darkly::refreshGtkPalette();
    QVERIFY(!readGtkCss(4).contains(QStringLiteral("backdrop-filter")));
}

void GtkCardOpacityTest::testGtk4OnlyApplyAndRefresh()
{
    removeGtkDir(3);
    seedGtkCssVersion(4, QStringLiteral("/* custom prefix */\n@import 'colors.css';\n"));

    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 0}));
    QVERIFY(readGtkCss(4).startsWith(QStringLiteral("/* custom prefix */\n@import 'colors.css';\n")));
    QVERIFY(readGtkCss(4).contains(QStringLiteral("dmt_card_bg alpha(@theme_button_background_normal_breeze, 0)")));
    QVERIFY(!QDir(m_configDir.path() + QStringLiteral("/gtk-3.0/")).exists());

    writeDmtrc("[Style]\nGtkWindowOpacity=48\nGtkHeaderOpacity=45\nGtkPopupOpacity=45\nGtkCardOpacity=25\n");
    Darkly::refreshGtkPalette();
    QVERIFY(readGtkCss(4).startsWith(QStringLiteral("/* custom prefix */\n@import 'colors.css';\n")));
    QVERIFY(readGtkCss(4).contains(QStringLiteral("dmt_card_bg alpha(@theme_button_background_normal_breeze, 0.25)")));

    // A present but non-integrated GTK 3 stylesheet is left untouched, not a failure.
    writeGtkCss(3, QStringLiteral("/* custom gtk3 */\n"));
    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 0}));
    QCOMPARE(readGtkCss(3), QStringLiteral("/* custom gtk3 */\n"));
    QVERIFY(readGtkCss(4).contains(QStringLiteral("dmt_card_bg alpha(@theme_button_background_normal_breeze, 0)")));

    QVERIFY(Darkly::applyGtkPalette(false, {48, 45, 45, 0}));
    QCOMPARE(readGtkCss(4), QStringLiteral("/* custom prefix */\n@import 'colors.css';\n"));
    QCOMPARE(readGtkCss(3), QStringLiteral("/* custom gtk3 */\n"));
}

void GtkCardOpacityTest::testGtk3OnlyApplyAndRefresh()
{
    removeGtkDir(4);
    seedGtkCssVersion(3, QStringLiteral("/* gtk3 custom */\n@import 'colors.css';\n"));

    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 0}));
    QVERIFY(readGtkCss(3).startsWith(QStringLiteral("/* gtk3 custom */\n@import 'colors.css';\n")));
    QVERIFY(readGtkCss(3).contains(QStringLiteral("dmt_card_bg alpha(@theme_button_background_normal_breeze, 0)")));
    QVERIFY(!readGtkCss(3).contains(QStringLiteral("button.text-button")));
    QVERIFY(!QDir(m_configDir.path() + QStringLiteral("/gtk-4.0/")).exists());

    writeDmtrc("[Style]\nGtkWindowOpacity=48\nGtkHeaderOpacity=45\nGtkPopupOpacity=45\nGtkCardOpacity=25\n");
    Darkly::refreshGtkPalette();
    QVERIFY(readGtkCss(3).contains(QStringLiteral("dmt_card_bg alpha(@theme_button_background_normal_breeze, 0.25)")));

    writeGtkCss(4, QStringLiteral("/* custom gtk4 */\n"));
    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 0}));
    QCOMPARE(readGtkCss(4), QStringLiteral("/* custom gtk4 */\n"));
    QVERIFY(readGtkCss(3).contains(QStringLiteral("dmt_card_bg alpha(@theme_button_background_normal_breeze, 0)")));

    QVERIFY(Darkly::applyGtkPalette(false, {48, 45, 45, 0}));
    QCOMPARE(readGtkCss(3), QStringLiteral("/* gtk3 custom */\n@import 'colors.css';\n"));
    QCOMPARE(readGtkCss(4), QStringLiteral("/* custom gtk4 */\n"));
}

void GtkCardOpacityTest::testApplyFailsWhenNoVersionEligible()
{
    removeGtkDir(3);
    removeGtkDir(4);
    QVERIFY(!Darkly::applyGtkPalette(true, {48, 45, 45, 0}));
    QVERIFY(!QDir(m_configDir.path() + QStringLiteral("/gtk-3.0/")).exists());
    QVERIFY(!QDir(m_configDir.path() + QStringLiteral("/gtk-4.0/")).exists());
    QVERIFY(Darkly::applyGtkPalette(false, {48, 45, 45, 0}));

    writeGtkCss(3, QStringLiteral("/* custom3 */\n"));
    writeGtkCss(4, QStringLiteral("/* custom4 */\n"));
    QVERIFY(!Darkly::applyGtkPalette(true, {48, 45, 45, 0}));
    QCOMPARE(readGtkCss(3), QStringLiteral("/* custom3 */\n"));
    QCOMPARE(readGtkCss(4), QStringLiteral("/* custom4 */\n"));
    QVERIFY(Darkly::applyGtkPalette(false, {48, 45, 45, 0}));
    QCOMPARE(readGtkCss(3), QStringLiteral("/* custom3 */\n"));
    QCOMPARE(readGtkCss(4), QStringLiteral("/* custom4 */\n"));
}

void GtkCardOpacityTest::testPrepareFailureBlocksOtherVersion()
{
    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 0}));
    // Unterminated managed block in GTK 3 is a real failure, not a skip.
    writeGtkCss(3, QStringLiteral("@import 'colors.css';\n/* DMT palette: begin */\nstale\n"));
    QVERIFY(!Darkly::applyGtkPalette(true, {48, 45, 45, 45}));
    QVERIFY(readGtkCss(4).contains(QStringLiteral("dmt_card_bg alpha(@theme_button_background_normal_breeze, 0)")));

    removeGtkDir(3);
    const QString gtk3 = m_configDir.path() + QStringLiteral("/gtk-3.0");
    QFile obstruction(gtk3);
    QVERIFY(obstruction.open(QIODevice::WriteOnly));
    obstruction.close();
    QVERIFY(!Darkly::applyGtkPalette(true, {48, 45, 45, 45}));
    QVERIFY(readGtkCss(4).contains(QStringLiteral("dmt_card_bg alpha(@theme_button_background_normal_breeze, 0)")));

    QVERIFY(obstruction.remove());
    seedGtkCssVersion(3, QStringLiteral("@import 'colors.css';\n"));
    const QString exportPath = gtk3 + QStringLiteral("/colors.css");
    QVERIFY(QFile::remove(exportPath));
    QVERIFY(QDir().mkdir(exportPath));
    QVERIFY(!Darkly::applyGtkPalette(true, {48, 45, 45, 45}));
    QVERIFY(readGtkCss(4).contains(QStringLiteral("dmt_card_bg alpha(@theme_button_background_normal_breeze, 0)")));
    QVERIFY(QDir().rmdir(exportPath));
}

void GtkCardOpacityTest::testDisableCleansNonIntegratedManagedBlock()
{
    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 0}));
    // GTK 3 lost its Plasma export, but DMT still owns its managed block.
    writeGtkCss(3, QStringLiteral("/* custom */\n/* DMT palette: begin */\nstale\n/* DMT palette: end */"));
    QVERIFY(Darkly::applyGtkPalette(false, {48, 45, 45, 0}));
    QCOMPARE(readGtkCss(3), QStringLiteral("/* custom */"));
    QCOMPARE(readGtkCss(4), QStringLiteral("@import 'colors.css';\n"));

    // A missing symlink target is also absent. Disabling still cleans GTK 4.
    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 0}));
    const auto gtk3Path = m_configDir.filePath(QStringLiteral("gtk-3.0/gtk.css"));
    QVERIFY(QFile::remove(gtk3Path));
    QVERIFY(QFile::link(m_configDir.filePath(QStringLiteral("missing.css")), gtk3Path));
    QVERIFY(Darkly::applyGtkPalette(false, {48, 45, 45, 0}));
    QVERIFY(QFileInfo(gtk3Path).isSymLink());
    QCOMPARE(readGtkCss(4), QStringLiteral("@import 'colors.css';\n"));
    QVERIFY(QFile::remove(gtk3Path));
}

QTEST_MAIN(GtkCardOpacityTest)
#include "gtkcardopacity_test.moc"

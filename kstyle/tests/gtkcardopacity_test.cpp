// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Regression check for GtkCardOpacity: applyGtkPalette() must generate
 * dmt_card_bg with the card alpha (and only that alpha), and
 * refreshGtkPalette() must default a pre-existing config without the
 * key to opaque. Runs entirely in a temp XDG_CONFIG_HOME.
 */

#include <QTest>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>

#include "gtkpalette.h"

class GtkCardOpacityTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_configDir;

    void seedGtkCss();
    QString readGtkCss(int version);
    void writeDmtrc(const QByteArray &body);

private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    void init();

    void testCardAlphaGenerated();
    void testLegacyConfigDefaultsToOpaque();
    void testDisableRestoresPrefix();
    void testControlAlphasOnRefresh();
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
    const QByteArray contents = "[Style]\n" + body;
    QCOMPARE(file.write(contents), contents.size());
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

void GtkCardOpacityTest::testLegacyConfigDefaultsToOpaque()
{
    QVERIFY(Darkly::applyGtkPalette(true, {48, 45, 45, 0}));
    writeDmtrc("GtkWindowOpacity=48\nGtkHeaderOpacity=45\nGtkPopupOpacity=45\n");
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
    writeDmtrc("GtkButtonOpacity=25\nGtkInputOpacity=35\nGtkTabOpacity=45\nGtkSelectionOpacity=55\n");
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

QTEST_MAIN(GtkCardOpacityTest)
#include "gtkcardopacity_test.moc"

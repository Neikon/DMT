#include <QTest>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <KConfig>
#include <KConfigGroup>

#include "plasmapanelopacity.h"

class PlasmaPanelOpacityTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_tempDir;
    QString m_dataHome;
    QString m_configHome;
    QString m_basePanel;
    QString m_basePopup;
    QString m_baseButton;
    QString m_baseLineedit;
    QString m_baseSwitch;
    QString m_baseSlider;
    QString m_baseTooltip;

    static bool writeFile(const QString &path, const QByteArray &contents)
    {
        if (!QFile::exists(path) && !QDir().mkpath(QFileInfo(path).absoluteDir().absolutePath()))
            return false;
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
    }

    static int countOccurrences(const QByteArray &haystack, const QByteArray &needle)
    {
        int count = 0;
        int offset = 0;
        while ((offset = haystack.indexOf(needle, offset)) != -1) {
            ++count;
            offset += needle.size();
        }
        return count;
    }

    static QByteArray readFile(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    }

    QString themeDir(const QString &name) const
    {
        return m_dataHome + QStringLiteral("/plasma/desktoptheme/") + name;
    }

    void setTheme(const QString &name)
    {
        KConfig config(QStringLiteral("plasmarc"), KConfig::NoGlobals);
        auto group = config.group(QStringLiteral("Theme"));
        group.writeEntry(QStringLiteral("name"), name);
        config.sync();
    }

    QString currentTheme() const
    {
        const KConfig config(QStringLiteral("plasmarc"), KConfig::NoGlobals);
        return config.group(QStringLiteral("Theme")).readEntry(QStringLiteral("name"), QString{});
    }

    void writeMetadata(const QString &name, int panel, int popup = -1, int controls = -1)
    {
        QJsonObject plugin;
        plugin.insert(QStringLiteral("Id"), name);
        plugin.insert(QStringLiteral("Name"), QStringLiteral("Test"));
        QJsonObject info;
        info.insert(QStringLiteral("KPlugin"), plugin);
        info.insert(QStringLiteral("X-DMT-Panel-Opacity"), panel);
        if (popup >= 0)
            info.insert(QStringLiteral("X-DMT-Popup-Opacity"), popup);
        if (controls >= 0)
            info.insert(QStringLiteral("X-DMT-Controls-Opacity"), controls);
        writeFile(themeDir(name) + QStringLiteral("/metadata.json"), QJsonDocument(info).toJson());
    }

    void createBaseTheme()
    {
        QByteArray popup = "<svg><mask id=\"m\"/></svg>";
        for (int i = 0; i < 9; ++i)
            popup += "<rect class=\"ColorScheme-Background\" style=\"opacity:0.92;fill:currentColor\"/>";
        m_basePanel = "<svg><path class=\"ColorScheme-Background\" style=\"opacity:0.9;fill:currentColor\"/></svg>";
        m_basePopup = popup;
        m_baseButton = "<svg>";
        for (int i = 0; i < 9; ++i)
            m_baseButton += "<rect class=\"ColorScheme-ButtonBackground\" style=\"opacity:0.94;fill:currentColor\"/>";
        m_baseButton += "</svg>";
        m_baseLineedit = "<svg>";
        for (int i = 0; i < 9; ++i)
            m_baseLineedit += "<rect class=\"ColorScheme-ViewBackground\" style=\"opacity:0.92;fill:currentColor\"/>";
        m_baseLineedit += "</svg>";
        m_baseSwitch = "<svg>";
        for (int i = 0; i < 5; ++i)
            m_baseSwitch += "<rect class=\"ColorScheme-ViewBackground\" style=\"opacity:1;fill:currentColor;fill-opacity:1;stroke-width:1.5\"/>";
        for (int i = 0; i < 3; ++i)
            m_baseSwitch += "<rect class=\"ColorScheme-ViewBackground\" style=\"fill:currentColor;fill-opacity:1;stroke-width:1.5\"/>";
        for (int i = 0; i < 2; ++i)
            m_baseSwitch += "<rect class=\"ColorScheme-Highlight\" style=\"opacity:1;fill:currentColor;fill-opacity:1;stroke-width:1.5\"/>";
        m_baseSwitch += "<rect class=\"ColorScheme-Highlight\" style=\"fill:currentColor;fill-opacity:1;stroke-width:1.5\"/>";
        m_baseSwitch += "<circle class=\"ColorScheme-ButtonBackground\" style=\"fill:currentColor;fill-opacity:1;stroke:currentColor;stroke-opacity:0.50\"/>";
        m_baseSwitch += "</svg>";
        m_baseSlider = "<svg>";
        for (int i = 0; i < 2; ++i)
            m_baseSlider += "<rect class=\"ColorScheme-ButtonBackground\" style=\"fill:currentColor;fill-opacity:1;stroke-width:0.999996\"/>";
        for (int i = 0; i < 2; ++i)
            m_baseSlider += "<rect class=\"ColorScheme-Highlight\" style=\"opacity:1;fill:currentColor;fill-opacity:1;stroke-width:0.999996\"/>";
        for (int i = 0; i < 2; ++i)
            m_baseSlider += "<circle class=\"ColorScheme-ButtonBackground\" style=\"opacity:1;fill:currentColor;fill-opacity:1;stroke:currentColor;stroke-opacity:0.50\"/>";
        for (int i = 0; i < 2; ++i)
            m_baseSlider += "<circle class=\"ColorScheme-ButtonHover\" style=\"opacity:1;fill:currentColor;fill-opacity:1;stroke:currentColor;stroke-opacity:0.50\"/>";
        // Inactive groove-center rail, then the highlighted center (its
        // opacity:1 prefix keeps it out of the inactive-rail needle).
        m_baseSlider += "<rect style=\"fill:#666666;fill-opacity:1;stroke-width:0.999997\"/>";
        m_baseSlider += "<rect style=\"opacity:1;fill:#666666;fill-opacity:1;stroke-width:0.999997\"/>";
        m_baseSlider += "</svg>";
        m_baseTooltip = "<svg><mask id=\"tooltip-mask\"/><rect class=\"ColorScheme-Text\" style=\"fill:currentColor\"/>";
        for (int i = 0; i < 9; ++i)
            m_baseTooltip += "<rect class=\"ColorScheme-TooltipBackground\" style=\"opacity:0.94;fill:currentColor\"/>";
        m_baseTooltip += "</svg>";
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/widgets/panel-background.svg"), m_basePanel.toLocal8Bit());
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/dialogs/background.svg"), m_basePopup.toLocal8Bit());
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/widgets/button.svg"), m_baseButton.toLocal8Bit());
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/widgets/lineedit.svg"), m_baseLineedit.toLocal8Bit());
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/widgets/switch.svg"), m_baseSwitch.toLocal8Bit());
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/widgets/slider.svg"), m_baseSlider.toLocal8Bit());
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/widgets/tooltip.svg"), m_baseTooltip.toLocal8Bit());
        writeMetadata(QStringLiteral("dmt"), 90, 100);
    }

    void resetFixture()
    {
        const QDir root(themeDir(QString{}).chopped(1));
        for (const auto &name : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (name != QStringLiteral("dmt"))
                QDir(root.filePath(name)).removeRecursively();
        }
        setTheme(QStringLiteral("dmt"));
        QVERIFY(currentTheme() == QStringLiteral("dmt"));
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_tempDir.isValid());
        m_dataHome = m_tempDir.filePath(QStringLiteral("data"));
        m_configHome = m_tempDir.filePath(QStringLiteral("config"));
        // KConfig and QLockFile do not create the XDG config directory;
        // without it the first setTheme/apply silently fails.
        QVERIFY(QDir().mkpath(m_dataHome));
        QVERIFY(QDir().mkpath(m_configHome));
        qputenv("XDG_DATA_HOME", m_dataHome.toLocal8Bit());
        qputenv("XDG_CONFIG_HOME", m_configHome.toLocal8Bit());
        createBaseTheme();
        setTheme(QStringLiteral("dmt"));
        QVERIFY(currentTheme() == QStringLiteral("dmt"));
    }

    void init()
    {
        resetFixture();
    }

    void testDefaultsRestoreBase()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt"));
        QVERIFY(!QFile::exists(themeDir(QStringLiteral("dmt-panel-v11-90-100-100"))));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{}}));
    }

    void testPopupOnlyScalesNineFills()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({90, 45}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v11-90-45-100"));
        const auto popup = readFile(themeDir(QStringLiteral("dmt-panel-v11-90-45-100")) + QStringLiteral("/dialogs/background.svg"));
        QCOMPARE(countOccurrences(popup, "opacity:0.414;fill:currentColor"), 9);
        QCOMPARE(countOccurrences(popup, "opacity:0.92;fill:currentColor"), 0);
        QVERIFY(popup.contains("<mask id=\"m\"/>"));
        // Panel default: asset stays byte-identical to the base theme.
        QCOMPARE(readFile(themeDir(QStringLiteral("dmt-panel-v11-90-45-100")) + QStringLiteral("/widgets/panel-background.svg")), m_basePanel.toLocal8Bit());
    }

    void testTooltipSharesPopupWithMinimum()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({90, 45}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v11-90-45-100"));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{90, 45}}));
        const auto tooltip = readFile(themeDir(QStringLiteral("dmt-panel-v11-90-45-100")) + QStringLiteral("/widgets/tooltip.svg"));
        QCOMPARE(countOccurrences(tooltip, "opacity:0.423;fill:currentColor"), 9);
        QCOMPARE(countOccurrences(tooltip, "opacity:0.94;fill:currentColor"), 0);
        QVERIFY(tooltip.contains("<mask id=\"tooltip-mask\"/>"));
        QVERIFY(tooltip.contains("class=\"ColorScheme-Text\""));
    }

    void testTooltipMinimumFloor()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({90, 10}));
        const auto tooltip = readFile(themeDir(QStringLiteral("dmt-panel-v11-90-10-100")) + QStringLiteral("/widgets/tooltip.svg"));
        // Popup scales freely; the tooltip keeps its 45% minimum tint.
        QCOMPARE(countOccurrences(tooltip, "opacity:0.423;fill:currentColor"), 9);
        const auto popup = readFile(themeDir(QStringLiteral("dmt-panel-v11-90-10-100")) + QStringLiteral("/dialogs/background.svg"));
        QCOMPARE(countOccurrences(popup, "opacity:0.092;fill:currentColor"), 9);
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({90, 80}));
        const auto scaled = readFile(themeDir(QStringLiteral("dmt-panel-v11-90-80-100")) + QStringLiteral("/widgets/tooltip.svg"));
        QCOMPARE(countOccurrences(scaled, "opacity:0.752;fill:currentColor"), 9);
    }

    void testTooltipDefaultUnchanged()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 100}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v11-40-100-100"));
        QCOMPARE(readFile(themeDir(QStringLiteral("dmt-panel-v11-40-100-100")) + QStringLiteral("/widgets/tooltip.svg")), m_baseTooltip.toLocal8Bit());
    }

    void testPanelOnlyKeepsPopupByteIdentical()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 100}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v11-40-100-100"));
        const auto panel = readFile(themeDir(QStringLiteral("dmt-panel-v11-40-100-100")) + QStringLiteral("/widgets/panel-background.svg"));
        QCOMPARE(countOccurrences(panel, "opacity:0.4;fill:currentColor"), 1);
        QCOMPARE(readFile(themeDir(QStringLiteral("dmt-panel-v11-40-100-100")) + QStringLiteral("/dialogs/background.svg")), m_basePopup.toLocal8Bit());
    }

    void testIndependentAndInvalid()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{40, 45}}));
        QVERIFY(!Darkly::applyPlasmaBackgroundOpacities({101, 45}));
        QVERIFY(!Darkly::applyPlasmaBackgroundOpacities({40, -1}));
        QVERIFY(!Darkly::applyPlasmaBackgroundOpacities({40, 45, 101}));
        QVERIFY(!Darkly::applyPlasmaBackgroundOpacities({40, 45, -1}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v11-40-45-100"));
    }

    void testLegacyRecognition()
    {
        writeMetadata(QStringLiteral("dmt-panel-v9-40-45-44"), 40, 45, 44);
        setTheme(QStringLiteral("dmt-panel-v9-40-45-44"));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{40, 45, 44}}));

        writeMetadata(QStringLiteral("dmt-panel-v10-40-45"), 40, 45);
        setTheme(QStringLiteral("dmt-panel-v10-40-45"));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{40, 45, 100}}));

        writeMetadata(QStringLiteral("dmt-panel-v7-30-60"), 30, 60);
        setTheme(QStringLiteral("dmt-panel-v7-30-60"));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{30, 60}}));

        writeMetadata(QStringLiteral("dmt-panel-v6-40"), 40);
        setTheme(QStringLiteral("dmt-panel-v6-40"));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{40, 100}}));

        writeMetadata(QStringLiteral("dmt-panel-v9-10-20-30"), 10, 21, 30);
        setTheme(QStringLiteral("dmt-panel-v9-10-20-30"));
        QVERIFY(!Darkly::plasmaBackgroundOpacities().has_value());

        setTheme(QStringLiteral("some-user-theme"));
        QVERIFY(!Darkly::plasmaBackgroundOpacities().has_value());
    }

    void testLegacyMigrationPreservesDirectory()
    {
        writeMetadata(QStringLiteral("dmt-panel-v9-40-45-44"), 40, 45, 44);
        setTheme(QStringLiteral("dmt-panel-v9-40-45-44"));
        // Changing a value preserves the experimental controls value.
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 50, 44}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v11-40-50-44"));
        QVERIFY(QFile::exists(themeDir(QStringLiteral("dmt-panel-v9-40-45-44")) + QStringLiteral("/metadata.json")));

        // Palette refresh leaves experimental variants untouched.
        setTheme(QStringLiteral("dmt-panel-v9-40-45-44"));
        Darkly::refreshPlasmaPanelStyle();
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v9-40-45-44"));
    }

    void testV10MigrationPrunesOnlyGenerated()
    {
        writeMetadata(QStringLiteral("dmt-panel-v10-40-45"), 40, 45);
        setTheme(QStringLiteral("dmt-panel-v10-40-45"));
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v11-40-45-100"));
        QVERIFY(!QFile::exists(themeDir(QStringLiteral("dmt-panel-v10-40-45"))));

        // A v10 directory whose metadata disagrees with its name is not
        // provably generated and must survive an apply from the base theme.
        writeMetadata(QStringLiteral("dmt-panel-v10-10-20"), 10, 21);
        setTheme(QStringLiteral("dmt"));
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        QVERIFY(QFile::exists(themeDir(QStringLiteral("dmt-panel-v10-10-20")) + QStringLiteral("/metadata.json")));
    }

    void testControlsOnlyScalesBackgrounds()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({90, 100, 45}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v11-90-100-45"));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{90, 100, 45}}));
        // Panel and popup defaults: assets stay byte-identical.
        QCOMPARE(readFile(themeDir(QStringLiteral("dmt-panel-v11-90-100-45")) + QStringLiteral("/widgets/panel-background.svg")), m_basePanel.toLocal8Bit());
        QCOMPARE(readFile(themeDir(QStringLiteral("dmt-panel-v11-90-100-45")) + QStringLiteral("/dialogs/background.svg")), m_basePopup.toLocal8Bit());
        const auto button = readFile(themeDir(QStringLiteral("dmt-panel-v11-90-100-45")) + QStringLiteral("/widgets/button.svg"));
        QCOMPARE(countOccurrences(button, "opacity:0.423;fill:currentColor"), 9);
        QCOMPARE(countOccurrences(button, "opacity:0.94;fill:currentColor"), 0);
        const auto lineedit = readFile(themeDir(QStringLiteral("dmt-panel-v11-90-100-45")) + QStringLiteral("/widgets/lineedit.svg"));
        QCOMPARE(countOccurrences(lineedit, "opacity:0.414;fill:currentColor"), 9);
        const auto switchSvg = readFile(themeDir(QStringLiteral("dmt-panel-v11-90-100-45")) + QStringLiteral("/widgets/switch.svg"));
        // Only the inactive ViewBackground track fades; active Highlight and
        // the handle keep their original fill-opacity.
        QCOMPARE(countOccurrences(switchSvg, "fill-opacity:0.45;"), 8);
        QCOMPARE(countOccurrences(switchSvg, "fill-opacity:1;"), 4);
        const auto slider = readFile(themeDir(QStringLiteral("dmt-panel-v11-90-100-45")) + QStringLiteral("/widgets/slider.svg"));
        // Only the groove ends and the inactive rail center fade; Highlight,
        // thumb, hover and the highlighted rail center stay.
        QCOMPARE(countOccurrences(slider, "fill-opacity:0.45;"), 3);
        QCOMPARE(countOccurrences(slider, "fill-opacity:1;"), 7);
    }

    void testControlsZeroKeepsStateIndicators()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({90, 100, 0}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v11-90-100-0"));
        const auto button = readFile(themeDir(QStringLiteral("dmt-panel-v11-90-100-0")) + QStringLiteral("/widgets/button.svg"));
        QCOMPARE(countOccurrences(button, "opacity:0;fill:currentColor"), 9);
        const auto switchSvg = readFile(themeDir(QStringLiteral("dmt-panel-v11-90-100-0")) + QStringLiteral("/widgets/switch.svg"));
        QCOMPARE(countOccurrences(switchSvg, "fill-opacity:0;"), 8);
        QCOMPARE(countOccurrences(switchSvg, "fill-opacity:1;"), 4);
        const auto slider = readFile(themeDir(QStringLiteral("dmt-panel-v11-90-100-0")) + QStringLiteral("/widgets/slider.svg"));
        QCOMPARE(countOccurrences(slider, "fill-opacity:0;"), 3);
        QCOMPARE(countOccurrences(slider, "fill-opacity:1;"), 7);
    }

    void testControlsDefaultLeavesAssetsUnchanged()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 100}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v11-40-100-100"));
        QCOMPARE(readFile(themeDir(QStringLiteral("dmt-panel-v11-40-100-100")) + QStringLiteral("/widgets/button.svg")), m_baseButton.toLocal8Bit());
        QCOMPARE(readFile(themeDir(QStringLiteral("dmt-panel-v11-40-100-100")) + QStringLiteral("/widgets/lineedit.svg")), m_baseLineedit.toLocal8Bit());
        QCOMPARE(readFile(themeDir(QStringLiteral("dmt-panel-v11-40-100-100")) + QStringLiteral("/widgets/switch.svg")), m_baseSwitch.toLocal8Bit());
        QCOMPARE(readFile(themeDir(QStringLiteral("dmt-panel-v11-40-100-100")) + QStringLiteral("/widgets/slider.svg")), m_baseSlider.toLocal8Bit());
    }

    void testRefreshCurrentVariant()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        Darkly::refreshPlasmaPanelStyle();
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v11-40-45-100"));
        setTheme(QStringLiteral("dmt"));
        Darkly::refreshPlasmaPanelStyle();
        QCOMPARE(currentTheme(), QStringLiteral("dmt"));
    }

    void testRefreshMigratesV10()
    {
        writeMetadata(QStringLiteral("dmt-panel-v10-40-45"), 40, 45);
        setTheme(QStringLiteral("dmt-panel-v10-40-45"));
        Darkly::refreshPlasmaPanelStyle();
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v11-40-45-100"));
        QVERIFY(!QFile::exists(themeDir(QStringLiteral("dmt-panel-v10-40-45"))));
    }
};

QTEST_MAIN(PlasmaPanelOpacityTest)
#include "plasmapanelopacity_test.moc"

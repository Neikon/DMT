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
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/widgets/panel-background.svg"), m_basePanel.toLocal8Bit());
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/dialogs/background.svg"), m_basePopup.toLocal8Bit());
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
        QVERIFY(!QFile::exists(themeDir(QStringLiteral("dmt-panel-v10-90-100"))));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{}}));
    }

    void testPopupOnlyScalesNineFills()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({90, 45}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v10-90-45"));
        const auto popup = readFile(themeDir(QStringLiteral("dmt-panel-v10-90-45")) + QStringLiteral("/dialogs/background.svg"));
        QCOMPARE(countOccurrences(popup, "opacity:0.414;fill:currentColor"), 9);
        QCOMPARE(countOccurrences(popup, "opacity:0.92;fill:currentColor"), 0);
        QVERIFY(popup.contains("<mask id=\"m\"/>"));
        // Panel default: asset stays byte-identical to the base theme.
        QCOMPARE(readFile(themeDir(QStringLiteral("dmt-panel-v10-90-45")) + QStringLiteral("/widgets/panel-background.svg")), m_basePanel.toLocal8Bit());
    }

    void testPanelOnlyKeepsPopupByteIdentical()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 100}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v10-40-100"));
        const auto panel = readFile(themeDir(QStringLiteral("dmt-panel-v10-40-100")) + QStringLiteral("/widgets/panel-background.svg"));
        QCOMPARE(countOccurrences(panel, "opacity:0.4;fill:currentColor"), 1);
        QCOMPARE(readFile(themeDir(QStringLiteral("dmt-panel-v10-40-100")) + QStringLiteral("/dialogs/background.svg")), m_basePopup.toLocal8Bit());
    }

    void testIndependentAndInvalid()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{40, 45}}));
        QVERIFY(!Darkly::applyPlasmaBackgroundOpacities({101, 45}));
        QVERIFY(!Darkly::applyPlasmaBackgroundOpacities({40, -1}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v10-40-45"));
    }

    void testLegacyRecognition()
    {
        writeMetadata(QStringLiteral("dmt-panel-v9-40-45-44"), 40, 45, 44);
        setTheme(QStringLiteral("dmt-panel-v9-40-45-44"));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{40, 45}}));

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
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v10-40-45"));
        QVERIFY(QFile::exists(themeDir(QStringLiteral("dmt-panel-v9-40-45-44")) + QStringLiteral("/metadata.json")));

        // Palette refresh leaves legacy variants untouched.
        setTheme(QStringLiteral("dmt-panel-v9-40-45-44"));
        Darkly::refreshPlasmaPanelStyle();
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v9-40-45-44"));
    }

    void testRefreshCurrentVariant()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        Darkly::refreshPlasmaPanelStyle();
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v10-40-45"));
        setTheme(QStringLiteral("dmt"));
        Darkly::refreshPlasmaPanelStyle();
        QCOMPARE(currentTheme(), QStringLiteral("dmt"));
    }
};

QTEST_MAIN(PlasmaPanelOpacityTest)
#include "plasmapanelopacity_test.moc"

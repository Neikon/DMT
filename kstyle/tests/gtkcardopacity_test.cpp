/*
 * Unit tests for GtkCardOpacity configuration
 *
 * Tests the setting that controls opacity of GTK4/libadwaita
 * cards and grouped rows (the card_bg_color surface).
 */

#include <QTest>
#include <QTemporaryDir>
#include <QStandardPaths>

#include "darklystyleconfigdata.h"

class GtkCardOpacityTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;

private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    void init();

    void testDefaultValue();
    void testSetAndGetValue();
    void testBoundaryValues();
    void testPersistence();
    void testIndependentFromOtherGtkOpacities();
};

void GtkCardOpacityTest::initTestCase()
{
    QVERIFY(m_tempDir.isValid());
    QStandardPaths::setTestModeEnabled(true);
}

void GtkCardOpacityTest::cleanupTestCase()
{
    QStandardPaths::setTestModeEnabled(false);
}

void GtkCardOpacityTest::init()
{
    Darkly::StyleConfigData::self()->setDefaults();
}

void GtkCardOpacityTest::testDefaultValue()
{
    QCOMPARE(Darkly::StyleConfigData::gtkCardOpacity(), 100);
}

void GtkCardOpacityTest::testSetAndGetValue()
{
    Darkly::StyleConfigData::setGtkCardOpacity(50);
    QCOMPARE(Darkly::StyleConfigData::gtkCardOpacity(), 50);

    Darkly::StyleConfigData::setGtkCardOpacity(0);
    QCOMPARE(Darkly::StyleConfigData::gtkCardOpacity(), 0);

    Darkly::StyleConfigData::setGtkCardOpacity(75);
    QCOMPARE(Darkly::StyleConfigData::gtkCardOpacity(), 75);

    Darkly::StyleConfigData::setGtkCardOpacity(100);
    QCOMPARE(Darkly::StyleConfigData::gtkCardOpacity(), 100);
}

void GtkCardOpacityTest::testBoundaryValues()
{
    Darkly::StyleConfigData::setGtkCardOpacity(0);
    QCOMPARE(Darkly::StyleConfigData::gtkCardOpacity(), 0);

    Darkly::StyleConfigData::setGtkCardOpacity(100);
    QCOMPARE(Darkly::StyleConfigData::gtkCardOpacity(), 100);

    Darkly::StyleConfigData::setGtkCardOpacity(1);
    QCOMPARE(Darkly::StyleConfigData::gtkCardOpacity(), 1);

    Darkly::StyleConfigData::setGtkCardOpacity(99);
    QCOMPARE(Darkly::StyleConfigData::gtkCardOpacity(), 99);
}

void GtkCardOpacityTest::testPersistence()
{
    Darkly::StyleConfigData::setGtkCardOpacity(42);
    QCOMPARE(Darkly::StyleConfigData::gtkCardOpacity(), 42);

    Darkly::StyleConfigData::self()->save();

    Darkly::StyleConfigData::self()->setDefaults();
    QCOMPARE(Darkly::StyleConfigData::gtkCardOpacity(), 100);

    Darkly::StyleConfigData::self()->load();
    QCOMPARE(Darkly::StyleConfigData::gtkCardOpacity(), 42);
}

void GtkCardOpacityTest::testIndependentFromOtherGtkOpacities()
{
    Darkly::StyleConfigData::setGtkCardOpacity(30);
    Darkly::StyleConfigData::setGtkWindowOpacity(70);
    Darkly::StyleConfigData::setGtkHeaderOpacity(80);
    Darkly::StyleConfigData::setGtkPopupOpacity(90);

    QCOMPARE(Darkly::StyleConfigData::gtkCardOpacity(), 30);
    QCOMPARE(Darkly::StyleConfigData::gtkWindowOpacity(), 70);
    QCOMPARE(Darkly::StyleConfigData::gtkHeaderOpacity(), 80);
    QCOMPARE(Darkly::StyleConfigData::gtkPopupOpacity(), 90);

    Darkly::StyleConfigData::setGtkCardOpacity(50);
    QCOMPARE(Darkly::StyleConfigData::gtkCardOpacity(), 50);
    QCOMPARE(Darkly::StyleConfigData::gtkWindowOpacity(), 70);
    QCOMPARE(Darkly::StyleConfigData::gtkHeaderOpacity(), 80);
    QCOMPARE(Darkly::StyleConfigData::gtkPopupOpacity(), 90);
}

QTEST_MAIN(GtkCardOpacityTest)
#include "gtkcardopacity_test.moc"

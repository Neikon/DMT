/*
 * Unit tests for QtWindowOpacity configuration
 *
 * The internal dmtrc setting controls translucency of main Qt::Window
 * windows painted by DMT. Default is 100 (fully opaque).
 */

#include <QTest>
#include <QTemporaryDir>
#include <QStandardPaths>

#include "darklystyleconfigdata.h"

class QtWindowOpacityTest : public QObject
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
    void testIndependentFromOtherOpacities();
};

void QtWindowOpacityTest::initTestCase()
{
    QVERIFY(m_tempDir.isValid());
    QStandardPaths::setTestModeEnabled(true);
}

void QtWindowOpacityTest::cleanupTestCase()
{
    QStandardPaths::setTestModeEnabled(false);
}

void QtWindowOpacityTest::init()
{
    Darkly::StyleConfigData::self()->setDefaults();
}

void QtWindowOpacityTest::testDefaultValue()
{
    QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), 100);
}

void QtWindowOpacityTest::testSetAndGetValue()
{
    Darkly::StyleConfigData::setQtWindowOpacity(55);
    QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), 55);

    Darkly::StyleConfigData::setQtWindowOpacity(100);
    QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), 100);
}

void QtWindowOpacityTest::testBoundaryValues()
{
    Darkly::StyleConfigData::setQtWindowOpacity(0);
    QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), 0);

    Darkly::StyleConfigData::setQtWindowOpacity(1);
    QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), 1);

    Darkly::StyleConfigData::setQtWindowOpacity(99);
    QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), 99);
}

void QtWindowOpacityTest::testPersistence()
{
    Darkly::StyleConfigData::setQtWindowOpacity(55);
    Darkly::StyleConfigData::self()->save();

    Darkly::StyleConfigData::self()->setDefaults();
    QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), 100);

    Darkly::StyleConfigData::self()->load();
    QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), 55);
}

void QtWindowOpacityTest::testIndependentFromOtherOpacities()
{
    Darkly::StyleConfigData::setQtWindowOpacity(55);
    Darkly::StyleConfigData::setMenuOpacity(90);
    Darkly::StyleConfigData::setDolphinViewOpacity(30);

    QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), 55);
    QCOMPARE(Darkly::StyleConfigData::menuOpacity(), 90);
    QCOMPARE(Darkly::StyleConfigData::dolphinViewOpacity(), 30);

    Darkly::StyleConfigData::setMenuOpacity(80);
    QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), 55);
}

QTEST_MAIN(QtWindowOpacityTest)
#include "qtwindowopacity_test.moc"

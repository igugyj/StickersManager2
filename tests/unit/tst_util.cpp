#include <QtTest>

#include "convertcodetostring.hpp"
#include "updatechecker.h"

class TestUtil : public QObject
{
    Q_OBJECT

private slots:
    void compareVersionsIsNumeric();
    void compareVersionsIgnoresPrefixAndTrailingZeros();
    void compareVersionsGarbageIsZero();

    void shortcutCompareIgnoresCaseSpacesAndOrder();
    void shortcutCompareDistinguishesKeySets();

    void keyCodeToStringSamples();
    void modifierStringOrder();
};

void TestUtil::compareVersionsIsNumeric()
{
    // 数字比较，不是字典序：2.10 > 2.9
    QCOMPARE(UpdateChecker::compareVersions("v2.10.0", "v2.9.9"), 1);
    QCOMPARE(UpdateChecker::compareVersions("v2.9.9", "v2.10.0"), -1);
    QCOMPARE(UpdateChecker::compareVersions("v2.10.1", "v2.10.1"), 0);
}

void TestUtil::compareVersionsIgnoresPrefixAndTrailingZeros()
{
    QCOMPARE(UpdateChecker::compareVersions("v3.0", "v3.0.0"), 0);
    QCOMPARE(UpdateChecker::compareVersions("2.10.1", "v2.10.1"), 0);
    QCOMPARE(UpdateChecker::compareVersions("v2.10.1", "v2.11.0"), -1);
}

void TestUtil::compareVersionsGarbageIsZero()
{
    QCOMPARE(UpdateChecker::compareVersions("abc", "v0.0.0"), 0);
    QCOMPARE(UpdateChecker::compareVersions(QString(), "v0.0.0"), 0);
}

void TestUtil::shortcutCompareIgnoresCaseSpacesAndOrder()
{
    QVERIFY(ShortcutCompare::compareShortcutKeys("shift + ctrl + e", "Ctrl+Shift+E"));
    QVERIFY(ShortcutCompare::compareShortcutKeys("Ctrl+Shift+E", "Shift+Ctrl+E"));
    QVERIFY(ShortcutCompare::compareShortcutKeys(QString(), QString()));
}

void TestUtil::shortcutCompareDistinguishesKeySets()
{
    QVERIFY(!ShortcutCompare::compareShortcutKeys("Ctrl+Shift+E", "Ctrl+Shift+D"));
    QVERIFY(!ShortcutCompare::compareShortcutKeys("Ctrl+E", "Ctrl+Shift+E"));
    QVERIFY(!ShortcutCompare::compareShortcutKeys("Ctrl+Shift+E", QString()));
}

void TestUtil::keyCodeToStringSamples()
{
    QCOMPARE(keyCodeToKeyString(65), QString("A"));
    QCOMPARE(keyCodeToKeyString(27), QString("Escape"));
    QCOMPARE(keyCodeToKeyString(112), QString("F1"));
    QCOMPARE(keyCodeToKeyString(0), QString()); // 未知键 → 空串
}

void TestUtil::modifierStringOrder()
{
    QCOMPARE(modifiersToString(ControlModifier), QString("Ctrl"));
    QCOMPARE(modifiersToString(ShiftModifier | ControlModifier), QString("Shift+Ctrl"));
    QCOMPARE(modifiersToString(ShiftModifier | ControlModifier | AltModifier | MetaModifier),
             QString("Shift+Ctrl+Alt+Meta"));
    QCOMPARE(modifiersToString(NoModifier), QString());
}

QTEST_GUILESS_MAIN(TestUtil)
#include "tst_util.moc"

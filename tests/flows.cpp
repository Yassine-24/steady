#include "controller.h"
#include "rendering.h"
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QQuickItem>
#include <QtTest>
class Flows : public QObject {
    Q_OBJECT
    QTemporaryDir dir;
    QString path = dir.filePath("profiles.json");
    QQuickWindow *window = nullptr;
    QQuickItem *find(QString name, QQuickItem *start = nullptr) {
        auto item = start ? start : window->contentItem();
        if (!item->isVisible())
            return nullptr;
        if (item->objectName() == name || item->property("text").toString() == name)
            return item;
        for (auto c : item->childItems())
            if (auto found = find(name, c))
                return found;
        return nullptr;
    }
    QPoint pos(QQuickItem *item, double x = .5, double y = .5) {
        return item->mapToScene({item->width() * x, item->height() * y}).toPoint();
    }
    void click(QString name) {
        QTest::qWait(70);
        auto item = find(name);
        QVERIFY2(item, qPrintable(name));
        auto pt = pos(item);
        QVERIFY2(window->geometry().size().width() > pt.x() && pt.y() < window->height(),
                 qPrintable(name));
        QTest::mouseClick(window, Qt::LeftButton, {}, pt);
        QTest::qWait(70);
    }
    void targets(int n) {
        auto field = find("arena");
        QVERIFY(field);
        // The stage changes immediately. Qt Quick lays out the newly visible
        // field on the next frame. Do not aim using the previous stage’s size.
        QTRY_VERIFY_WITH_TIMEOUT(field->width() > 400 && field->height() > 200, 2000);
        QTest::qWait(80);
        for (int i = 0; i < n; i++) {
            const auto value = field->property("goal");
            const auto goal = value.canConvert<QJSValue>()
                                  ? value.value<QJSValue>().toVariant().toList()
                                  : value.toList();
            QVERIFY(goal.size() == 3);
            auto pt = pos(field, goal[0].toDouble(), goal[1].toDouble());
            QTest::mouseMove(window, pt);
            QTest::qWait(180);
            if (std::hypot(field->property("px").toDouble() - field->width() * goal[0].toDouble(),
                           field->property("py").toDouble() -
                               field->height() * goal[1].toDouble()) > 16)
                qWarning() << "Target" << i << "cursor at" << field->property("px")
                           << field->property("py") << "expected" << pt << "field" << field->size();
            QTest::mouseClick(window, Qt::LeftButton, {}, pt);
            if (i < n - 1)
                QCOMPARE(field->property("hits").toInt(), i + 1);
        }
    }
  private slots:
    void persistence() {
        QVERIFY(dir.isValid());
        {
            Controller c(true, path);
            c.set("strength", 44);
            c.duplicate("Desk");
            c.set("strength", 76);
            c.set("precision", true);
            c.saveTrial({{"title", "Data"}});
        }
        {
            Controller c(true, path);
            QCOMPARE(c.profile(), "Desk");
            QCOMPARE(c.history().size(), 1);
            QCOMPARE(c.cfg()["strength"].toInt(), 76);
            QVERIFY(c.cfg()["precision"].toBool());
            c.choose("Everyday");
            QCOMPARE(c.cfg()["strength"].toInt(), 44);
            c.choose("Desk");
            c.removeProfile();
            QCOMPARE(c.profiles().size(), 1);
            c.reset();
            QCOMPARE(c.cfg(), Controller::defaults());
        }
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("bad");
        f.close();
        Controller c(true, path);
        QCOMPARE(c.cfg(), Controller::defaults());
        QCOMPARE(c.state(), 0);
    }
    void exercises() {
        Controller c(true, path);
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("bridge", &c);
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(150);
        click("Precision mode");
        QVERIFY(c.cfg()["precision"].toBool());
        click("Precision mode");
        click("Double-click protection");
        QVERIFY(c.cfg()["repeats"].toBool());
        click("Calibrate");
        auto cal = find("calibration");
        QVERIFY(cal);
        click("Start quick");
        click("Skip hold");
        auto keyboardArea = find("arena");
        QVERIFY(keyboardArea);
        QTRY_VERIFY(keyboardArea->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Left);
        QVERIFY(keyboardArea->property("keyboard").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_COMPARE(cal->property("stage").toInt(), 0);
        QVERIFY(!keyboardArea->property("ready").toBool());
        QVERIFY(!keyboardArea->property("keyboard").toBool());
        QVERIFY(c.history().isEmpty());
        click("Start quick");
        QCOMPARE(cal->property("stage").toInt(), 1);
        auto field = find("field");
        QVERIFY(field);
        QTest::mouseMove(window, pos(field));
        QTest::mouseClick(window, Qt::LeftButton, {}, pos(field));
        QTRY_COMPARE_WITH_TIMEOUT(cal->property("stage").toInt(), 2, 11500);
        targets(6);
        QCOMPARE(cal->property("stage").toInt(), 6);
        targets(6);
        QCOMPARE(cal->property("stage").toInt(), 7);
        targets(6);
        QCOMPARE(cal->property("stage").toInt(), 8);
        click("Save B");
        QCOMPARE(c.history().size(), 1);
        QCOMPARE(c.cfg()["strength"].toInt(), 10);
        click("Calibration");
        cal = find("calibration");
        QVERIFY(cal);
        click("Start full");
        field = find("field");
        QVERIFY(field);
        QTest::mouseMove(window, pos(field));
        QTest::mouseClick(window, Qt::LeftButton, {}, pos(field));
        QTRY_COMPARE_WITH_TIMEOUT(cal->property("stage").toInt(), 2, 11500);
        targets(6);
        QCOMPARE(cal->property("stage").toInt(), 3);
        QTest::qWait(120);
        for (int i = 0; i < 3; i++) {
            double x = i == 1 ? .5 : .18, y = i == 0 ? .5 : .15;
            QTest::mouseClick(window, Qt::LeftButton, {}, pos(field, x, y));
            QTest::mouseMove(window, pos(field));
            QTest::mouseClick(window, Qt::LeftButton, {}, pos(field, 1 - x, 1 - y));
        }
        QCOMPARE(cal->property("stage").toInt(), 4);
        for (int i = 0; i < 3; i++)
            QTest::mouseClick(window, Qt::LeftButton, {}, pos(field), 60);
        QTest::mouseDClick(window, Qt::LeftButton, {}, pos(field));
        QCOMPARE(cal->property("stage").toInt(), 5);
        QTest::qWait(100);
        for (int i = 0; i < 2; i++) {
            QTest::mousePress(window, Qt::LeftButton, {}, pos(field, .2));
            for (int j = 0; j <= 30; j++)
                QTest::mouseMove(window, pos(field, .2 + .02 * j), 4);
            QTest::mouseRelease(window, Qt::LeftButton, {}, pos(field, .80));
        }
        QCOMPARE(cal->property("stage").toInt(), 6);
        QTest::qWait(100);
        targets(6);
        targets(6);
        QCOMPARE(cal->property("stage").toInt(), 8);
        click("Save A");
        QCOMPARE(c.history().size(), 2);
        click("Steady Lab");
        click("Tuned notch");
        click("Try targets");
        targets(8);
        QCOMPARE(c.history().size(), 3);
        QVERIFY(!window->property("session").toBool());
    }
};
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    configureRendering();
    QQuickStyle::setStyle("Basic");
    Flows tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "flows.moc"

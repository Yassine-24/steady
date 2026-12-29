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
        QTest::mouseClick(window, Qt::LeftButton, {}, pos(field, .2));
        QCOMPARE(cal->property("failed").toInt(), 1);
        QCOMPARE(cal->property("drops").toInt(), 0);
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
        QVERIFY(c.history().first().toMap()["note"].toString().contains("1 missed drop"));
        click("Steady Lab");
        click("Tuned notch");
        click("Add simulated shake to the dot");
        click("Try targets");
        QVERIFY(find("arena"));
        QCOMPARE(find("arena")->property("amplitude").toInt(), 5);
        targets(8);
        QCOMPARE(c.history().size(), 3);
        QVERIFY(c.history().first().toMap()["note"].toString().contains("simulated movement"));
        QVERIFY(!window->property("session").toBool());
    }
    void calibratedNotch() {
        const auto storage = dir.filePath("tuning.json");
        {
            Controller c(true, storage);
            c.set("algorithm", 4);
            QCOMPARE(c.cfg()["algorithm"].toInt(), 0);
            for (int i = 0; i < 1000; ++i)
                c.sample(10, 5 * std::sin(2 * std::numbers::pi * 6.47 * i / 100.), i / 100.);
            auto fit = c.fit(0, 0, 0);
            QVERIFY(std::abs(fit["frequency"].toDouble() - 6.47) < .011);
            c.finish({{"title", "Quick"}, {"strength", 55}, {"full", false}});
            QCOMPARE(c.cfg()["algorithm"].toInt(), 0);
            QQmlApplicationEngine engine;
            engine.rootContext()->setContextProperty("bridge", &c);
            engine.load(QUrl("qrc:/ui/Main.qml"));
            QVERIFY(!engine.rootObjects().isEmpty());
            window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            QVERIFY(window && QTest::qWaitForWindowExposed(window));
            click("Stabilization");
            click("Tuned notch");
            QCOMPARE(c.cfg()["algorithm"].toInt(), 4);
            click("Steady Lab");
            QVERIFY(find("lab"));
            QCOMPARE(find("lab")->property("filterHz").toDouble(), fit["frequency"].toDouble());
            c.selectDevice("trackpad");
            QCOMPARE(c.cfg()["notchHz100"].toInt(), 0);
            QCOMPARE(c.cfg()["algorithm"].toInt(), 0);
            c.selectDevice("mouse");
        }
        Controller c(true, storage);
        QCOMPARE(c.cfg()["algorithm"].toInt(), 4);
        QVERIFY(c.cfg()["notchHz100"].toInt() > 640);
        c.fit(0, 0, 0);
        c.finish({{"title", "Skipped hold"}, {"strength", 42}});
        QCOMPARE(c.cfg()["algorithm"].toInt(), 4);
        for (int i = 0; i < 1000; ++i)
            c.sample(10, 10, i / 100.);
        QCOMPARE(c.fit(0, 0, 0)["algorithm"].toInt(), 0);
        c.finish({{"title", "No peak"}, {"strength", 42}});
        QCOMPARE(c.cfg()["algorithm"].toInt(), 0);
        QCOMPARE(c.cfg()["notchHz100"].toInt(), 0);
    }
    void labMeasurements() {
        Controller c(true, dir.filePath("lab.json"));
        c.set("large", true);
        c.set("reduce", true);
        c.set("theme", 2);
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("bridge", &c);
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(930, 640);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        click("Steady Lab");
        auto lab = find("lab");
        QVERIFY(lab);
        QVERIFY(lab->property("frozen").toBool());
        QVERIFY(lab->property("jitter").toDouble() > 0);
        click("Off");
        QCOMPARE(lab->property("algorithm").toInt(), 3);
        // No filter must mean exactly zero measured reduction and delay.
        QCOMPARE(lab->property("jitter").toDouble(), 0.);
        QCOMPARE(lab->property("lag").toDouble(), 0.);
        click("Try targets");
        auto arena = find("arena");
        QVERIFY(arena);
        QCOMPARE(arena->property("amplitude").toInt(), 0);
        QTest::mouseClick(window, Qt::LeftButton, {}, pos(arena));
        QCOMPARE(arena->property("attempts").toInt(), 1);
        QCOMPARE(arena->property("hits").toInt(), 0);
        click("End trial");
        QVERIFY(c.history().isEmpty());
        click("Try targets");
        QCOMPARE(arena->property("attempts").toInt(), 0);
        // Two misses on one ring count as a single first-try failure.
        for (int i = 0; i < 2; ++i)
            QTest::mouseClick(window, Qt::LeftButton, {}, pos(arena));
        targets(8);
        QCOMPARE(c.history().size(), 1);
        const auto entry = c.history().first().toMap();
        QCOMPARE(entry["strength"].toInt(), 0);
        QVERIFY(entry["note"].toString().contains("No added shake"));
        const auto rows = entry["rows"].toList();
        QCOMPARE(rows.size(), 1);
        const auto score = rows.first().toMap();
        QCOMPARE(score["firstHits"].toInt(), 7);
        QCOMPARE(score["count"].toInt(), 8);
        QCOMPARE(score["accuracy"].toInt(), 88);
        QCOMPARE(score["misses"].toInt(), 2);
        QVERIFY(score["ms"].toInt() > 0);
        QCOMPARE(c.cfg()["algorithm"].toInt(), 0);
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

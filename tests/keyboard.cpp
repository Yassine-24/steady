// The keyboard test links this in-memory device instead of a platform adapter.
// Even when the real controller enables assistance it cannot touch system input.
#include "controller.h"
#include "rendering.h"
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QQuickItem>
#include <QtTest>

namespace {
Input::Access authorization = Input::Access::ready;
QByteArray occupied;
steady::Settings started;
class TestInput final : public Input {
    int state = 0;

  public:
    bool start(steady::Settings settings, bool) override {
        started = settings;
        state = 1;
        return true;
    }
    void configure(steady::Settings) override {}
    void stop() override { state = 0; }
    void arm() override { state = 2; }
    Metrics metrics() override { return {state}; }
    bool shortcuts(char pause, char drag, std::function<void(bool)>) override {
        return !occupied.contains(pause) && !occupied.contains(drag);
    }
};
} // namespace
std::unique_ptr<Input> Input::create() { return std::make_unique<TestInput>(); }
Input::Access Input::access() { return authorization; }
void Input::revealApplication() {}
bool Input::reducedMotion() { return true; }
void Input::request() { QFAIL("No permission prompt should be needed"); }
void Input::appearance(void *) {}

class Keyboard : public QObject {
    Q_OBJECT
    QQuickWindow *window = nullptr;
    bool focusControl(const QString &label) {
        QTest::qWait(65);
        for (int i = 0; i < 65; i++) {
            auto item = window->activeFocusItem();
            if (item && item->isVisible() && item->isEnabled() &&
                (item->property("text").toString() == label || item->objectName() == label))
                return true;
            QTest::keyClick(window, Qt::Key_Tab);
        }
        qWarning() << "Unable to reach" << label << "on page" << window->property("page");
        return false;
    }
    bool press(const QString &label) {
        if (!focusControl(label))
            return false;
        QTest::keyClick(window, Qt::Key_Space);
        QTest::qWait(65);
        return true;
    }
    void round(int expected) {
        auto cal = window->findChild<QQuickItem *>("calibration");
        QVERIFY(cal);
        auto field = cal->findChild<QQuickItem *>("arena");
        QVERIFY(field);
        QTRY_VERIFY(field->hasActiveFocus() && field->width() > 400 && field->height() > 200);
        QTest::qWait(100);
        for (int i = 0; i < 6; i++) {
            QCOMPARE(cal->property("stage").toInt(), expected);
            auto value = field->property("goal");
            auto goal = value.canConvert<QJSValue>() ? value.value<QJSValue>().toVariant().toList()
                                                     : value.toList();
            QCOMPARE(goal.size(), 3);
            const double x = field->width() * goal[0].toDouble(),
                         y = field->height() * goal[1].toDouble();
            auto move = [&](const char *axis, double target, Qt::Key less, Qt::Key more) {
                const double delta = target - field->property(axis).toDouble();
                for (int j = 0; j < qRound(std::abs(delta) / 15); j++)
                    QTest::keyClick(window, delta < 0 ? less : more);
            };
            move("rawX", x, Qt::Key_Left, Qt::Key_Right);
            move("rawY", y, Qt::Key_Up, Qt::Key_Down);
            QTRY_VERIFY_WITH_TIMEOUT(std::hypot(field->property("px").toDouble() - x,
                                                field->property("py").toDouble() - y) < 15,
                                     1500);
            QTest::keyClick(window, Qt::Key_Space);
            if (i < 5)
                QCOMPARE(field->property("hits").toInt(), i + 1);
        }
    }
  private slots:
    void cleanup() {
        authorization = Input::Access::ready;
        occupied.clear();
    }
    void permissions() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        authorization = Input::Access::needsAccessibility;
        Controller c(false, dir.filePath("permissions.json"));
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("bridge", &c);
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        auto dialog = window->findChild<QObject *>("accessPopup");
        QVERIFY(dialog);
        QVERIFY(!c.permission() && !c.needsPosting());
        QVERIFY(press("Try for 30s"));
        QTRY_VERIFY(dialog->property("opened").toBool());
        QCOMPARE(c.state(), 0);
        authorization = Input::Access::needsPosting;
        QTRY_VERIFY(c.needsPosting());
        QVERIFY(!c.permission());
        QCOMPARE(c.state(), 0);
        authorization = Input::Access::ready;
        c.checkAccess();
        QVERIFY(c.permission());
        QCOMPARE(c.state(), 0);
        QVERIFY(press("Start trial"));
        QCOMPARE(c.state(), 1);
        QVERIFY(c.remaining() > 0);
        c.arm();
        QTest::qWait(310);
        QCOMPARE(c.state(), 1);
        authorization = Input::Access::needsAccessibility;
        QTRY_COMPARE(c.state(), 0);
        QCOMPARE(c.remaining(), 0);
        authorization = Input::Access::ready;
        QTRY_VERIFY(c.permission());
        QCOMPARE(c.state(), 0);

        // The global shortcut and tray request full assistance, even if
        // permissions have to be granted before the session can start.
        authorization = Input::Access::needsAccessibility;
        c.toggle();
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(!dialog->property("wantTrial").toBool());
        authorization = Input::Access::ready;
        c.checkAccess();
        QCOMPARE(c.state(), 0);
        c.toggle();
        QCOMPARE(c.state(), 1);
        QCOMPARE(c.remaining(), 0);
        QTRY_VERIFY(!dialog->property("opened").toBool());
    }
    void shortcutRecovery() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto path = dir.filePath("shortcuts.json");
        occupied = "SD";
        {
            Controller c(false, path);
            QVERIFY(!c.hotkeys());
            c.set("pauseKey", "T");
            QCOMPARE(c.cfg()["pauseKey"].toString(), "T");
            QVERIFY(!c.hotkeys());
            c.toggle();
            QCOMPARE(c.state(), 0);
            c.set("dragKey", "E");
            QVERIFY(c.hotkeys());
            c.toggle();
            QCOMPARE(c.state(), 1);
            for (auto bad : {"", "7", "Too long", "E", "S"}) {
                c.set("pauseKey", bad);
                QCOMPARE(c.cfg()["pauseKey"].toString(), "T");
                QVERIFY(c.hotkeys());
                QCOMPARE(c.state(), 1);
            }
            // The original binding can also be taken during a failed edit.
            occupied = "ST";
            c.set("pauseKey", "S");
            QVERIFY(!c.hotkeys());
            QCOMPARE(c.state(), 0);
        }
        occupied.clear();
        Controller reopened(false, path);
        QVERIFY(reopened.hotkeys());
        QCOMPARE(reopened.cfg()["pauseKey"].toString(), "T");
        QCOMPARE(reopened.cfg()["dragKey"].toString(), "E");
    }
    void migrateProfiles() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto path = dir.filePath("profiles.json");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        const QByteArray legacy = R"({
            "version":1, "selected":"Desk", "profiles":{
                "Desk":{"pauseKey":"P", "dragKey":"G", "strength":74, "radius":9,
                        "algorithm":1, "precision":true, "theme":2, "large":true,
                        "results":[{"title":"Earlier trial","rows":[]}]},
                "Broken":{"pauseKey":"D", "dragKey":"D", "algorithm":4,
                          "strength":140, "repeatMs":0, "radius":-1}}})";
        QCOMPARE(file.write(legacy), legacy.size());
        file.close();
        {
            Controller c(false, path);
            QCOMPARE(c.profile(), "Desk");
            QCOMPARE(c.deviceName(), "Mouse");
            QCOMPARE(c.cfg()["strength"].toInt(), 74);
            QCOMPARE(c.history().size(), 1);
            QVERIFY(!c.history().first().toMap().contains("device"));
            c.enable(true);
            QVERIFY(c.remaining() > 0);
            c.selectDevice("invalid");
            c.set("device", "trackpad");
            QCOMPARE(c.state(), 1);
            QCOMPARE(c.deviceName(), "Mouse");
            c.selectDevice("trackpad");
            QCOMPARE(c.state(), 0);
            QCOMPARE(c.remaining(), 0);
            QCOMPARE(c.cfg()["strength"].toInt(), 42);
            QCOMPARE(c.cfg()["radius"].toInt(), 3);
            QVERIFY(!c.cfg()["precision"].toBool());
            c.session(true);
            c.selectDevice("mouse");
            QCOMPARE(c.deviceName(), "Trackpad");
            c.finish({{"title", "Calibration"}, {"full", true}, {"strength", 63}, {"radius", 7}});
            c.session(false);
            c.duplicate("Home");
            QVERIFY(c.history().isEmpty());
            c.set("strength", 12);
            c.choose("Broken");
            QVERIFY(c.cfg()["pauseKey"] != c.cfg()["dragKey"]);
            for (auto key : {"algorithm", "strength", "repeatMs", "radius"})
                QCOMPARE(c.cfg()[key], Controller::defaults()[key]);
            c.choose("Desk");
        }
        Controller c(false, path);
        QCOMPARE(c.profile(), "Desk");
        QCOMPARE(c.deviceName(), "Trackpad");
        QCOMPARE(c.cfg()["strength"].toInt(), 63);
        QCOMPARE(c.cfg()["radius"].toInt(), 7);
        QCOMPARE(c.cfg()["pauseKey"].toString(), "P");
        QCOMPARE(c.cfg()["dragKey"].toString(), "G");
        QCOMPARE(c.cfg()["theme"].toInt(), 2);
        QVERIFY(c.cfg()["large"].toBool());
        QCOMPARE(c.history().size(), 2);
        QCOMPARE(c.history().first().toMap()["device"].toString(), "Trackpad");
        c.selectDevice("mouse");
        QCOMPARE(c.cfg()["strength"].toInt(), 74);
        QCOMPARE(c.cfg()["radius"].toInt(), 9);
        QCOMPARE(c.cfg()["algorithm"].toInt(), 1);
        QVERIFY(c.cfg()["precision"].toBool());
        c.choose("Home");
        QCOMPARE(c.cfg()["strength"].toInt(), 12);
        c.selectDevice("mouse");
        QCOMPARE(c.cfg()["strength"].toInt(), 74);
    }
    void keyboardDevices() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto path = dir.filePath("devices.json");
        {
            Controller c(false, path);
            QQmlApplicationEngine engine;
            engine.rootContext()->setContextProperty("bridge", &c);
            engine.load(QUrl("qrc:/ui/Main.qml"));
            QVERIFY(!engine.rootObjects().isEmpty());
            window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            QVERIFY(window && QTest::qWaitForWindowExposed(window));
            window->resize(window->minimumSize());
            QVERIFY(press("Enable assistance"));
            QCOMPARE(started.strength, .55);
            QCOMPARE(started.lockRadius, 5.);
            QVERIFY(press("Settings"));
            QVERIFY(press("Larger text"));
            QVERIFY(press("Dark"));
            QVERIFY(press("device-trackpad"));
            QCOMPARE(c.state(), 0);
            QCOMPARE(c.deviceName(), "Trackpad");
            QVERIFY(focusControl("pauseKey"));
            auto key = window->activeFocusItem();
            QTRY_VERIFY(key->mapToScene(QPointF(0, key->height())).y() <= window->height());
            QTest::keyClick(window, Qt::Key_Down);
            QTRY_COMPARE(c.cfg()["pauseKey"].toString(), "T");
            QVERIFY(press("Overview"));
            QVERIFY(press("less-strength"));
            QCOMPARE(c.cfg()["strength"].toInt(), 37);
            QVERIFY(press("more-strength"));
            QCOMPARE(c.cfg()["strength"].toInt(), 42);
            QVERIFY(press("Enable assistance"));
            QCOMPARE(started.strength, .42);
            QCOMPARE(started.lockRadius, 3.);
            QVERIFY(press("Trackpad"));
            QCOMPARE(window->property("page").toInt(), 7);
            QVERIFY(press("device-mouse"));
            QCOMPARE(c.state(), 0);
            QCOMPARE(c.cfg()["strength"].toInt(), 55);
            QVERIFY(press("device-trackpad"));
        }
        Controller reopened(false, path);
        QCOMPARE(reopened.state(), 0);
        QCOMPARE(reopened.deviceName(), "Trackpad");
        QCOMPARE(reopened.cfg()["pauseKey"].toString(), "T");
        QCOMPARE(reopened.cfg()["theme"].toInt(), 2);
        QVERIFY(reopened.cfg()["large"].toBool());
    }
    void chooseBAndResume() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto path = dir.filePath("keyboard.json");
        {
            Controller c(false, path);
            QQmlApplicationEngine engine;
            engine.rootContext()->setContextProperty("bridge", &c);
            engine.load(QUrl("qrc:/ui/Main.qml"));
            QVERIFY(!engine.rootObjects().isEmpty());
            window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            QVERIFY(window && QTest::qWaitForWindowExposed(window));
            QVERIFY(press("Enable assistance"));
            QCOMPARE(c.state(), 1);
            QVERIFY(press("Calibrate"));
            QVERIFY(press("Start quick"));
            QCOMPARE(c.state(), 0);
            QVERIFY(press("Skip hold"));
            round(2);
            if (QTest::currentTestFailed())
                return;
            round(6);
            if (QTest::currentTestFailed())
                return;
            round(7);
            if (QTest::currentTestFailed())
                return;
            QVERIFY(press("Save B"));
            QCOMPARE(c.history().size(), 1);
            QCOMPARE(c.cfg()["strength"].toInt(), 32);
            QVERIFY(press("Overview"));
            QVERIFY(press("Enable assistance"));
            QCOMPARE(c.state(), 1);
            QVERIFY(press("Pause"));
            QCOMPARE(c.state(), 0);
            QVERIFY(press("Enable assistance"));
            QCOMPARE(c.state(), 1);
            QVERIFY(press("Pause"));
        }
        Controller reopened(true, path);
        QCOMPARE(reopened.cfg()["strength"].toInt(), 32);
        QCOMPARE(reopened.history().size(), 1);
        QCOMPARE(reopened.state(), 0);
    }
};
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    configureRendering();
    QQuickStyle::setStyle("Basic");
    Keyboard tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "keyboard.moc"

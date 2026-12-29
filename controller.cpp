#include "controller.h"
#include <QApplication>
#include <QPainter>
using namespace steady;
namespace {
QVariantMap deviceRow(Device device) {
    const auto s = deviceDefaults(device);
    return {{"strength", qRound(s.strength * 100)},
            {"horizontal", 100},
            {"vertical", 100},
            {"precision", false},
            {"protect", true},
            {"repeats", false},
            {"repeatMs", 85},
            {"radius", qRound(s.lockRadius)},
            {"algorithm", 0},
            {"notchHz100", 0}};
}
QVariantMap newProfile() {
    return {{"mouse", deviceRow(Device::Mouse)},
            {"trackpad", deviceRow(Device::Trackpad)},
            {"device", "mouse"},
            {"pauseKey", "S"},
            {"dragKey", "D"},
            {"results", QVariantList{}},
            {"reduce", false},
            {"large", false},
            {"theme", 0}};
}
QVariantMap flatten(QVariantMap row) {
    const auto device = row.value("device").toString();
    auto values = row.value(device).toMap();
    row.remove("mouse");
    row.remove("trackpad");
    row.insert(values);
    return row;
}
// QML sliders send doubles, while JSON integers arrive as qlonglong.
QVariant validated(const QString &key, const QVariant &v, const QVariant &fallback) {
    if (key.endsWith("Key")) {
        auto letter = v.toString().trimmed().toUpper();
        return letter.size() == 1 && letter[0] >= 'A' && letter[0] <= 'Z' ? QVariant(letter)
                                                                          : fallback;
    }
    if (fallback.typeId() == QMetaType::Int) {
        if (v.typeId() != QMetaType::Int && v.typeId() != QMetaType::LongLong &&
            v.typeId() != QMetaType::Double)
            return fallback;
        int min = key == "radius" ? 1 : key == "repeatMs" ? 30 : 0;
        int max = key == "radius"                        ? 12
                  : key == "repeatMs"                    ? 200
                  : key == "algorithm" || key == "theme" ? 2
                                                         : 100;
        auto n = v.toDouble();
        if (key == "notchHz100")
            return n >= 200 && n <= 1200 && n == std::floor(n) ? QVariant(int(n)) : fallback;
        if (key == "algorithm" && n == 4)
            return 4;
        return n >= min && n <= max && std::floor(n) == n ? QVariant(int(n)) : fallback;
    }
    return v.typeId() == fallback.typeId() ? v : fallback;
}
QVariantMap readProfile(const QVariantMap &src, bool legacy) {
    auto row = newProfile();
    for (auto key : {"large", "reduce", "theme", "pauseKey", "dragKey"})
        row[key] = validated(key, src.value(key), row.value(key));
    if (row["pauseKey"] == row["dragKey"])
        row["dragKey"] = row["pauseKey"] == "D" ? "S" : "D";
    if (!legacy && src.value("device") == "trackpad")
        row["device"] = "trackpad";
    // The old shared settings become the Mouse setup. Earlier scores have
    // no device tag, so they remain in shared history without a guessed label.
    for (auto device : {"mouse", "trackpad"}) {
        auto saved = legacy ? src : src.value(device).toMap();
        auto setup = row[device].toMap();
        for (auto it = setup.begin(); it != setup.end(); ++it)
            it.value() = validated(it.key(), saved.value(it.key()), it.value());
        if (legacy)
            setup["notchHz100"] = 0;
        if (setup["algorithm"] == 4 && !setup["notchHz100"].toInt())
            setup["algorithm"] = 0;
        row[device] = setup;
        if (legacy)
            break;
    }
    QVariantList results;
    for (const auto &entry : src.value("results").toList()) {
        auto result = entry.toMap();
        if (!result.contains("title"))
            continue;
        QVariantList scores;
        for (const auto &value : result.value("rows").toList()) {
            auto score = value.toMap();
            if (score.contains("label") && score.contains("ms") && score.contains("accuracy")) {
                score["accuracy"] = std::clamp(score["accuracy"].toInt(), 0, 100);
                score["ms"] = std::max(0, score["ms"].toInt());
                scores.append(score);
            }
        }
        result["rows"] = scores;
        results.append(result);
        if (results.size() == 20)
            break;
    }
    row["results"] = results;
    return row;
}
} // namespace

QVariantMap Controller::defaults() { return flatten(newProfile()); }
QVariantMap Controller::cfg() const { return flatten(records.value(selected).toMap()); }
void Controller::put(const QString &key, const QVariant &value) {
    auto row = records.value(selected).toMap();
    if (row.contains(key)) {
        row[key] = value;
    } else {
        auto device = row.value("device").toString();
        auto setup = row.value(device).toMap();
        setup[key] = value;
        row[device] = setup;
    }
    records[selected] = row;
}
Controller::Controller(bool test, QString storage) : file(storage), testing(test) {
    load();
    activeSettings = settings();
    label = menu.addAction("Steady");
    label->setEnabled(false);
    menu.addAction("Open Steady", this, &Controller::showWindow);
    menu.addSeparator();
    power = menu.addAction("Enable assistance", this, &Controller::toggle);
    drag = menu.addAction("Drag next item", this, &Controller::arm);
    menu.addSeparator();
    menu.addAction("Quit Steady", qApp, &QApplication::quit);
    QPixmap icon(44, 44);
    icon.fill(Qt::transparent);
    {
        QPainter p(&icon);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(Qt::black, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(
            QPolygonF{{3, 23}, {11, 23}, {17, 8}, {25, 36}, {31, 19}, {35, 23}, {41, 23}});
    }
    icon.setDevicePixelRatio(2);
    QIcon glyph(icon);
    glyph.setIsMask(true);
    tray.setIcon(glyph);
    tray.setContextMenu(&menu);
    connect(&tray, &QSystemTrayIcon::activated, this, [this](auto reason) {
        if (reason == QSystemTrayIcon::DoubleClick)
            emit showWindow();
    });
    if (!test && QSystemTrayIcon::isSystemTrayAvailable())
        tray.show();
    connect(&poll, &QTimer::timeout, this, &Controller::refresh);
    poll.start(250);
    bind();
    refresh();
    updateTray();
}
Controller::~Controller() { input->stop(); }
void Controller::load() {
    QFile f(file);
    auto data = f.open(QFile::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).toVariant().toMap()
                                        : QVariantMap{};
    int version = data.value("version").toInt();
    if (version == 1 || version == 2) {
        auto list = data.value("profiles").toMap();
        for (auto i = list.cbegin(); i != list.cend(); ++i) {
            auto src = i.value().toMap();
            if (!src.isEmpty() && !i.key().trimmed().isEmpty() && i.key().size() <= 26)
                records[i.key()] = readProfile(src, version == 1);
        }
        selected = data.value("selected").toString();
    }
    if (!records.contains("Everyday"))
        records["Everyday"] = newProfile();
    if (!records.contains(selected))
        selected = "Everyday";
}
bool Controller::persist() {
    QDir().mkpath(QFileInfo(file).absolutePath());
    QSaveFile f(file);
    QByteArray data =
        QJsonDocument::fromVariant(
            QVariantMap{{"version", 2}, {"selected", selected}, {"profiles", records}})
            .toJson();
    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit()) {
        emit message("Changes only apply until you quit. Check your storage and try again.");
        return false;
    }
    return true;
}
Settings Controller::settings() const {
    auto m = cfg();
    Settings s;
    s.strength = m["strength"].toInt() * .01;
    s.horizontal = std::clamp(m["horizontal"].toInt(), 0, 100) * .01;
    s.vertical = std::clamp(m["vertical"].toInt(), 0, 100) * .01;
    s.precision = m["precision"].toBool();
    s.protect = m["protect"].toBool();
    s.repeats = m["repeats"].toBool();
    s.repeatMs = std::clamp(m["repeatMs"].toInt(), 30, 200);
    s.lockRadius = std::clamp(m["radius"].toInt(), 1, 12);
    s.algorithm = m["algorithm"].toInt();
    if (s.algorithm == 4)
        s.frequency = m["notchHz100"].toInt() * .01;
    return s;
}
void Controller::bind() {
    if (testing) {
        bound = true;
        return;
    }
    auto m = cfg();
    bound = input->shortcuts(m["pauseKey"].toString().leftJustified(1).at(0).toLatin1(),
                             m["dragKey"].toString().leftJustified(1).at(0).toLatin1(),
                             [this](bool drag) {
                                 if (drag)
                                     arm();
                                 else
                                     toggle();
                             });
}
bool Controller::save() {
    const bool saved = persist();
    activeSettings = settings();
    input->configure(activeSettings);
    emit changed();
    updateTray();
    return saved;
}
void Controller::set(QString key, QVariant value) {
    auto m = cfg();
    if (!m.contains(key) || key == "results" || key == "device" || key == "notchHz100")
        return;
    value = validated(key, value, m[key]);
    if (key == "algorithm" && value == 4 && !m["notchHz100"].toInt()) {
        emit message("Complete the resting test to tune this filter first.");
        return;
    }
    if (m[key] == value)
        return;
    if (key.endsWith("Key")) {
        if (value == m[key == "dragKey" ? "pauseKey" : "dragKey"]) {
            emit message("Choose a different letter for each shortcut.");
            emit changed();
            return;
        }
        const bool previousWorked = bound;
        put(key, value);
        bind();
        if (!bound && previousWorked) {
            put(key, m[key]);
            bind();
            if (!bound)
                pause();
            emit message(bound ? "Shortcut unavailable. Your previous shortcut still works."
                               : "Assistance paused. Choose available shortcuts in Settings.");
            emit changed();
            return;
        }
        if (!bound) {
            // Both letters can already be taken when opening a profile.
            // Let the user change the second one before trying to start.
            pause();
            emit message("A shortcut is still in use. Try changing the other letter too.");
            emit changed();
            return;
        }
    } else {
        put(key, value);
    }
    save();
}
void Controller::selectDevice(QString device) {
    if ((device != "mouse" && device != "trackpad") || cfg().value("device") == device)
        return;
    if (exercising) {
        emit message("Finish the exercise before changing devices.");
        return;
    }
    const bool wasActive = state() != 0;
    pause();
    clearSamples();
    put("device", device);
    if (save() && wasActive)
        emit message(deviceName() + " selected. Assistance paused. Resume from Overview.");
}
void Controller::choose(QString name) {
    if (!records.contains(name))
        return;
    pause();
    selected = name;
    bind();
    if (save())
        emit message("Profile selected. Assistance is paused.");
}
void Controller::duplicate(QString name) {
    name = name.trimmed().left(26);
    if (name.isEmpty() || records.keys().contains(name, Qt::CaseInsensitive)) {
        emit message("Choose a new profile name.");
        return;
    }
    auto m = records.value(selected).toMap();
    m["results"] = QVariantList{};
    records[name] = m;
    choose(name);
}
void Controller::removeProfile() {
    if (selected != "Everyday") {
        records.remove(selected);
        choose("Everyday");
    }
}
void Controller::reset() {
    pause();
    records[selected] = newProfile();
    bind();
    if (save())
        emit message("Profile reset. Assistance is paused.");
}
QString Controller::status() const {
    switch (state()) {
    case 1:
        return seconds ? "Trial active" : "Active";
    case 2:
        return "Ready to drag";
    case 3:
        return "Dragging";
    default:
        return "Paused";
    }
}
QString Controller::timing() const {
    if (!stats.events)
        return "No events measured yet";
    auto bucket = [](quint64 us) {
        return us > 1000 ? QStringLiteral("≥1 ms") : QStringLiteral("<%1 µs").arg(us);
    };
    return QStringLiteral(
               "%1 events   ·   %2 ms peak   ·   %3 over limit\nMedian %4   ·   95th percentile %5")
        .arg(stats.events)
        .arg(stats.worstNs / 1e6, 0, 'f', 3)
        .arg(stats.breaches)
        .arg(bucket(stats.medianUs), bucket(stats.p95Us));
}
void Controller::updateTray() {
#ifdef Q_OS_MACOS
    const QString modifiers = QStringLiteral("    ⌃⌥");
#else
    const QString modifiers = QStringLiteral("    Ctrl + Alt + ");
#endif
    label->setText(status() + "  ·  " + selected + "  ·  " + deviceName());
    power->setText((state() ? "Pause" : "Enable assistance") + modifiers +
                   cfg()["pauseKey"].toString());
    drag->setEnabled(state() > 0 && !seconds);
    drag->setText((state() > 1 ? "Cancel drag" : "Drag next item") + modifiers +
                  cfg()["dragKey"].toString());
    tray.setToolTip("Steady • " + status());
}
void Controller::refresh() {
    int before = state(), oldSeconds = seconds;
    const auto old = accessState;
    if (!testing)
        accessState = Input::access();
    if (before) {
        stats = input->metrics();
        if (state() == 5) {
            pause();
            emit message("Trial finished. Normal pointer control restored.");
            return;
        }
        if (!permission() || state() == 4 || !state()) {
            pause();
            QString notice = "Assistance stopped. Check permissions and resume when ready.";
            emit message(notice);
            tray.showMessage("Steady paused", notice);
            return;
        }
        if (seconds) {
            seconds = Session::trialSeconds - int(deadline.elapsed() / 1000);
            if (seconds <= 0) {
                pause();
                emit message("Trial finished. Normal pointer control restored.");
                return;
            }
        }
    }
    if (before != state())
        updateTray();
    if (old != accessState || state() || before != state() || oldSeconds != seconds)
        emit live();
}
void Controller::enable(bool trial) {
    if (testing)
        return;
    if (exercising) {
        emit message("Finish the exercise before enabling assistance.");
        return;
    }
    refresh();
    if (!permission()) {
        emit showWindow();
        emit needsAccess(trial);
        return;
    }
    if (!bound) {
        emit showWindow();
        emit message("Set available shortcuts in Settings first.");
        return;
    }
    if (state())
        return;
    if (!input->start(activeSettings, trial)) {
        pause();
        emit showWindow();
#ifdef Q_OS_MACOS
        emit message("Couldn’t start. Check Accessibility access and reopen Steady.");
#else
        emit message(
            "Couldn’t start pointer assistance. Reopen Steady in a standard desktop session.");
#endif
        return;
    }
    seconds = trial ? Session::trialSeconds : 0;
    deadline.restart();
    stats = input->metrics();
    updateTray();
    emit live();
}
void Controller::pause() {
    input->stop();
    stats = input->metrics();
    stats.state = 0;
    seconds = 0;
    updateTray();
    emit live();
}
void Controller::toggle() {
    if (state())
        pause();
    else
        enable(false);
}
void Controller::arm() {
    if (seconds) {
        emit message("The trial only adjusts movement. Enable assistance to use drag.");
        return;
    }
    if (state())
        input->arm();
    else
        emit message("Enable assistance first.");
}
QVariantList Controller::apply(double x, double y, double seconds, int percent, int algorithm,
                               double hz) {
    auto s = activeSettings;
    s.frequency = hz;
    s.strength = percent * .01;
    if (algorithm >= 0)
        s.algorithm = algorithm;
    auto start = std::chrono::steady_clock::now();
    auto p = preview.process({x, y}, seconds, s);
    return {p.x, p.y,
            std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start)
                .count()};
}
void Controller::sample(double x, double y, double t) {
    if (samples.size() < 4000)
        samples.push_back({{x, y}, t});
}
QVariantMap Controller::fit(double miss, double deviation, double slip) {
    auto a = evaluate(samples, miss, deviation, slip);
    measuredHz100 = samples.empty() ? cfg()["notchHz100"].toInt() : qRound(a.hz * 100);
    const int algorithm =
        activeSettings.algorithm == 4 && !measuredHz100 ? 0 : activeSettings.algorithm;
    return {{"a", qRound(a.steady * 100)},
            {"b", qRound(a.responsive * 100)},
            {"algorithm", algorithm},
            {"frequency", measuredHz100 * .01},
            {"hz", a.hz},
            {"rms", a.rms},
            {"radius", qRound(a.radius)}};
}
void Controller::saveTrial(QVariantMap r) {
    auto rows = history();
    r["device"] = deviceName();
    r["when"] = QDateTime::currentDateTime().toString("MMM d, h:mm ap");
    rows.prepend(r);
    while (rows.size() > 20)
        rows.removeLast();
    put("results", rows);
    if (save() && r.contains("full"))
        emit message("Saved to " + selected + " · " + deviceName() + ".");
}
void Controller::finish(QVariantMap r) {
    if (!samples.empty()) {
        put("notchHz100", measuredHz100);
        if (!measuredHz100 && activeSettings.algorithm == 4)
            put("algorithm", 0);
    }
    put("strength", std::clamp(r["strength"].toInt(), 0, 100));
    if (r["full"].toBool())
        put("radius", std::clamp(r["radius"].toInt(), 1, 12));
    saveTrial(r);
    clearSamples();
}

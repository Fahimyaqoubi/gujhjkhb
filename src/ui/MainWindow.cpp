// MainWindow: shell (sidebar + pages), dashboard, emulator lifecycle, theme/language plumbing.
#include "MainWindow.h"
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QDragEnterEvent>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QPair>
#include <QListWidget>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShowEvent>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyleHints>
#include <QTabWidget>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include "core/AdbClient.h"
#include "core/Prefs.h"
#include "ui/Theme.h"

QPushButton* MainWindow::button(const char* key, const char* kind) {
    auto* b = T(new QPushButton, key);
    if (kind) b->setProperty("kind", kind);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QLabel* MainWindow::label(const char* key, const char* objectName) {
    auto* l = T(new QLabel, key);
    if (objectName) l->setObjectName(objectName);
    l->setWordWrap(true);
    return l;
}

void MainWindow::fillCombo(QComboBox* c, std::vector<std::pair<const char*, QVariant>> items) {
    for (auto& it : items) c->addItem(QString(), it.second);
    reg([c, items] {
        for (int i = 0; i < int(items.size()); ++i) c->setItemText(i, I18n::t(items[i].first));
    });
}

QWidget* MainWindow::makePage(const char* titleKey, const char* subKey, QWidget* content, bool needsAndroid) {
    auto* page = new QWidget;
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(28, 24, 28, 20);
    v->setSpacing(12);
    v->addWidget(label(titleKey, "h1"));
    if (subKey) v->addWidget(label(subKey, "sub"));
    if (needsAndroid) {
        auto* hint = label("Start Android from the Dashboard to use this page.", "warn");
        v->addWidget(hint);
        hints_.push_back(hint);
        gated_.push_back(content);
    }
    v->addWidget(content, 1);
    return page;
}

MainWindow::MainWindow() {
    setWindowTitle("NOVEXA");
    setWindowIcon(Brand::icon());
    resize(1120, 740);
    setMinimumSize(920, 620);
    setAcceptDrops(true);

    I18n::setLang(Prefs::get<QString>("lang", "fa"));
    qApp->setLayoutDirection(I18n::isRtl() ? Qt::RightToLeft : Qt::LeftToRight);

    logView_ = new QPlainTextEdit;
    logView_->setReadOnly(true);
    logView_->setMaximumBlockCount(5000);

    // ---- pages
    stack_ = new FadeStack;
    stack_->addWidget(buildDashboard());
    stack_->addWidget(buildApps());
    stack_->addWidget(buildFiles());
    stack_->addWidget(buildAndroidSettings());
    stack_->addWidget(buildEmuSettings());
    stack_->addWidget(buildLog());

    // ---- sidebar
    auto* side = new QFrame;
    side->setObjectName("sidebar");
    side->setFixedWidth(220);
    auto* sv = new QVBoxLayout(side);
    sv->setContentsMargins(0, 22, 0, 14);
    sv->setSpacing(4);
    auto* logo = new QLabel("NOVEXA");
    logo->setObjectName("logo");
    logo->setAlignment(Qt::AlignCenter);
    auto* tag = T(new QLabel, "Android Emulator");
    tag->setObjectName("sub");
    tag->setAlignment(Qt::AlignCenter);
    nav_ = new QListWidget;
    nav_->setObjectName("nav");
    nav_->setFocusPolicy(Qt::NoFocus);
    for (int i = 0; i < 6; ++i) nav_->addItem(new QListWidgetItem);
    reg([this] {
        static const char* const keys[] = {"Dashboard", "Apps", "Files", "Android settings", "Emulator settings", "Log"};
        static const char* const icons[] = {"🏠", "📦", "📁", "🤖", "⚙️", "📜"};
        for (int i = 0; i < 6; ++i) nav_->item(i)->setText(QString(icons[i]) + "  " + I18n::t(keys[i]));
    });
    auto* ver = new QLabel(QString("v%1  ·  fahim-yaqoobi.ir").arg(QString(NOVEXA_VERSION)));
    ver->setObjectName("sub");
    ver->setAlignment(Qt::AlignCenter);
    sv->addWidget(logo);
    sv->addWidget(tag);
    sv->addSpacing(14);
    sv->addWidget(nav_, 1);
    sv->addWidget(ver);

    auto* root = new QWidget;
    auto* h = new QHBoxLayout(root);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);
    h->addWidget(side);
    h->addWidget(stack_, 1);
    setCentralWidget(root);
    connect(nav_, &QListWidget::currentRowChanged, this, [this](int i) { stack_->fadeTo(i); });
    nav_->setCurrentRow(0);

    // ---- status bar
    fpsLabel_ = new QLabel("FPS: —");
    statusBar()->addPermanentWidget(fpsLabel_);
    statusBar()->showMessage("NOVEXA — Fahim Yaqoobi — fahim-yaqoobi.ir");
    fpsLabel_->setVisible(Prefs::get<bool>("showFps", true));

    // ---- FPS worker thread
    fps_ = new FpsMonitor;
    fps_->moveToThread(&fpsThread_);
    connect(&fpsThread_, &QThread::finished, fps_, &QObject::deleteLater);
    connect(fps_, &FpsMonitor::fps, this, [this](double v, const QString& pkg) {
        const QString n = QString::number(int(v));
        fpsLabel_->setText("FPS: " + n + (pkg.isEmpty() ? QString() : "  (" + pkg + ")"));
        bigFps_->setText(n);
        fpsPkg_->setText(pkg.isEmpty() ? QString("—") : pkg);
    });
    fpsThread_.start();

    connect(&em_, &EmulatorManager::logLine, this, &MainWindow::log);
    connect(&em_, &EmulatorManager::finished, this, [this](int code) {
        const bool wasBooted = booted_;
        setState(State::Off);
        log(QString("Emulator exited (code %1).").arg(code));
        if (restarting_) { restarting_ = false; onStart(); return; }
        if (!stopping_ && code != 0)
            QMessageBox::warning(this, "NOVEXA",
                wasBooted ? I18n::t("The emulator closed unexpectedly. See the Log page for details.")
                          : I18n::t("The emulator did not start. Check that Virtualization is enabled in BIOS and Windows Hypervisor Platform is on, then see the Log page."));
    });

    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
        if (Prefs::get<int>("theme", 0) == 0) applyTheme();     // follow Windows automatically
    });

    setState(State::Off);
    applyTheme();
    refreshAvds();
    refreshHost();
}

MainWindow::~MainWindow() {
    QMetaObject::invokeMethod(fps_, "stop", Qt::BlockingQueuedConnection);
    fpsThread_.quit();
    fpsThread_.wait();
}

void MainWindow::showEvent(QShowEvent* e) {
    QMainWindow::showEvent(e);
    Theme::applyTitleBar(this, Theme::isDark(Prefs::get<int>("theme", 0)));
}

void MainWindow::changeEvent(QEvent* e) {
    QMainWindow::changeEvent(e);
    if (e->type() == QEvent::WindowStateChange && fps_ && Prefs::get<bool>("pauseMin", true)) {
        if (isMinimized()) QMetaObject::invokeMethod(fps_, "stop", Qt::QueuedConnection);
        else if (booted_) QMetaObject::invokeMethod(fps_, "start", Qt::QueuedConnection);
    }
}

void MainWindow::closeEvent(QCloseEvent* e) {
    stopping_ = true;
    EmulatorManager::cancelBoot();
    if (em_.isRunning()) em_.stop();
    e->accept();
}

void MainWindow::log(const QString& s) {
    logView_->appendPlainText(s);
    static const QString path = [] {
        QString d = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/logs";
        QDir().mkpath(d);
        return d + "/app.log";
    }();
    QFile f(path);
    if (f.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream t(&f);
        t << QDateTime::currentDateTime().toString(Qt::ISODate) << "  " << s << "\n";
    }
}

void MainWindow::applyTheme() {
    const int mode = Prefs::get<int>("theme", 0);
    Theme::apply(mode, QColor(Prefs::get<QString>("accent", "#6C7BFF")), Prefs::get<int>("glass", 60));
    if (isVisible()) Theme::applyTitleBar(this, Theme::isDark(mode));
}

void MainWindow::applyLanguage(const QString& lang) {
    I18n::setLang(lang);
    qApp->setLayoutDirection(I18n::isRtl() ? Qt::RightToLeft : Qt::LeftToRight);
    for (auto& f : retr_) f();
    showHost();
    setState(state_);
}

// ------------------------------------------------------------------ state
void MainWindow::setState(State s) {
    state_ = s;
    booted_ = (s == State::Ready);
    startBtn_->setEnabled(s == State::Off);
    stopBtn_->setEnabled(s == State::Booting || s == State::Ready);
    restartBtn_->setEnabled(s == State::Booting || s == State::Ready);
    for (QWidget* w : gated_) w->setEnabled(booted_);
    for (QLabel* l : hints_) l->setVisible(!booted_);
    switch (s) {
    case State::Off: pill_->set(StatusPill::Off, I18n::t("Stopped")); break;
    case State::Booting: pill_->set(StatusPill::Busy, I18n::t("Booting Android...")); break;
    case State::Ready: pill_->set(StatusPill::Ready, I18n::t("Android is ready")); break;
    case State::Stopping: pill_->set(StatusPill::Busy, I18n::t("Shutting down...")); break;
    }
    if (!booted_ && fps_) {
        QMetaObject::invokeMethod(fps_, "stop", Qt::QueuedConnection);
        fpsLabel_->setText("FPS: —");
        bigFps_->setText("—");
        fpsPkg_->setText("—");
    }
}

// ------------------------------------------------------------------ dashboard
QWidget* MainWindow::buildDashboard() {
    auto* page = new QWidget;
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(28, 24, 28, 20);
    v->setSpacing(16);

    auto* head = new QHBoxLayout;
    auto* titles = new QVBoxLayout;
    titles->addWidget(label("Dashboard", "h1"));
    titles->addWidget(label("Run and manage your Android 16 device", "sub"));
    pill_ = new StatusPill;
    head->addLayout(titles, 1);
    head->addWidget(pill_, 0, Qt::AlignTop);
    v->addLayout(head);

    // setup card: only visible while the Android SDK is missing
    QVBoxLayout* sl;
    setupCard_ = makeCard(&sl);
    sl->addWidget(label("The Android SDK was not found. Select its folder to continue (it needs emulator, platform-tools and cmdline-tools).", "warn"));
    auto* sdkBtn = button("Select Android SDK folder", "primary");
    sl->addWidget(sdkBtn, 0, Qt::AlignLeading);
    connect(sdkBtn, &QPushButton::clicked, this, &MainWindow::pickSdk);
    v->addWidget(setupCard_);

    auto* grid = new QGridLayout;
    grid->setSpacing(16);

    // device card
    QVBoxLayout* dl;
    auto* dev = makeCard(&dl);
    dl->addWidget(label("Virtual device", "h2"));
    avdCombo_ = new QComboBox;
    auto* newBtn = button("New device");
    auto* imgBtn = button("Download Android 16 image");
    auto* r1 = new QHBoxLayout;
    r1->addWidget(avdCombo_, 1);
    r1->addWidget(newBtn);
    r1->addWidget(imgBtn);
    dl->addLayout(r1);
    startBtn_ = button("Start", "primary");
    stopBtn_ = button("Shut down", "danger");
    restartBtn_ = button("Restart");
    auto* r2 = new QHBoxLayout;
    for (auto* b : {startBtn_, stopBtn_, restartBtn_}) { b->setMinimumHeight(42); r2->addWidget(b); }
    dl->addLayout(r2);
    grid->addWidget(dev, 0, 0, 1, 2);

    // fps card
    QVBoxLayout* fl;
    auto* fpsCard = makeCard(&fl);
    fl->addWidget(label("Live FPS", "h2"));
    bigFps_ = new QLabel("—");
    bigFps_->setObjectName("big");
    bigFps_->setAlignment(Qt::AlignCenter);
    fpsPkg_ = new QLabel("—");
    fpsPkg_->setObjectName("sub");
    fpsPkg_->setAlignment(Qt::AlignCenter);
    fl->addWidget(bigFps_);
    fl->addWidget(fpsPkg_);
    grid->addWidget(fpsCard, 0, 2);

    // hardware card
    QVBoxLayout* hl;
    auto* hw = makeCard(&hl);
    hl->addWidget(label("This computer", "h2"));
    hostLabel_ = new QLabel;
    hostLabel_->setWordWrap(true);
    hostLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    hl->addWidget(hostLabel_);
    grid->addWidget(hw, 1, 0, 1, 2);

    // profile card
    QVBoxLayout* pl;
    auto* prof = makeCard(&pl);
    pl->addWidget(label("Graphics profile", "h2"));
    profLabel_ = new QLabel;
    profLabel_->setWordWrap(true);
    pl->addWidget(profLabel_);
    auto* gBtn = button("Graphics settings");
    pl->addWidget(gBtn, 0, Qt::AlignLeading);
    connect(gBtn, &QPushButton::clicked, this, [this] { nav_->setCurrentRow(4); setTabs_->setCurrentIndex(1); });
    grid->addWidget(prof, 1, 2);

    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(2, 1);
    v->addLayout(grid);

    // quick actions
    QVBoxLayout* ql;
    auto* quick = makeCard(&ql);
    ql->addWidget(label("Quick actions", "h2"));
    auto* qr = new QHBoxLayout;
    auto* qInstall = button("Install APK...");
    auto* qFiles = button("Open files");
    auto* qSet = button("Android settings");
    for (auto* b : {qInstall, qFiles, qSet}) qr->addWidget(b);
    ql->addLayout(qr);
    v->addWidget(quick);
    v->addStretch();

    connect(qInstall, &QPushButton::clicked, this, [this] {
        QStringList f = QFileDialog::getOpenFileNames(this, I18n::t("Select APK"), {}, "APK (*.apk)");
        if (!f.isEmpty()) installApks(f);
    });
    connect(qFiles, &QPushButton::clicked, this, [this] { nav_->setCurrentRow(2); });
    connect(qSet, &QPushButton::clicked, this, [this] { nav_->setCurrentRow(3); });

    connect(imgBtn, &QPushButton::clicked, this, [this, imgBtn] {
        if (QMessageBox::question(this, "NOVEXA",
                I18n::t("The Android 16 (API 36) system image is several gigabytes and will be downloaded. Continue?")) != QMessageBox::Yes) return;
        imgBtn->setEnabled(false);
        log("Downloading system image... this can take a while.");
        async([this] { QString l; bool ok = em_.installSystemImage(&l); return QPair<bool, QString>(ok, l); },
              [this, imgBtn](QPair<bool, QString> r) {
                  imgBtn->setEnabled(true);
                  log(r.second);
                  log(r.first ? I18n::t("System image installed.")
                              : I18n::t("Image install failed (Java and the SDK Command-line Tools are required)."));
                  refreshAvds();
              });
    });
    connect(newBtn, &QPushButton::clicked, this, [this] {
        bool ok = false;
        QString n = QInputDialog::getText(this, "NOVEXA", I18n::t("Device name (English letters, no spaces):"),
                                          QLineEdit::Normal, "Novexa_Pixel", &ok);
        if (!ok || n.trimmed().isEmpty()) return;
        n = n.trimmed();
        async([this, n] { QString l; bool r = em_.createAvd(n, &l); return QPair<bool, QString>(r, l); },
              [this](QPair<bool, QString> r) {
                  log(r.second);
                  log(r.first ? I18n::t("Device created.") : I18n::t("Device creation failed."));
                  refreshAvds();
              });
    });
    connect(startBtn_, &QPushButton::clicked, this, &MainWindow::onStart);
    connect(stopBtn_, &QPushButton::clicked, this, &MainWindow::onStop);
    connect(restartBtn_, &QPushButton::clicked, this, &MainWindow::onRestart);
    connect(avdCombo_, &QComboBox::textActivated, this, [](const QString& t) { Prefs::set("lastAvd", t); });
    return page;
}

void MainWindow::pickSdk() {
    QString d = QFileDialog::getExistingDirectory(this, I18n::t("Android SDK folder"), em_.sdkRoot());
    if (d.isEmpty()) return;
    em_.setSdkRoot(d);
    refreshAvds();
    refreshHost();
}

void MainWindow::refreshAvds() {
    const bool valid = em_.sdkValid();
    setupCard_->setVisible(!valid);
    if (sdkLabel_) sdkLabel_->setText(valid ? em_.sdkRoot() : I18n::t("Not found"));
    async([this] { return em_.listAvds(); }, [this](QStringList l) {
        QString cur = avdCombo_->currentText();
        if (cur.isEmpty()) cur = Prefs::get<QString>("lastAvd", QString());
        avdCombo_->clear();
        avdCombo_->addItems(l);
        int i = avdCombo_->findText(cur);
        if (i >= 0) avdCombo_->setCurrentIndex(i);
    });
}

void MainWindow::refreshHost() {
    hostReady_ = false;
    showHost();
    const QString emu = em_.sdkValid() ? em_.emulatorExe() : QString();
    async([emu] { return SystemInfo::detect(emu, QDir::homePath()); }, [this](HostInfo h) {
        host_ = h;
        hostReady_ = true;
        showHost();
    });
}

void MainWindow::showHost() {
    if (!hostLabel_ || !profLabel_ || !profileCombo_) return;
    if (!hostReady_) {
        hostLabel_->setText(I18n::t("Scanning hardware..."));
        profLabel_->setText("—");
        return;
    }
    QStringList lines;
    lines << I18n::t("CPU: %1 (%2 cores)").arg(host_.cpu).arg(host_.cores)
          << I18n::t("RAM: %1 MB").arg(host_.ramMB)
          << I18n::t("Graphics: %1").arg(host_.gpu)
          << I18n::t("Free disk space: %1 MB").arg(host_.freeDiskMB)
          << (host_.accelOk ? I18n::t("Hardware acceleration: active")
                            : I18n::t("Hardware acceleration: not available")) + " — " + host_.accelMsg;
    hostLabel_->setText(lines.join("\n"));
    Profile p = currentProfile();
    profLabel_->setText(I18n::t("%1 — RAM %2 MB, %3 cores, GPU: %4").arg(p.name).arg(p.ramMB).arg(p.cores).arg(p.gpuMode));
}

Profile MainWindow::currentProfile() const {
    const int i = profileCombo_->currentData().toInt();     // 0 = automatic
    Profile p = i == 0 ? SystemInfo::recommend(host_) : SystemInfo::preset(i - 1, host_);
    const QString gm = gpuCombo_->currentData().toString();
    if (!gm.isEmpty()) p.gpuMode = gm;
    if (ramSpin_->value() > 0) p.ramMB = ramSpin_->value();
    if (coresSpin_->value() > 0) p.cores = coresSpin_->value();
    return p;
}

QStringList MainWindow::emulatorExtraArgs() const {
    QStringList a;
    a << "-netspeed" << netSpeed_->currentData().toString() << "-netdelay" << netDelay_->currentData().toString();
    const QString extra = extraEdit_->text().trimmed();
    if (!extra.isEmpty()) a << QProcess::splitCommand(extra);
    return a;
}

// ------------------------------------------------------------------ lifecycle
void MainWindow::onStart() {
    if (!em_.sdkValid()) { QMessageBox::warning(this, "NOVEXA", I18n::t("Select the Android SDK folder first.")); return; }
    const QString avd = avdCombo_->currentText();
    if (avd.isEmpty()) { QMessageBox::warning(this, "NOVEXA", I18n::t("No device yet: download the image and create a device first.")); return; }
    if (!hostReady_) { QMessageBox::information(this, "NOVEXA", I18n::t("Hardware scan is still running. Try again in a few seconds.")); return; }
    if (extraEdit_->text().contains("-wipe-data")) {
        QMessageBox::warning(this, "NOVEXA", I18n::t("-wipe-data is blocked: NOVEXA never deletes your data automatically."));
        return;
    }
    if (!host_.accelOk)
        log("Warning: hardware acceleration is off; Android will be slow. Enable Virtualization in BIOS and Windows Hypervisor Platform.");
    Prefs::set("lastAvd", avd);
    stopping_ = false;
    ++stopSeq_;
    em_.start(avd, currentProfile(), emulatorExtraArgs());
    setState(State::Booting);
    const int tok = EmulatorManager::newBootToken();
    async([tok] { return EmulatorManager::waitBoot(300, tok); }, [this, tok](bool ok) {
        if (tok != EmulatorManager::currentToken() || !em_.isRunning()) return;     // cancelled / stale
        if (!ok) { log("Boot timed out."); return; }
        log("Android booted.");
        setState(State::Ready);
        QMetaObject::invokeMethod(fps_, "start", Qt::QueuedConnection);
        refreshApps();
        goTo(cwd_);
    });
}

void MainWindow::onStop() {
    if (!em_.isRunning()) return;
    stopping_ = true;
    EmulatorManager::cancelBoot();
    setState(State::Stopping);
    startBtn_->setEnabled(false); stopBtn_->setEnabled(false); restartBtn_->setEnabled(false);
    async([] { return AdbClient::adb({"emu", "kill"}, 15000); }, [](CmdResult) {});   // non-blocking graceful stop
    const int seq = ++stopSeq_;
    QTimer::singleShot(30000, this, [this, seq] {
        if (seq == stopSeq_ && em_.isRunning()) { log("Forcing emulator to close."); em_.kill(); }
    });
}

void MainWindow::onRestart() { restarting_ = true; onStop(); }

QWidget* MainWindow::buildLog() {
    return makePage("Log", "Technical messages (also saved to a log file)", logView_, false);
}

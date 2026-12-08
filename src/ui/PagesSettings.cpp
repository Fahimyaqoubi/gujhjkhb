// NOVEXA's own settings: General, Graphics, Performance, Storage, Network, Appearance, Advanced, About.
// Every control here is persisted (Prefs) and actually used; nothing is decorative.
#include "MainWindow.h"
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTabWidget>
#include <QUrl>
#include <QVBoxLayout>
#include "core/Prefs.h"
#include "ui/Theme.h"

// card with a form layout, wrapped as a tab page
static QWidget* formTab(QFormLayout** out) {
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 12, 0, 0);
    QVBoxLayout* inner;
    QFrame* c = makeCard(&inner);
    auto* f = new QFormLayout;
    f->setHorizontalSpacing(18);
    f->setVerticalSpacing(14);
    inner->addLayout(f);
    v->addWidget(c);
    v->addStretch();
    *out = f;
    return w;
}

static void selectData(QComboBox* c, const QVariant& v) {
    int i = c->findData(v);
    c->setCurrentIndex(i >= 0 ? i : 0);
}

QWidget* MainWindow::buildEmuSettings() {
    setTabs_ = new QTabWidget;
    auto addTab = [this](QWidget* w, const char* key) {
        const int i = setTabs_->addTab(w, QString());
        reg([this, i, key] { setTabs_->setTabText(i, I18n::t(key)); });
    };
    QFormLayout* f = nullptr;

    // ---- General
    QWidget* general = formTab(&f);
    langCombo_ = new QComboBox;
    langCombo_->addItem("فارسی", QString("fa"));
    langCombo_->addItem("English", QString("en"));
    selectData(langCombo_, Prefs::get<QString>("lang", "fa"));
    f->addRow(label("Language"), langCombo_);
    sdkLabel_ = new QLabel;
    sdkLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    sdkLabel_->setWordWrap(true);
    auto* sdkBtn = button("Select Android SDK folder");
    auto* sr = new QHBoxLayout;
    sr->addWidget(sdkLabel_, 1);
    sr->addWidget(sdkBtn);
    f->addRow(label("Android SDK"), sr);
    showFpsChk_ = T(new QCheckBox, "Show FPS in the status bar");
    showFpsChk_->setChecked(Prefs::get<bool>("showFps", true));
    f->addRow(showFpsChk_);
    connect(langCombo_, &QComboBox::activated, this, [this](int i) {
        const QString l = langCombo_->itemData(i).toString();
        Prefs::set("lang", l);
        applyLanguage(l);
    });
    connect(sdkBtn, &QPushButton::clicked, this, &MainWindow::pickSdk);
    connect(showFpsChk_, &QCheckBox::clicked, this, [this](bool on) {
        Prefs::set("showFps", on);
        fpsLabel_->setVisible(on);
    });
    addTab(general, "General");

    // ---- Graphics
    QWidget* gfx = formTab(&f);
    profileCombo_ = new QComboBox;
    fillCombo(profileCombo_, {{"Automatic (recommended)", QVariant(0)}, {"Low", QVariant(1)}, {"Medium", QVariant(2)}, {"High", QVariant(3)}, {"Ultra", QVariant(4)}});
    selectData(profileCombo_, Prefs::get<int>("profile", 0));
    f->addRow(label("Graphics profile"), profileCombo_);
    gpuCombo_ = new QComboBox;
    fillCombo(gpuCombo_, {{"Profile default", QVariant(QString(""))}, {"Hardware (host GPU)", QVariant(QString("host"))}, {"Automatic", QVariant(QString("auto"))},
                          {"ANGLE (Direct3D)", QVariant(QString("angle_indirect"))}, {"Software (SwiftShader)", QVariant(QString("swiftshader_indirect"))}});
    selectData(gpuCombo_, Prefs::get<QString>("gpu", QString()));
    f->addRow(label("Rendering mode"), gpuCombo_);
    f->addRow(label("Changes apply the next time Android starts. Without hardware acceleration, software rendering is used automatically.", "sub"));
    connect(profileCombo_, &QComboBox::activated, this, [this](int i) {
        Prefs::set("profile", profileCombo_->itemData(i).toInt());
        showHost();
    });
    connect(gpuCombo_, &QComboBox::activated, this, [this](int i) {
        Prefs::set("gpu", gpuCombo_->itemData(i).toString());
        showHost();
    });
    addTab(gfx, "Graphics");

    // ---- Performance
    QWidget* perf = formTab(&f);
    ramSpin_ = new QSpinBox;
    ramSpin_->setRange(0, 65536);
    ramSpin_->setSingleStep(512);
    ramSpin_->setSuffix(" MB");
    ramSpin_->setValue(Prefs::get<int>("ramMB", 0));
    reg([this] { ramSpin_->setSpecialValueText(I18n::t("Automatic")); });
    coresSpin_ = new QSpinBox;
    coresSpin_->setRange(0, 64);
    coresSpin_->setValue(Prefs::get<int>("cores", 0));
    reg([this] { coresSpin_->setSpecialValueText(I18n::t("Automatic")); });
    pauseMinChk_ = T(new QCheckBox, "Pause FPS monitoring while minimized (saves CPU)");
    pauseMinChk_->setChecked(Prefs::get<bool>("pauseMin", true));
    f->addRow(label("Android RAM"), ramSpin_);
    f->addRow(label("CPU cores"), coresSpin_);
    f->addRow(pauseMinChk_);
    f->addRow(label("Changes apply the next time Android starts.", "sub"));
    connect(ramSpin_, &QSpinBox::editingFinished, this, [this] { Prefs::set("ramMB", ramSpin_->value()); showHost(); });
    connect(coresSpin_, &QSpinBox::editingFinished, this, [this] { Prefs::set("cores", coresSpin_->value()); showHost(); });
    connect(pauseMinChk_, &QCheckBox::clicked, this, [](bool on) { Prefs::set("pauseMin", on); });
    addTab(perf, "Performance");

    // ---- Storage
    QWidget* sto = formTab(&f);
    avdHomeEdit_ = new QLineEdit(em_.avdHome());
    avdHomeEdit_->setReadOnly(true);
    reg([this] { avdHomeEdit_->setPlaceholderText(I18n::t("Default (user profile)")); });
    auto* browse = button("Browse...");
    auto* reset = button("Default");
    auto* sr2 = new QHBoxLayout;
    sr2->addWidget(avdHomeEdit_, 1);
    sr2->addWidget(browse);
    sr2->addWidget(reset);
    f->addRow(label("Virtual device folder"), sr2);
    f->addRow(label("Devices and their data (apps, files, settings) live in this folder and are never deleted automatically. Existing devices stay in the old folder; new devices are created here.", "sub"));
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, I18n::t("Virtual device folder"), em_.avdHome());
        if (d.isEmpty()) return;
        em_.setAvdHome(d);
        avdHomeEdit_->setText(d);
        refreshAvds();
    });
    connect(reset, &QPushButton::clicked, this, [this] {
        em_.setAvdHome(QString());
        avdHomeEdit_->clear();
        refreshAvds();
    });
    addTab(sto, "Storage");

    // ---- Network
    QWidget* net = formTab(&f);
    netSpeed_ = new QComboBox;
    fillCombo(netSpeed_, {{"Full speed", QVariant(QString("full"))}, {"LTE", QVariant(QString("lte"))}, {"HSDPA", QVariant(QString("hsdpa"))}, {"UMTS", QVariant(QString("umts"))}, {"EDGE", QVariant(QString("edge"))}, {"GPRS", QVariant(QString("gprs"))}});
    selectData(netSpeed_, Prefs::get<QString>("netSpeed", "full"));
    netDelay_ = new QComboBox;
    fillCombo(netDelay_, {{"No delay", QVariant(QString("none"))}, {"UMTS", QVariant(QString("umts"))}, {"EDGE", QVariant(QString("edge"))}, {"GPRS", QVariant(QString("gprs"))}});
    selectData(netDelay_, Prefs::get<QString>("netDelay", "none"));
    f->addRow(label("Network speed"), netSpeed_);
    f->addRow(label("Network latency"), netDelay_);
    f->addRow(label("Changes apply the next time Android starts.", "sub"));
    connect(netSpeed_, &QComboBox::activated, this, [this](int i) { Prefs::set("netSpeed", netSpeed_->itemData(i).toString()); });
    connect(netDelay_, &QComboBox::activated, this, [this](int i) { Prefs::set("netDelay", netDelay_->itemData(i).toString()); });
    addTab(net, "Network");

    // ---- Appearance
    QWidget* app = formTab(&f);
    themeCombo_ = new QComboBox;
    fillCombo(themeCombo_, {{"Follow Windows", QVariant(0)}, {"Dark", QVariant(1)}, {"Light", QVariant(2)}});
    selectData(themeCombo_, Prefs::get<int>("theme", 0));
    f->addRow(label("Theme"), themeCombo_);
    auto* accBtn = button("Choose accent color");
    auto* accReset = button("Default");
    auto* ar = new QHBoxLayout;
    ar->addWidget(accBtn);
    ar->addWidget(accReset);
    ar->addStretch();
    f->addRow(label("Accent color"), ar);
    glass_ = new QSlider(Qt::Horizontal);
    glass_->setRange(0, 100);
    glass_->setValue(Prefs::get<int>("glass", 60));
    f->addRow(label("Glass opacity"), glass_);
    connect(themeCombo_, &QComboBox::activated, this, [this](int i) {
        Prefs::set("theme", themeCombo_->itemData(i).toInt());
        applyTheme();
    });
    connect(accBtn, &QPushButton::clicked, this, [this] {
        const QColor c = QColorDialog::getColor(QColor(Prefs::get<QString>("accent", "#6C7BFF")), this, I18n::t("Accent color"));
        if (!c.isValid()) return;
        Prefs::set("accent", c.name());
        applyTheme();
    });
    connect(accReset, &QPushButton::clicked, this, [this] { Prefs::set("accent", QString("#6C7BFF")); applyTheme(); });
    connect(glass_, &QSlider::sliderReleased, this, [this] { Prefs::set("glass", glass_->value()); applyTheme(); });
    connect(glass_, &QSlider::valueChanged, this, [this](int v) {
        if (glass_->isSliderDown()) return;       // while dragging, apply on release (full re-style is heavy)
        Prefs::set("glass", v);
        applyTheme();
    });
    addTab(app, "Appearance");

    // ---- Advanced
    QWidget* adv = formTab(&f);
    extraEdit_ = new QLineEdit(Prefs::get<QString>("extraArgs", QString()));
    extraEdit_->setPlaceholderText("-no-snapshot-load");
    f->addRow(label("Extra emulator arguments"), extraEdit_);
    auto* logsBtn = button("Open logs folder");
    auto* resetAll = button("Reset all NOVEXA settings", "danger");
    auto* ar2 = new QHBoxLayout;
    ar2->addWidget(logsBtn);
    ar2->addWidget(resetAll);
    ar2->addStretch();
    f->addRow(ar2);
    connect(extraEdit_, &QLineEdit::editingFinished, this, [this] { Prefs::set("extraArgs", extraEdit_->text()); });
    connect(logsBtn, &QPushButton::clicked, this, [] {
        const QString d = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/logs";
        QDir().mkpath(d);
        QDesktopServices::openUrl(QUrl::fromLocalFile(d));
    });
    connect(resetAll, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, "NOVEXA", I18n::t("Reset every NOVEXA setting? Your Android devices and data are not touched.")) != QMessageBox::Yes) return;
        Prefs::store().clear();
        QMessageBox::information(this, "NOVEXA", I18n::t("Settings were reset. Restart NOVEXA to apply."));
    });
    addTab(adv, "Advanced");

    // ---- About
    QWidget* about = formTab(&f);
    f->addRow(label("Product"), new QLabel("NOVEXA"));
    f->addRow(label("Coder"), new QLabel("Fahim Yaqoobi"));
    auto* site = new QLabel("<a href=\"https://fahim-yaqoobi.ir\">fahim-yaqoobi.ir</a>");
    site->setOpenExternalLinks(true);
    f->addRow(label("Website"), site);
    f->addRow(label("Version"), new QLabel(QString(NOVEXA_VERSION)));
    f->addRow(label("Runs the official Android Emulator (QEMU) with an Android 16 (AOSP) system image.", "sub"));
    addTab(about, "About");

    extraEdit_->setText(Prefs::get<QString>("extraArgs", QString()));
    return makePage("Emulator settings", "Configure NOVEXA itself", setTabs_, false);
}

// Pages that talk to the running Android: Apps, Files, Android settings.
#include "MainWindow.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QStatusBar>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include "core/AdbClient.h"

static QString humanSize(qint64 b) {
    const char* u[] = {"B", "KB", "MB", "GB"};
    double v = double(b);
    int i = 0;
    while (v >= 1024 && i < 3) { v /= 1024; ++i; }
    return QString::number(v, 'f', i ? 1 : 0) + " " + u[i];
}

// ------------------------------------------------------------------ Apps
QWidget* MainWindow::buildApps() {
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    v->addWidget(label("Drop APK files anywhere in this window, or press Install. For Split APKs select all parts together."));
    appList_ = new QListWidget;
    v->addWidget(appList_, 1);
    appInfo_ = new QLabel;
    appInfo_->setObjectName("sub");
    appInfo_->setWordWrap(true);
    v->addWidget(appInfo_);
    auto* r = new QHBoxLayout;
    auto* inst = button("Install APK", "primary");
    auto* un = button("Uninstall");
    auto* rf = button("Refresh");
    r->addWidget(inst); r->addWidget(un); r->addWidget(rf);
    v->addLayout(r);

    connect(inst, &QPushButton::clicked, this, [this] {
        QStringList f = QFileDialog::getOpenFileNames(this, I18n::t("Select APK"), {}, "APK (*.apk)");
        if (!f.isEmpty()) installApks(f);
    });
    connect(un, &QPushButton::clicked, this, [this] {
        auto* it = appList_->currentItem();
        if (!it) return;
        const QString pkg = it->text();
        if (QMessageBox::question(this, "NOVEXA", I18n::t("Uninstall %1?").arg(pkg)) != QMessageBox::Yes) return;
        async([pkg] { return AdbClient::uninstall(pkg); }, [this, pkg](CmdResult r) {
            log(r.ok ? I18n::t("%1 was uninstalled.").arg(pkg) : I18n::t("Uninstall failed: ") + r.out + r.err);
            refreshApps();
        });
    });
    connect(rf, &QPushButton::clicked, this, &MainWindow::refreshApps);
    connect(appList_, &QListWidget::currentTextChanged, this, [this](const QString& pkg) {
        if (pkg.isEmpty()) return;
        async([pkg] { return AdbClient::packageInfo(pkg); }, [this](QString s) { appInfo_->setText(s); });
    });
    return makePage("Apps", "Install, remove and inspect applications", w, true);
}

void MainWindow::refreshApps() {
    if (!booted_) return;
    async([] { return AdbClient::thirdPartyPackages(); }, [this](QStringList l) {
        appList_->clear();
        appList_->addItems(l);
    });
}

void MainWindow::installApks(const QStringList& apks) {
    if (!booted_) { QMessageBox::information(this, "NOVEXA", I18n::t("Start Android first.")); return; }
    log("Installing: " + apks.join(", "));
    statusBar()->showMessage(I18n::t("Installing..."));
    async([apks] { return AdbClient::install(apks); }, [this](CmdResult r) {
        const QString all = r.out + r.err;
        const bool ok = r.ok && all.contains("Success");
        QString msg = ok ? I18n::t("Installation succeeded.") : AdbClient::explainInstallError(all);
        log(msg);
        statusBar()->showMessage(msg, 8000);
        if (!ok) QMessageBox::warning(this, I18n::t("Installation error"), msg);
        refreshApps();
    });
}

void MainWindow::dragEnterEvent(QDragEnterEvent* e) {
    if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* e) {
    QStringList apks;
    for (const QUrl& u : e->mimeData()->urls())
        if (u.toLocalFile().endsWith(".apk", Qt::CaseInsensitive)) apks << u.toLocalFile();
    if (apks.isEmpty()) { log(I18n::t("Only .apk files are supported (XAPK/APKS not yet).")); return; }
    installApks(apks);
}

// ------------------------------------------------------------------ Files
QWidget* MainWindow::buildFiles() {
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    auto* top = new QHBoxLayout;
    auto* up = new QPushButton("↑");
    up->setMaximumWidth(44);
    pathEdit_ = new QLineEdit("/sdcard");
    searchEdit_ = new QLineEdit;
    reg([this] { searchEdit_->setPlaceholderText(I18n::t("Search (press Enter)...")); });
    top->addWidget(up);
    top->addWidget(pathEdit_, 1);
    top->addWidget(searchEdit_);
    v->addLayout(top);

    fileTree_ = new QTreeWidget;
    fileTree_->setColumnCount(2);
    fileTree_->setRootIsDecorated(false);
    fileTree_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    reg([this] { fileTree_->setHeaderLabels({I18n::t("Name"), I18n::t("Size")}); });
    fileTree_->header()->setStretchLastSection(false);
    fileTree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    v->addWidget(fileTree_, 1);

    auto* r = new QHBoxLayout;
    auto* upl = button("Send from Windows", "primary");
    auto* dl = button("Save to Windows");
    auto* mk = button("New folder");
    auto* rn = button("Rename");
    auto* del = button("Delete", "danger");
    for (auto* b : {upl, dl, mk, rn, del}) r->addWidget(b);
    v->addLayout(r);

    connect(up, &QPushButton::clicked, this, [this] {
        QString p = cwd_;
        if (p.size() > 1 && p.endsWith('/')) p.chop(1);
        goTo(p.left(std::max(1, int(p.lastIndexOf('/')))));
    });
    connect(pathEdit_, &QLineEdit::returnPressed, this, [this] { goTo(pathEdit_->text()); });
    connect(searchEdit_, &QLineEdit::returnPressed, this, [this] {
        const QString t = searchEdit_->text().trimmed();
        if (t.isEmpty()) { goTo(cwd_); return; }
        const QString base = cwd_;
        async([base, t] { return AdbClient::search(base, t); }, [this](QStringList l) {
            fileTree_->clear();
            for (const QString& p : l) {
                auto* it = new QTreeWidgetItem(QStringList{p, QString()});
                it->setData(0, Qt::UserRole, p);
                it->setData(0, Qt::UserRole + 1, false);
                fileTree_->addTopLevelItem(it);
            }
        });
    });
    connect(fileTree_, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* it) {
        if (it->data(0, Qt::UserRole + 1).toBool()) goTo(it->data(0, Qt::UserRole).toString());
    });
    connect(upl, &QPushButton::clicked, this, [this] {
        const QStringList f = QFileDialog::getOpenFileNames(this, I18n::t("Send to Android"));
        const QString dest = cwd_;
        for (const QString& s : f)
            async([s, dest] { return AdbClient::push(s, dest); }, [this, s](CmdResult r) {
                log(r.ok ? "Sent: " + s : "Error: " + r.out + r.err);
                goTo(cwd_);
            });
    });
    connect(dl, &QPushButton::clicked, this, [this] {
        auto sel = fileTree_->selectedItems();
        if (sel.isEmpty()) return;
        const QString d = QFileDialog::getExistingDirectory(this, I18n::t("Save to"));
        if (d.isEmpty()) return;
        for (auto* it : sel) {
            const QString rp = it->data(0, Qt::UserRole).toString();
            async([rp, d] { return AdbClient::pull(rp, d); }, [this, rp](CmdResult r) {
                log(r.ok ? "Saved: " + rp : "Error: " + r.out + r.err);
            });
        }
    });
    connect(mk, &QPushButton::clicked, this, [this] {
        bool ok = false;
        const QString n = QInputDialog::getText(this, "NOVEXA", I18n::t("Folder name:"), QLineEdit::Normal, QString(), &ok);
        if (!ok || n.isEmpty()) return;
        const QString p = cwd_ + (cwd_.endsWith('/') ? "" : "/") + n;
        async([p] { return AdbClient::mkdir(p); }, [this](CmdResult) { goTo(cwd_); });
    });
    connect(rn, &QPushButton::clicked, this, [this] {
        QString p;
        bool d = false;
        remoteSelected(&p, &d);
        if (p.isEmpty()) return;
        bool ok = false;
        const QString n = QInputDialog::getText(this, "NOVEXA", I18n::t("New name:"), QLineEdit::Normal, QFileInfo(p).fileName(), &ok);
        if (!ok || n.isEmpty()) return;
        const QString np = p.left(p.lastIndexOf('/') + 1) + n;
        async([p, np] { return AdbClient::rename(p, np); }, [this](CmdResult) { goTo(cwd_); });
    });
    connect(del, &QPushButton::clicked, this, [this] {
        auto sel = fileTree_->selectedItems();
        if (sel.isEmpty()) return;
        if (QMessageBox::question(this, "NOVEXA", I18n::t("Delete %1 item(s)?").arg(sel.size())) != QMessageBox::Yes) return;
        QStringList ps;
        for (auto* it : sel) ps << it->data(0, Qt::UserRole).toString();
        async([ps] { for (const QString& p : ps) AdbClient::remove(p); return true; }, [this](bool) { goTo(cwd_); });
    });
    return makePage("Files", "Browse the Android storage and move files between Windows and Android", w, true);
}

void MainWindow::remoteSelected(QString* path, bool* isDir) const {
    auto sel = fileTree_->selectedItems();
    if (sel.isEmpty()) { path->clear(); return; }
    *path = sel.first()->data(0, Qt::UserRole).toString();
    *isDir = sel.first()->data(0, Qt::UserRole + 1).toBool();
}

void MainWindow::goTo(const QString& path) {
    if (!booted_) return;
    const QString p = path.trimmed().isEmpty() ? QString("/sdcard") : path.trimmed();
    async([p] {
              QString err;
              auto l = AdbClient::listDir(p, &err);
              return QPair<QList<FileEntry>, QString>(l, err);
          },
          [this, p](QPair<QList<FileEntry>, QString> r) {
              if (!r.second.isEmpty()) { log("Error: " + r.second); return; }
              cwd_ = p;
              pathEdit_->setText(p);
              fileTree_->clear();
              const QString base = p.endsWith('/') ? p : p + "/";
              for (const FileEntry& e : r.first) {
                  auto* it = new QTreeWidgetItem(QStringList{(e.isDir ? QString("📁 ") : QString()) + e.name,
                                                             e.isDir ? QString() : humanSize(e.size)});
                  it->setData(0, Qt::UserRole, base + e.name);
                  it->setData(0, Qt::UserRole + 1, e.isDir);
                  fileTree_->addTopLevelItem(it);
              }
          });
}

// ------------------------------------------------------------------ Android settings
void MainWindow::runShell(const QString& cmd, const QString& okMsg) {
    async([cmd] { return AdbClient::shell(cmd); }, [this, okMsg](CmdResult r) {
        log(r.ok ? okMsg : "Error: " + r.out + r.err);
    });
}

QWidget* MainWindow::buildAndroidSettings() {
    QVBoxLayout* cl;
    auto* card = makeCard(&cl);
    auto* f = new QFormLayout;
    f->setHorizontalSpacing(18);
    f->setVerticalSpacing(14);
    cl->addLayout(f);

    brightness_ = new QSlider(Qt::Horizontal);
    brightness_->setRange(0, 255);
    brightness_->setValue(128);
    auto* bBtn = button("Apply");
    auto* br = new QHBoxLayout;
    br->addWidget(brightness_, 1);
    br->addWidget(bBtn);
    f->addRow(label("Brightness"), br);
    connect(bBtn, &QPushButton::clicked, this, [this] {
        runShell(QString("settings put system screen_brightness_mode 0; settings put system screen_brightness %1")
                     .arg(brightness_->value()), I18n::t("Brightness changed."));
    });

    wSpin_ = new QSpinBox; wSpin_->setRange(320, 4096); wSpin_->setValue(1080);
    hSpin_ = new QSpinBox; hSpin_->setRange(320, 4096); hSpin_->setValue(2400);
    auto* rBtn = button("Apply");
    auto* rReset = button("Reset");
    auto* rr = new QHBoxLayout;
    rr->addWidget(wSpin_); rr->addWidget(new QLabel("×")); rr->addWidget(hSpin_);
    rr->addWidget(rBtn); rr->addWidget(rReset);
    f->addRow(label("Resolution"), rr);
    connect(rBtn, &QPushButton::clicked, this, [this] {
        runShell(QString("wm size %1x%2").arg(wSpin_->value()).arg(hSpin_->value()), I18n::t("Resolution changed."));
    });
    connect(rReset, &QPushButton::clicked, this, [this] { runShell("wm size reset", I18n::t("Resolution reset.")); });

    dpiSpin_ = new QSpinBox; dpiSpin_->setRange(120, 640); dpiSpin_->setValue(420);
    auto* dBtn = button("Apply");
    auto* dReset = button("Reset");
    auto* dr = new QHBoxLayout;
    dr->addWidget(dpiSpin_, 1); dr->addWidget(dBtn); dr->addWidget(dReset);
    f->addRow(label("DPI"), dr);
    connect(dBtn, &QPushButton::clicked, this, [this] {
        runShell(QString("wm density %1").arg(dpiSpin_->value()), I18n::t("DPI changed."));
    });
    connect(dReset, &QPushButton::clicked, this, [this] { runShell("wm density reset", I18n::t("DPI reset.")); });

    orient_ = new QComboBox;
    fillCombo(orient_, {{"Portrait", QVariant(0)}, {"Landscape", QVariant(1)}});
    connect(orient_, &QComboBox::activated, this, [this](int i) {
        runShell(QString("settings put system accelerometer_rotation 0; settings put system user_rotation %1")
                     .arg(orient_->itemData(i).toInt()), I18n::t("Orientation changed."));
    });
    f->addRow(label("Orientation"), orient_);

    dark_ = T(new QCheckBox, "Android dark mode");
    connect(dark_, &QCheckBox::clicked, this, [this](bool on) {
        runShell(QString("cmd uimode night %1").arg(on ? "yes" : "no"), I18n::t("Theme changed."));
    });
    f->addRow(dark_);
    wifi_ = T(new QCheckBox, "Wi-Fi");
    wifi_->setChecked(true);
    connect(wifi_, &QCheckBox::clicked, this, [this](bool on) {
        runShell(QString("svc wifi %1").arg(on ? "enable" : "disable"), I18n::t("Wi-Fi changed."));
    });
    f->addRow(wifi_);
    cl->addStretch();
    return makePage("Android settings", "Changes are applied to the running Android system", card, true);
}

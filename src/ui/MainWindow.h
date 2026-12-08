#pragma once
#include <functional>
#include <utility>
#include <vector>
#include <QAbstractButton>
#include <QFutureWatcher>
#include <QLabel>
#include <QMainWindow>
#include <QThread>
#include <QVariant>
#include <QtConcurrent>
#include "core/EmulatorManager.h"
#include "core/FpsMonitor.h"
#include "core/I18n.h"
#include "core/SystemInfo.h"
#include "ui/Widgets.h"

class QCheckBox; class QComboBox; class QFrame; class QLineEdit; class QListWidget;
class QPlainTextEdit; class QPushButton; class QSlider; class QSpinBox; class QTabWidget;
class QTreeWidget; class QVBoxLayout;

namespace detail {
inline void setTxt(QLabel* w, const QString& s) { w->setText(s); }
inline void setTxt(QAbstractButton* w, const QString& s) { w->setText(s); }
}

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();
    ~MainWindow() override;

protected:
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dropEvent(QDropEvent* e) override;
    void closeEvent(QCloseEvent* e) override;
    void changeEvent(QEvent* e) override;
    void showEvent(QShowEvent* e) override;

private:
    enum class State { Off, Booting, Ready, Stopping };

    // run f() on a worker thread, deliver the result to cb() on the UI thread
    template <class F, class C> void async(F f, C cb) {
        using R = decltype(f());
        auto* w = new QFutureWatcher<R>(this);
        connect(w, &QFutureWatcher<R>::finished, this, [w, cb] { cb(w->result()); w->deleteLater(); });
        w->setFuture(QtConcurrent::run(f));
    }
    // translatable text: runs now and again whenever the language changes
    void reg(std::function<void()> f) { f(); retr_.push_back(std::move(f)); }
    template <class W> W* T(W* w, const char* key) {
        reg([w, key] { detail::setTxt(w, I18n::t(key)); });
        return w;
    }
    QPushButton* button(const char* key, const char* kind = nullptr);
    QLabel* label(const char* key, const char* objectName = nullptr);
    void fillCombo(QComboBox* c, std::vector<std::pair<const char*, QVariant>> items);
    QWidget* makePage(const char* titleKey, const char* subKey, QWidget* content, bool needsAndroid);

    QWidget* buildDashboard();
    QWidget* buildApps();
    QWidget* buildFiles();
    QWidget* buildAndroidSettings();
    QWidget* buildEmuSettings();
    QWidget* buildLog();

    void log(const QString& s);
    void setState(State s);
    void refreshHost();
    void showHost();
    void refreshAvds();
    void pickSdk();
    Profile currentProfile() const;
    QStringList emulatorExtraArgs() const;
    void applyLanguage(const QString& lang);
    void applyTheme();
    void onStart();
    void onStop();
    void onRestart();
    void installApks(const QStringList& apks);
    void refreshApps();
    void goTo(const QString& path);
    void remoteSelected(QString* path, bool* isDir) const;
    void runShell(const QString& cmd, const QString& okMsg);

    EmulatorManager em_;
    HostInfo host_;
    bool hostReady_ = false;
    QThread fpsThread_;
    FpsMonitor* fps_ = nullptr;
    State state_ = State::Off;
    bool booted_ = false, restarting_ = false, stopping_ = false;
    int stopSeq_ = 0;
    QString cwd_ = "/sdcard";
    std::vector<std::function<void()>> retr_;
    std::vector<QWidget*> gated_;
    std::vector<QLabel*> hints_;

    QListWidget* nav_ = nullptr;
    FadeStack* stack_ = nullptr;
    QPlainTextEdit* logView_ = nullptr;
    StatusPill* pill_ = nullptr;
    QFrame* setupCard_ = nullptr;
    QLabel *fpsLabel_ = nullptr, *bigFps_ = nullptr, *fpsPkg_ = nullptr;
    QLabel *hostLabel_ = nullptr, *profLabel_ = nullptr, *sdkLabel_ = nullptr;
    QComboBox* avdCombo_ = nullptr;
    QPushButton *startBtn_ = nullptr, *stopBtn_ = nullptr, *restartBtn_ = nullptr;
    // apps / files
    QListWidget* appList_ = nullptr;
    QLabel* appInfo_ = nullptr;
    QLineEdit *pathEdit_ = nullptr, *searchEdit_ = nullptr;
    QTreeWidget* fileTree_ = nullptr;
    // android settings
    QSlider* brightness_ = nullptr;
    QSpinBox *wSpin_ = nullptr, *hSpin_ = nullptr, *dpiSpin_ = nullptr;
    QComboBox* orient_ = nullptr;
    QCheckBox *dark_ = nullptr, *wifi_ = nullptr;
    // emulator settings
    QTabWidget* setTabs_ = nullptr;
    QComboBox *langCombo_ = nullptr, *themeCombo_ = nullptr, *profileCombo_ = nullptr, *gpuCombo_ = nullptr;
    QComboBox *netSpeed_ = nullptr, *netDelay_ = nullptr;
    QSpinBox *ramSpin_ = nullptr, *coresSpin_ = nullptr;
    QSlider* glass_ = nullptr;
    QLineEdit *extraEdit_ = nullptr, *avdHomeEdit_ = nullptr;
    QCheckBox *showFpsChk_ = nullptr, *pauseMinChk_ = nullptr;
};

#include "Theme.h"
#include <QApplication>
#include <QGuiApplication>
#include <QPalette>
#include <QStyleHints>
#include <QWidget>
#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#endif

bool Theme::isDark(int mode) {
    if (mode == 1) return true;
    if (mode == 2) return false;
    return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
}

static QString rgba(const QColor& c, double a) {
    return QString("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(a, 0, 'f', 2);
}

void Theme::applyTitleBar(QWidget* w, bool dark) {
#ifdef Q_OS_WIN
    HWND h = reinterpret_cast<HWND>(w->winId());
    BOOL v = dark ? TRUE : FALSE;
    DwmSetWindowAttribute(h, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &v, sizeof(v));
#else
    Q_UNUSED(w); Q_UNUSED(dark);
#endif
}

void Theme::apply(int mode, const QColor& accentIn, int glass) {
    const bool dark = isDark(mode);
    const QColor accent = accentIn.isValid() ? accentIn : QColor("#6C7BFF");
    const double g = qBound(0, glass, 100) / 100.0;

    QString bg1, bg2, text, sub, popup;
    QString card, border, input, btn, btnH, hover, side, scroll, dis;
    if (dark) {
        bg1 = "#0A0F24"; bg2 = "#1D1445"; text = "#EAEEFB"; sub = "#98A2C3"; popup = "#171C36";
        card = rgba(QColor(255, 255, 255), 0.03 + 0.11 * g); border = rgba(QColor(255, 255, 255), 0.10);
        input = rgba(QColor(255, 255, 255), 0.07); btn = rgba(QColor(255, 255, 255), 0.08);
        btnH = rgba(QColor(255, 255, 255), 0.15); hover = rgba(QColor(255, 255, 255), 0.07);
        side = "rgba(6,9,24,0.45)"; scroll = rgba(QColor(255, 255, 255), 0.25); dis = rgba(QColor(255, 255, 255), 0.05);
    } else {
        bg1 = "#E8EEFF"; bg2 = "#F4E8FF"; text = "#141A33"; sub = "#5B6485"; popup = "#FFFFFF";
        card = rgba(QColor(255, 255, 255), 0.30 + 0.50 * g); border = rgba(QColor(20, 26, 51), 0.08);
        input = rgba(QColor(255, 255, 255), 0.75); btn = rgba(QColor(255, 255, 255), 0.65);
        btnH = rgba(QColor(255, 255, 255), 0.95); hover = rgba(QColor(20, 26, 51), 0.06);
        side = "rgba(255,255,255,0.45)"; scroll = rgba(QColor(20, 26, 51), 0.25); dis = rgba(QColor(20, 26, 51), 0.05);
    }

    QString q = QStringLiteral(R"QSS(
QWidget { color:@TEXT@; font-size:13px; }
QWidget:disabled { color:@SUB@; }
QMainWindow { background:qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 @BG1@, stop:1 @BG2@); }
QDialog, QMessageBox, QInputDialog, QColorDialog, QFileDialog { background:@BG1@; }
QToolTip { background:@POPUP@; color:@TEXT@; border:1px solid @BORDER@; padding:4px 8px; }
QLabel { background:transparent; }
QLabel#h1 { font-size:24px; font-weight:700; }
QLabel#h2 { font-size:15px; font-weight:600; }
QLabel#sub { color:@SUB@; }
QLabel#warn { color:#F5B83D; }
QLabel#big { font-size:54px; font-weight:700; color:@ACC@; }
QLabel#logo { font-size:24px; font-weight:800; color:@ACC@; }
QFrame#sidebar { background:@SIDE@; border:none; }
QFrame#card { background:@CARD@; border:1px solid @BORDER@; border-radius:16px; }
QListWidget#nav { background:transparent; border:none; outline:0; padding:0; }
QListWidget#nav::item { padding:12px 14px; margin:3px 10px; border-radius:12px; color:@SUB@; }
QListWidget#nav::item:hover { background:@HOVER@; }
QListWidget#nav::item:selected { background:@ACCS@; color:@TEXT@; }
QPushButton { background:@BTN@; border:1px solid @BORDER@; border-radius:10px; padding:8px 16px; }
QPushButton:hover { background:@BTNH@; }
QPushButton:pressed { background:@ACCS@; }
QPushButton:disabled { background:@DIS@; color:@SUB@; }
QPushButton[kind="primary"] { background:@ACC@; border:none; color:white; font-weight:600; }
QPushButton[kind="primary"]:hover { background:@ACCH@; }
QPushButton[kind="primary"]:disabled { background:@DIS@; color:@SUB@; }
QPushButton[kind="danger"] { background:#E5484D; border:none; color:white; font-weight:600; }
QPushButton[kind="danger"]:hover { background:#F0656A; }
QPushButton[kind="danger"]:disabled { background:@DIS@; color:@SUB@; }
QLineEdit, QSpinBox, QComboBox, QPlainTextEdit, QTreeWidget, QListWidget { background:@INPUT@; border:1px solid @BORDER@; border-radius:10px; padding:6px 10px; selection-background-color:@ACC@; selection-color:white; }
QListWidget#nav { background:transparent; border:none; padding:0; }
QTreeWidget::item { padding:5px 2px; }
QTreeWidget::item:selected, QListWidget::item:selected { background:@ACCS@; color:@TEXT@; }
QHeaderView::section { background:transparent; border:none; padding:6px; color:@SUB@; }
QComboBox::drop-down { border:none; width:24px; }
QComboBox QAbstractItemView { background:@POPUP@; border:1px solid @BORDER@; selection-background-color:@ACC@; selection-color:white; outline:0; }
QSlider::groove:horizontal { height:6px; border-radius:3px; background:@INPUT@; }
QSlider::sub-page:horizontal { background:@ACC@; border-radius:3px; }
QSlider::handle:horizontal { background:white; width:16px; height:16px; margin:-6px 0; border-radius:8px; border:2px solid @ACC@; }
QCheckBox { spacing:8px; }
QCheckBox::indicator { width:18px; height:18px; border-radius:5px; border:1px solid @BORDER@; background:@INPUT@; }
QCheckBox::indicator:checked { background:@ACC@; border-color:@ACC@; }
QScrollBar:vertical { background:transparent; width:10px; margin:2px; }
QScrollBar::handle:vertical { background:@SCROLL@; border-radius:4px; min-height:30px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
QScrollBar:horizontal { background:transparent; height:10px; margin:2px; }
QScrollBar::handle:horizontal { background:@SCROLL@; border-radius:4px; min-width:30px; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width:0; }
QTabWidget::pane { border:none; }
QTabBar::tab { padding:8px 14px; margin:2px; border-radius:10px; color:@SUB@; }
QTabBar::tab:hover { background:@HOVER@; }
QTabBar::tab:selected { background:@ACCS@; color:@TEXT@; }
QStatusBar { background:transparent; }
QStatusBar QLabel { color:@SUB@; }
)QSS");

    const QList<QPair<QString, QString>> tokens = {
        {"@TEXT@", text}, {"@SUB@", sub}, {"@BG1@", bg1}, {"@BG2@", bg2}, {"@POPUP@", popup},
        {"@CARD@", card}, {"@BORDER@", border}, {"@INPUT@", input}, {"@BTNH@", btnH}, {"@BTN@", btn},
        {"@HOVER@", hover}, {"@SIDE@", side}, {"@SCROLL@", scroll}, {"@DIS@", dis},
        {"@ACCS@", rgba(accent, 0.28)}, {"@ACCH@", accent.lighter(118).name()}, {"@ACC@", accent.name()}};
    for (const auto& t : tokens) q.replace(t.first, t.second);

    QPalette p;
    p.setColor(QPalette::Window, QColor(bg1));
    p.setColor(QPalette::WindowText, QColor(text));
    p.setColor(QPalette::Base, QColor(popup));
    p.setColor(QPalette::AlternateBase, QColor(bg2));
    p.setColor(QPalette::Text, QColor(text));
    p.setColor(QPalette::Button, QColor(popup));
    p.setColor(QPalette::ButtonText, QColor(text));
    p.setColor(QPalette::ToolTipBase, QColor(popup));
    p.setColor(QPalette::ToolTipText, QColor(text));
    p.setColor(QPalette::PlaceholderText, QColor(sub));
    p.setColor(QPalette::Highlight, accent);
    p.setColor(QPalette::HighlightedText, Qt::white);
    qApp->setPalette(p);
    qApp->setStyleSheet(q);
}

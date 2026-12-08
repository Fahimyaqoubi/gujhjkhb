#include "Widgets.h"
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QLinearGradient>
#include <QPainter>
#include <QPixmap>
#include <QPropertyAnimation>
#include <QVBoxLayout>

StatusPill::StatusPill(QWidget* parent) : QWidget(parent) {
    anim_ = new QVariantAnimation(this);
    anim_->setStartValue(0.0);
    anim_->setEndValue(1.0);
    anim_->setDuration(1200);
    anim_->setLoopCount(-1);
    connect(anim_, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        phase_ = v.toDouble();
        update();
    });
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void StatusPill::set(Kind k, const QString& text) {
    kind_ = k;
    text_ = text;
    if (k == Busy) { if (anim_->state() != QAbstractAnimation::Running) anim_->start(); }   // animate only while busy: idle = zero CPU
    else { anim_->stop(); phase_ = 0; }
    updateGeometry();
    update();
}

QSize StatusPill::sizeHint() const { return QSize(fontMetrics().horizontalAdvance(text_) + 56, 34); }

void StatusPill::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QColor c = kind_ == Ready ? QColor("#3DD68C") : kind_ == Busy ? QColor("#F5B83D")
             : kind_ == Bad ? QColor("#E5484D") : QColor("#8A93AD");
    QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    QColor bg = c; bg.setAlphaF(0.14);
    QColor bd = c; bd.setAlphaF(0.45);
    p.setBrush(bg); p.setPen(bd);
    p.drawRoundedRect(r, r.height() / 2, r.height() / 2);

    const bool rtl = layoutDirection() == Qt::RightToLeft;
    const double cx = rtl ? r.right() - 18 : r.left() + 18, cy = r.center().y();
    p.setPen(Qt::NoPen);
    if (kind_ == Busy) {
        QColor halo = c; halo.setAlphaF((1.0 - phase_) * 0.5);
        p.setBrush(halo);
        double rad = 5 + 7 * phase_;
        p.drawEllipse(QPointF(cx, cy), rad, rad);
    }
    p.setBrush(c);
    p.drawEllipse(QPointF(cx, cy), 5, 5);
    p.setPen(palette().color(QPalette::WindowText));
    QRectF tr = rtl ? QRectF(r.left() + 12, r.top(), r.width() - 36, r.height())
                    : QRectF(r.left() + 32, r.top(), r.width() - 44, r.height());
    p.drawText(tr, Qt::AlignVCenter | (rtl ? Qt::AlignRight : Qt::AlignLeft), text_);
}

void FadeStack::fadeTo(int index) {
    if (index == currentIndex() || index < 0 || index >= count()) return;
    setCurrentIndex(index);
    QWidget* w = currentWidget();
    auto* eff = new QGraphicsOpacityEffect(w);
    w->setGraphicsEffect(eff);
    auto* a = new QPropertyAnimation(eff, "opacity", w);
    a->setDuration(180);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    connect(a, &QPropertyAnimation::finished, w, [w] { w->setGraphicsEffect(nullptr); });
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

QFrame* makeCard(QVBoxLayout** layout) {
    auto* c = new QFrame;
    c->setObjectName("card");
    auto* v = new QVBoxLayout(c);
    v->setContentsMargins(20, 18, 20, 18);
    v->setSpacing(12);
    if (layout) *layout = v;
    return c;
}

QIcon Brand::icon() {
    QPixmap pm(256, 256);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient g(0, 0, 256, 256);
    g.setColorAt(0, QColor("#6C7BFF"));
    g.setColorAt(1, QColor("#B66CFF"));
    p.setBrush(g); p.setPen(Qt::NoPen);
    p.drawRoundedRect(QRectF(16, 16, 224, 224), 56, 56);
    p.setPen(Qt::white);
    QFont f; f.setPixelSize(150); f.setBold(true);
    p.setFont(f);
    p.drawText(QRect(0, 0, 256, 256), Qt::AlignCenter, "N");
    return QIcon(pm);
}

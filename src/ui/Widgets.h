#pragma once
// Reusable NOVEXA widgets: animated status pill, fading page stack, glass card, brand icon.
#include <QIcon>
#include <QStackedWidget>
#include <QVariantAnimation>
#include <QWidget>

class QFrame;
class QVBoxLayout;

class StatusPill : public QWidget {
    Q_OBJECT
public:
    enum Kind { Off, Busy, Ready, Bad };
    explicit StatusPill(QWidget* parent = nullptr);
    void set(Kind k, const QString& text);
    QSize sizeHint() const override;
protected:
    void paintEvent(QPaintEvent*) override;
private:
    Kind kind_ = Off;
    QString text_;
    double phase_ = 0;
    QVariantAnimation* anim_;
};

class FadeStack : public QStackedWidget {
    Q_OBJECT
public:
    using QStackedWidget::QStackedWidget;
    void fadeTo(int index);
};

QFrame* makeCard(QVBoxLayout** layout = nullptr);   // glass card (styled by Theme)

namespace Brand { QIcon icon(); }

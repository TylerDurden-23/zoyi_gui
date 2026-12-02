#pragma once

#include <QEvent>
#include <QWidget>

// Wheel over an unfocused combo or spin box scrolls its panel instead of changing the meter.
class WheelGuard : public QObject {
public:
    using QObject::QObject;
    void guard(QWidget *w)
    {
        w->setFocusPolicy(Qt::StrongFocus);
        w->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Wheel) {
            auto *w = qobject_cast<QWidget *>(o);
            if (w && !w->hasFocus()) {
                e->ignore();
                return true;
            }
        }
        return QObject::eventFilter(o, e);
    }
};

#pragma once
#include <QtWidgets>
#include <QVariantAnimation>
#include <initializer_list>
#include "theme.h"

inline QString fmtTime(qint64 ms)
{
    if (ms < 0) ms = 0;
    const qint64 s = ms / 1000;
    const int h = int(s / 3600), m = int((s % 3600) / 60), sec = int(s % 60);
    if (h > 0)
        return QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QLatin1Char('0')).arg(sec, 2, 10, QLatin1Char('0'));
    return QStringLiteral("%1:%2").arg(m).arg(sec, 2, 10, QLatin1Char('0'));
}

// Springy easing for releases and settles.
inline QEasingCurve bounce(qreal overshoot)
{
    QEasingCurve c(QEasingCurve::OutBack);
    c.setOvershoot(overshoot);
    return c;
}

// ---------------------------------------------------------------- one animated number
class Tween : public QObject
{
    Q_OBJECT
public:
    explicit Tween(QObject* parent, qreal initial = 0.0)
        : QObject(parent), m_value(initial), m_target(initial)
    {
        m_anim = new QVariantAnimation(this);
        connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
            m_value = v.toReal();
            emit changed();
        });
    }

    qreal value()  const { return m_value; }
    qreal target() const { return m_target; }

    void set(qreal v)
    {
        m_anim->stop();
        m_value = m_target = v;
        emit changed();
    }

    void to(qreal target, int ms = 250, QEasingCurve curve = QEasingCurve::OutCubic)
    {
        m_target = target;
        m_anim->stop();
        {
            // Reconfiguring a finished animation makes Qt emit its old/new END value straight
            // away, which made panels vanish or jump before the animation had even started.
            const QSignalBlocker block(m_anim);
            m_anim->setStartValue(m_value);
            m_anim->setEndValue(target);
            m_anim->setDuration(ms);
            m_anim->setEasingCurve(curve);
            m_anim->setCurrentTime(0);
        }
        m_anim->start();
    }

signals:
    void changed();

private:
    QVariantAnimation* m_anim = nullptr;
    qreal m_value;
    qreal m_target;
};

inline void bindUpdate(QWidget* w, std::initializer_list<Tween*> tweens)
{
    for (Tween* t : tweens)
        QObject::connect(t, &Tween::changed, w, QOverload<>::of(&QWidget::update));
}

// A label styled by role ("h1", "h2", "h3", "sub", "small", "error") in the app stylesheet.
inline QLabel* roleLabel(const QString& text, const char* role, bool wrap = false)
{
    auto* l = new QLabel(text);
    l->setProperty("role", QString::fromLatin1(role));
    l->setWordWrap(wrap);
    return l;
}
inline void setRole(QWidget* w, const char* role)
{
    if (w->property("role").toString() == QLatin1String(role)) return;
    w->setProperty("role", QString::fromLatin1(role));
    w->style()->unpolish(w);
    w->style()->polish(w);
}

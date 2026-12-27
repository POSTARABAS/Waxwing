#pragma once
#include <QtWidgets>
#include <cmath>
#include <functional>
#include "motion.h"
#include "icons.h"

// ---------------------------------------------------------------- artwork
// Square, centre-cropped artwork, or a placeholder. No clipping of its own.
inline void fillPixmap(QPainter* p, const QRectF& r, const QPixmap& pm)
{
    if (!pm.isNull()) {
        const qreal w = pm.width(), h = pm.height(), side = qMin(w, h);
        p->drawPixmap(r, pm, QRectF((w - side) / 2, (h - side) / 2, side, side));
        return;
    }
    QLinearGradient g(r.topLeft(), r.bottomRight());
    g.setColorAt(0, Theme::mix(Theme::greyAt(0.16), Theme::accent(), 0.20));
    g.setColorAt(1, Theme::greyAt(0.10));
    p->fillRect(r, g);
    const qreal s = r.width() * 0.46;
    drawIcon(*p, QRectF(r.center().x() - s / 2, r.center().y() - s / 2, s, s), Ico::Note, Theme::fgA(110));
}
inline void drawCover(QPainter* p, const QRectF& r, const QPixmap& pm, qreal radius)
{
    p->save();
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath path;
    path.addRoundedRect(r, radius, radius);
    p->setClipPath(path, Qt::IntersectClip);
    fillPixmap(p, r, pm);
    p->restore();
}
// Playlist artwork: 2x2 mosaic with 4+ covers, one cover with 1-3, a placeholder with none.
inline void fillMosaic(QPainter* p, const QRectF& r, const QVector<QPixmap>& pms)
{
    if (pms.size() >= 4) {
        const qreal hw = r.width() / 2.0, hh = r.height() / 2.0;
        for (int i = 0; i < 4; ++i)
            fillPixmap(p, QRectF(r.left() + (i % 2) * hw, r.top() + (i / 2) * hh, hw, hh), pms[i]);
    } else {
        fillPixmap(p, r, pms.isEmpty() ? QPixmap() : pms.first());
    }
}
inline void drawPlaylistCover(QPainter* p, const QRectF& r, const QVector<QPixmap>& pms, qreal radius)
{
    p->save();
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath path;
    path.addRoundedRect(r, radius, radius);
    p->setClipPath(path, Qt::IntersectClip);
    fillMosaic(p, r, pms);
    p->restore();
}
// A vinyl record with a picture as its label.
inline void drawRecord(QPainter* p, const QPointF& c, qreal radius, const QPixmap& label, qreal angle)
{
    p->save();
    p->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p->translate(c);
    p->setPen(QPen(Theme::fgA(36), 1));
    p->setBrush(QColor(0x0e, 0x0c, 0x12));
    p->drawEllipse(QPointF(0, 0), radius, radius);
    p->setBrush(Qt::NoBrush);
    for (qreal k = 0.93; k > 0.52; k -= 0.055) {
        p->setPen(QPen(QColor(255, 255, 255, 16), 1));
        p->drawEllipse(QPointF(0, 0), radius * k, radius * k);
    }
    // two fixed glints: they stay put while the record turns, like real light
    QConicalGradient sheen(0, 0, 35);
    for (int i = 0; i <= 4; ++i) sheen.setColorAt(i / 4.0, QColor(255, 255, 255, i % 2 ? 0 : 30));
    p->setPen(Qt::NoPen);
    p->setBrush(sheen);
    p->drawEllipse(QPointF(0, 0), radius * 0.96, radius * 0.96);
    p->rotate(angle);
    const qreal lr = radius * 0.46;
    QPainterPath clip;
    clip.addEllipse(QPointF(0, 0), lr, lr);
    p->save();
    p->setClipPath(clip, Qt::IntersectClip);
    if (label.isNull()) {
        p->fillPath(clip, Theme::accent());
        p->setPen(QPen(Theme::accent2(), lr * 0.16, Qt::SolidLine, Qt::RoundCap));
        p->drawArc(QRectF(-lr * 0.68, -lr * 0.68, lr * 1.36, lr * 1.36), 20 * 16, 95 * 16);
    } else {
        fillPixmap(p, QRectF(-lr, -lr, lr * 2, lr * 2), label);
    }
    p->restore();
    p->setPen(Qt::NoPen);
    p->setBrush(QColor(0x0e, 0x0c, 0x12));
    p->drawEllipse(QPointF(0, 0), radius * 0.035, radius * 0.035);
    p->restore();
}

// ---------------------------------------------------------------- icon button
class IconButton : public QAbstractButton
{
public:
    IconButton(Ico ico, int size, const QString& tip = QString(), QWidget* parent = nullptr)
        : QAbstractButton(parent), m_ico(ico)
    {
        setFixedSize(size, size);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setToolTip(tip);
        setAccessibleName(tip);
        bindUpdate(this, { &m_hover, &m_press, &m_active });
        m_spin.setInterval(16);
        connect(&m_spin, &QTimer::timeout, this, [this] { m_angle += 7; update(); });
    }
    void setActive(bool a)  { m_active.to(a ? 1.0 : 0.0, 220); }
    void setIco(Ico i)      { m_ico = i; update(); }
    void setLevel(qreal l)  { m_level = l; update(); }
    void setSpinning(bool on) { if (on) m_spin.start(); else { m_spin.stop(); m_angle = 0; update(); } }
    void setFilled(bool on) { m_filled = on; update(); }

protected:
    void enterEvent(QEnterEvent*) override { m_hover.to(1.0, 160); }
    void leaveEvent(QEvent*) override      { m_hover.to(0.0, 260); }
    void mousePressEvent(QMouseEvent* e) override
    {
        QAbstractButton::mousePressEvent(e);
        if (e->button() == Qt::LeftButton) m_press.to(0.86, 100);
    }
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        QAbstractButton::mouseReleaseEvent(e);
        m_press.to(1.0, 500, bounce(2.8));
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal d = qMin(width(), height()), hv = m_hover.value(), on = m_active.value();
        p.translate(width() / 2.0, height() / 2.0);
        p.scale(m_press.value(), m_press.value());
        p.setPen(hasFocus() ? QPen(Theme::accent(), 2) : QPen(Qt::NoPen));
        QColor bg = Theme::fgA(int((m_filled ? 20 : 0) + 26 * hv));
        if (on > 0.01) bg = Theme::mix(bg, Theme::accentA(48), on);
        p.setBrush(bg);
        p.drawEllipse(QPointF(0, 0), d / 2 - 1, d / 2 - 1);
        const QColor col = Theme::mix(Theme::mix(Theme::subtext(), Theme::fg(), m_filled ? 1.0 : hv), Theme::accent(), on);
        if (!isEnabled()) p.setOpacity(0.4);
        p.rotate(m_angle);
        const qreal s = d * 0.54;
        drawIcon(p, QRectF(-s / 2, -s / 2, s, s), m_ico, col, m_level);
    }

private:
    Ico    m_ico;
    bool   m_filled = false;
    qreal  m_level = 1.0, m_angle = 0;
    QTimer m_spin;
    Tween  m_hover{this}, m_press{this, 1.0}, m_active{this};
};

// ---------------------------------------------------------------- the big play / pause button
class PlayButton : public QAbstractButton
{
public:
    explicit PlayButton(int size, QWidget* parent = nullptr) : QAbstractButton(parent)
    {
        setFixedSize(size, size);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setAccessibleName(QStringLiteral("Play or pause"));
        bindUpdate(this, { &m_hover, &m_press, &m_morph });
    }
    void setPlaying(bool p) { m_morph.to(p ? 1.0 : 0.0, 380, QEasingCurve::OutCubic); }

protected:
    void enterEvent(QEnterEvent*) override { m_hover.to(1.0, 160); }
    void leaveEvent(QEvent*) override      { m_hover.to(0.0, 260); }
    void mousePressEvent(QMouseEvent* e) override
    {
        QAbstractButton::mousePressEvent(e);
        m_press.to(0.88, 100);
    }
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        QAbstractButton::mouseReleaseEvent(e);
        m_press.to(1.0, 560, bounce(3.0));
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal d = qMin(width(), height()), hv = m_hover.value(), m = m_morph.value();
        p.translate(width() / 2.0, height() / 2.0);
        p.scale(m_press.value() * (0.94 + 0.06 * hv), m_press.value() * (0.94 + 0.06 * hv));
        // a squircle that relaxes into a circle while music plays
        const qreal r = d / 2 - 1, rad = r * (0.66 + 0.34 * m);
        p.setPen(hasFocus() ? QPen(Theme::fg(), 2) : QPen(Qt::NoPen));
        p.setBrush(Theme::mix(Theme::accent(), Theme::accent().lighter(112), hv));
        p.drawRoundedRect(QRectF(-r, -r, 2 * r, 2 * r), rad, rad);
        const qreal k = d * 0.56;
        p.scale(k, k);
        auto L = [m](QPointF a, QPointF b) { return a + (b - a) * m; };
        QPolygonF left, right;
        left  << L({-0.26, -0.38}, {-0.30, -0.36}) << L({0.05, -0.19}, {-0.08, -0.36})
              << L({0.05,  0.19}, {-0.08,  0.36}) << L({-0.26,  0.38}, {-0.30,  0.36});
        right << L({0.05, -0.19}, {0.08, -0.36})   << L({0.36, 0.0}, {0.30, -0.36})
              << L({0.36,  0.0},  {0.30,  0.36})   << L({0.05, 0.19}, {0.08,  0.36});
        p.setPen(QPen(Theme::onAccent(), 0.06, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Theme::onAccent());
        p.drawPolygon(left);
        p.drawPolygon(right);
    }

private:
    Tween m_hover{this}, m_press{this, 1.0}, m_morph{this};
};

// ---------------------------------------------------------------- text button
class Button : public QPushButton
{
public:
    enum Style { Primary, Soft, Ghost, Danger };
    Button(const QString& text, Style style = Soft, Ico ico = Ico::None, QWidget* parent = nullptr)
        : QPushButton(text, parent), m_style(style), m_ico(ico)
    {
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setAutoDefault(false);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        bindUpdate(this, { &m_hover, &m_press });
    }
    void setButtonStyle(Style s) { m_style = s; update(); }
    QSize sizeHint() const override
    {
        const QFontMetrics fm(Theme::font(13, QFont::DemiBold));
        const int iw = m_ico == Ico::None ? 0 : (text().isEmpty() ? 16 : 24);
        return QSize(fm.horizontalAdvance(text()) + iw + 34, 36);
    }
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void enterEvent(QEnterEvent*) override { m_hover.to(1.0, 160); }
    void leaveEvent(QEvent*) override      { m_hover.to(0.0, 260); }
    void mousePressEvent(QMouseEvent* e) override { QPushButton::mousePressEvent(e); m_press.to(0.95, 90); }
    void mouseReleaseEvent(QMouseEvent* e) override { QPushButton::mouseReleaseEvent(e); m_press.to(1.0, 460, bounce(2.6)); }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const qreal hv = isEnabled() ? m_hover.value() : 0.0;
        QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        p.translate(r.center());
        p.scale(m_press.value(), m_press.value());
        p.translate(-r.center());
        QColor bg, fg = Theme::fg();
        switch (m_style) {
        case Primary: bg = Theme::mix(Theme::accent(), Theme::accent().lighter(114), hv); fg = Theme::onAccent(); break;
        case Soft:    bg = Theme::fgA(int(22 + 22 * hv)); break;
        case Ghost:   bg = Theme::fgA(int(26 * hv)); fg = Theme::mix(Theme::subtext(), Theme::fg(), hv); break;
        case Danger:  bg = Theme::mix(QColor(0xc9, 0x2f, 0x3c), QColor(0xe0, 0x45, 0x50), hv); fg = Qt::white; break;
        }
        if (isCheckable() && isChecked()) { bg = Theme::fg(); fg = Theme::bg(); }
        if (!isEnabled()) p.setOpacity(0.45);
        p.setPen(hasFocus() ? QPen(Theme::accent(), 2) : QPen(Qt::NoPen));
        p.setBrush(bg);
        p.drawRoundedRect(r, 11, 11);
        const QFont f = Theme::font(13, QFont::DemiBold);
        p.setFont(f);
        p.setPen(fg);
        const int tw = QFontMetrics(f).horizontalAdvance(text());
        const int iw = m_ico == Ico::None ? 0 : (text().isEmpty() ? 16 : 24);
        qreal x = r.center().x() - (tw + iw) / 2.0;
        if (m_ico != Ico::None) drawIcon(p, QRectF(x, r.center().y() - 8, 16, 16), m_ico, fg);
        p.drawText(QRectF(x + iw, r.top(), tw + 4, r.height()), int(Qt::AlignLeft | Qt::AlignVCenter), text());
    }

private:
    Style m_style;
    Ico   m_ico;
    Tween m_hover{this}, m_press{this, 1.0};
};

// ---------------------------------------------------------------- segmented control with a gliding pill
class Segmented : public QWidget
{
public:
    std::function<void(int)> onPick;
    Segmented(const QStringList& labels, const QVector<Ico>& icons = {}, QWidget* parent = nullptr)
        : QWidget(parent), m_labels(labels), m_icons(icons)
    {
        setCursor(Qt::PointingHandCursor);
        setMouseTracking(true);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        bindUpdate(this, { &m_pos, &m_on });
        m_on.set(1.0);
    }
    void setCurrent(int i)
    {
        if (i == m_cur) return;
        if (i < 0) m_on.to(0.0, 220);
        else {
            if (m_cur < 0) m_pos.set(i);
            else m_pos.to(i, 380, bounce(1.4));
            m_on.to(1.0, 220);
        }
        m_cur = i;
        update();
    }
    void setCompact(bool c) { if (c != m_compact) { m_compact = c; updateGeometry(); update(); } }
    QSize sizeHint() const override
    {
        int w = 8;
        for (int i = 0; i < m_labels.size(); ++i) w += cellW(i);
        return QSize(w, 40);
    }
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void mouseMoveEvent(QMouseEvent* e) override { const int h = at(e->position().x()); if (h != m_hover) { m_hover = h; update(); } }
    void leaveEvent(QEvent*) override { m_hover = -1; update(); }
    void mousePressEvent(QMouseEvent* e) override
    {
        const int i = at(e->position().x());
        if (e->button() == Qt::LeftButton && i >= 0 && onPick) onPick(i);
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(Theme::fgA(16));
        p.drawRoundedRect(QRectF(rect()), 14, 14);
        if (m_cur >= 0 || m_on.value() > 0.01) {
            const qreal pos = qBound(-0.15, m_pos.value(), m_labels.size() - 0.85);
            const int i0 = qBound(0, int(std::floor(pos)), int(m_labels.size()) - 1);
            const int i1 = qMin(i0 + 1, int(m_labels.size()) - 1);
            const qreal t = pos - i0;
            const qreal x = cellX(i0) + (i1 == i0 ? t * cellW(i0) : (cellX(i1) - cellX(i0)) * t);
            const qreal w = cellW(i0) + (cellW(i1) - cellW(i0)) * qBound(0.0, t, 1.0);
            p.setOpacity(m_on.value());
            p.setBrush(Theme::fg());
            p.drawRoundedRect(QRectF(x, 4, w, height() - 8), 10, 10);
            p.setOpacity(1);
        }
        p.setFont(Theme::font(13, QFont::DemiBold));
        for (int i = 0; i < m_labels.size(); ++i) {
            const QRectF c(cellX(i), 4, cellW(i), height() - 8);
            const QColor col = i == m_cur ? Theme::bg() : (i == m_hover ? Theme::fg() : Theme::subtext());
            p.setPen(col);
            const bool hasIco = i < m_icons.size();
            const int tw = (m_compact && hasIco) ? 0 : QFontMetrics(p.font()).horizontalAdvance(m_labels[i]);
            const int iw = hasIco ? (tw ? 23 : 16) : 0;
            const qreal x = c.center().x() - (tw + iw) / 2.0;
            if (hasIco) drawIcon(p, QRectF(x, c.center().y() - 8, 16, 16), m_icons[i], col);
            p.setPen(col);
            if (tw) p.drawText(QRectF(x + iw, c.top(), tw + 4, c.height()), int(Qt::AlignLeft | Qt::AlignVCenter), m_labels[i]);
        }
    }

private:
    int cellW(int i) const
    {
        const bool hasIco = i < m_icons.size();
        if (m_compact && hasIco) return 46;
        return QFontMetrics(Theme::font(13, QFont::DemiBold)).horizontalAdvance(m_labels[i]) + (hasIco ? 23 : 0) + 30;
    }
    int cellX(int i) const { int x = 4; for (int k = 0; k < i; ++k) x += cellW(k); return x; }
    int at(qreal x) const
    {
        for (int i = 0; i < m_labels.size(); ++i) if (x >= cellX(i) && x < cellX(i) + cellW(i)) return i;
        return -1;
    }
    QStringList  m_labels;
    QVector<Ico> m_icons;
    bool  m_compact = false;
    int   m_cur = -1, m_hover = -1;
    Tween m_pos{this}, m_on{this};
};

// ---------------------------------------------------------------- on / off switch with a label
class Toggle : public QAbstractButton
{
public:
    explicit Toggle(const QString& text, QWidget* parent = nullptr) : QAbstractButton(parent)
    {
        setText(text);
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        setMinimumHeight(34);
        bindUpdate(this, { &m_t });
        connect(this, &QAbstractButton::toggled, this, [this](bool on) { m_t.to(on ? 1.0 : 0.0, 260, bounce(1.6)); });
    }
    QSize sizeHint() const override { return QSize(320, 34); }

protected:
    void showEvent(QShowEvent* e) override { m_t.set(isChecked() ? 1.0 : 0.0); QAbstractButton::showEvent(e); }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const qreal t = m_t.value();
        const QRectF tr(1, height() / 2.0 - 11, 40, 22);
        p.setPen(hasFocus() ? QPen(Theme::fg(), 1.5) : QPen(Qt::NoPen));
        p.setBrush(Theme::mix(Theme::greyAt(0.22), Theme::accent(), t));
        p.drawRoundedRect(tr, 11, 11);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(tr.left() + 11 + 18 * t, tr.center().y()), 8, 8);
        p.setPen(Theme::fg());
        p.setFont(Theme::font(13));
        p.drawText(QRectF(52, 0, width() - 52, height()), int(Qt::AlignVCenter | Qt::TextWordWrap), text());
    }

private:
    Tween m_t{this};
};

// ---------------------------------------------------------------- slider; the seek bar ripples while playing
class SmoothSlider : public QWidget
{
    Q_OBJECT
public:
    explicit SmoothSlider(bool wave = false, QWidget* parent = nullptr) : QWidget(parent), m_wave(wave)
    {
        setFixedHeight(wave ? 26 : 20);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        bindUpdate(this, { &m_hover, &m_press, &m_amp });
        m_timer.setInterval(32);
        connect(&m_timer, &QTimer::timeout, this, [this] {
            m_phase += 0.22;
            if (m_amp.value() <= 0.001 && m_amp.target() == 0.0) m_timer.stop();
            if (isVisible()) update();
        });
    }
    qreal value() const    { return m_value; }
    bool  dragging() const { return m_drag; }
    void  setValue(qreal v)
    {
        if (m_drag) return;
        m_value = qBound<qreal>(0.0, v, 1.0);
        update();
    }
    void setAlive(bool on)
    {
        if (!m_wave) return;
        m_amp.to(on ? 1.0 : 0.0, 500, QEasingCurve::InOutQuad);
        m_timer.start();
    }

signals:
    void moved(qreal v);
    void released(qreal v);

protected:
    void enterEvent(QEnterEvent*) override { m_hover.to(1.0, 150); }
    void leaveEvent(QEvent*) override      { m_hover.to(0.0, 250); }
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() != Qt::LeftButton) return;
        m_drag = true;
        m_press.to(1.0, 140);
        setFromX(e->position().x());
        emit moved(m_value);
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        if (!m_drag) return;
        setFromX(e->position().x());
        emit moved(m_value);
    }
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        if (!m_drag) return;
        m_drag = false;
        m_press.to(0.0, 260);
        setFromX(e->position().x());
        emit released(m_value);
    }
    void wheelEvent(QWheelEvent* e) override
    {
        if (m_wave) { e->ignore(); return; }          // only the volume slider reacts to the wheel
        m_value = qBound<qreal>(0.0, m_value + (e->angleDelta().y() > 0 ? 0.05 : -0.05), 1.0);
        update();
        emit moved(m_value);
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal hot = qMax(m_hover.value(), m_press.value());
        const qreal pad = 8.0, cy = height() / 2.0, x0 = pad, x1 = width() - pad;
        const qreal xv = x0 + (x1 - x0) * m_value;
        p.setPen(QPen(Theme::fgA(48), 4, Qt::SolidLine, Qt::RoundCap));
        if (xv < x1) p.drawLine(QPointF(xv, cy), QPointF(x1, cy));
        p.setPen(QPen(Theme::accent(), 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        if (m_value > 0.0) {
            const qreal amp = 3.6 * m_amp.value() * (1.0 - m_press.value());
            QPainterPath path(QPointF(x0, cy));
            for (qreal x = x0; x < xv; x += 2.0) {
                const qreal ease = qMin(1.0, qMin(x - x0, xv - x) / 14.0);
                path.lineTo(x, cy + std::sin(x * 0.33 - m_phase) * amp * ease);
            }
            path.lineTo(xv, cy);
            p.drawPath(path);
        }
        p.setPen(Qt::NoPen);
        p.setBrush(Theme::fg());
        const qreal hh = 7 + 5 * hot;
        p.drawRoundedRect(QRectF(xv - 2.5 - hot, cy - hh, 5 + 2 * hot, hh * 2), 2.5 + hot, 2.5 + hot);
    }

private:
    void setFromX(qreal x)
    {
        m_value = qBound<qreal>(0.0, (x - 8.0) / qMax<qreal>(1.0, width() - 16.0), 1.0);
        update();
    }
    bool   m_wave;
    qreal  m_value = 0.0, m_phase = 0.0;
    bool   m_drag = false;
    QTimer m_timer;
    Tween  m_hover{this}, m_press{this}, m_amp{this};
};

// ---------------------------------------------------------------- single line label that cross-slides
class ElidedLabel : public QWidget
{
public:
    ElidedLabel(const QFont& font, const Theme::Color& color, Qt::Alignment align = Qt::AlignLeft, QWidget* parent = nullptr)
        : QWidget(parent), m_font(font), m_color(color), m_align(align)
    {
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFixedHeight(QFontMetrics(m_font).height() + 4);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        bindUpdate(this, { &m_fade });
    }
    QString text() const { return m_text; }
    // Long text steps down in size (to minPx at most) before it is cut off with an ellipsis.
    void setShrinkToFit(int minPx) { m_minPx = minPx; update(); }
    void setText(const QString& t, bool animate = true)
    {
        if (t == m_text) return;
        m_old = m_text;
        m_text = t;
        if (animate) { m_fade.set(0.0); m_fade.to(1.0, 380, QEasingCurve::OutCubic); }
        else         { m_fade.set(1.0); }
        update();
    }
    QSize sizeHint() const override        { return QSize(200, height()); }
    QSize minimumSizeHint() const override { return QSize(0, height()); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::TextAntialiasing);
        p.setPen(m_color.get());
        const qreal f = m_fade.value();
        auto draw = [&](const QString& s, qreal op, qreal dy) {
            QFont font = m_font;
            while (m_minPx > 0 && font.pixelSize() > m_minPx && QFontMetrics(font).horizontalAdvance(s) > width())
                font.setPixelSize(font.pixelSize() - 1);
            const QFontMetrics fm(font);
            p.setFont(font);
            p.setOpacity(op);
            p.drawText(QRectF(0, dy, width(), height()), int(m_align | Qt::AlignVCenter),
                       fm.elidedText(s, Qt::ElideRight, width()));
        };
        if (f < 1.0) draw(m_old, 1.0 - f, -10.0 * f);
        draw(m_text, f, 10.0 * (1.0 - f));
    }

private:
    QFont         m_font;
    Theme::Color  m_color;
    Qt::Alignment m_align;
    QString       m_text, m_old;
    Tween         m_fade{this, 1.0};
    int           m_minPx = 0;
};

// ---------------------------------------------------------------- wheel scrolling with easing
class SmoothScrollArea : public QScrollArea
{
public:
    explicit SmoothScrollArea(Qt::Orientation o = Qt::Vertical, QWidget* parent = nullptr) : QScrollArea(parent), m_o(o)
    {
        setFrameShape(QFrame::NoFrame);
        setWidgetResizable(true);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        if (o == Qt::Horizontal) setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        viewport()->setAutoFillBackground(false);
        m_anim = new QPropertyAnimation(bar(), "value", this);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
    }
    void setBody(QWidget* w)
    {
        setWidget(w);
        w->setAutoFillBackground(false);
    }
    void scrollToTop()
    {
        m_anim->stop();
        bar()->setValue(0);
    }

protected:
    void wheelEvent(QWheelEvent* e) override
    {
        QScrollBar* sb = bar();
        QPoint px = e->pixelDelta(), an = e->angleDelta();
        int delta = !px.isNull() ? (px.y() ? px.y() : px.x()) : (an.y() ? an.y() : an.x());
        if (delta == 0 || sb->maximum() == 0) { e->ignore(); return; }
        const int base = (m_anim->state() == QAbstractAnimation::Running) ? m_anim->endValue().toInt() : sb->value();
        m_anim->stop();
        m_anim->setStartValue(sb->value());
        m_anim->setEndValue(qBound(sb->minimum(), base - delta, sb->maximum()));
        m_anim->setDuration(380);
        m_anim->start();
        e->accept();
    }

private:
    QScrollBar* bar() const { return m_o == Qt::Vertical ? verticalScrollBar() : horizontalScrollBar(); }
    Qt::Orientation     m_o;
    QPropertyAnimation* m_anim = nullptr;
};

// ---------------------------------------------------------------- menu that fades in, with rounded corners
class Menu : public QMenu
{
public:
    explicit Menu(QWidget* parent = nullptr) : QMenu(parent) { style(this); }
    QMenu* submenu(const QString& title)
    {
        QMenu* m = addMenu(title);
        style(m);
        return m;
    }

private:
    static void style(QMenu* m)
    {
        m->setWindowFlags(m->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
        m->setAttribute(Qt::WA_TranslucentBackground);
        QObject::connect(m, &QMenu::aboutToShow, m, [m] {
            m->setWindowOpacity(0.0);
            auto* a = new QPropertyAnimation(m, "windowOpacity", m);
            a->setDuration(140);
            a->setEndValue(1.0);
            a->start(QAbstractAnimation::DeleteWhenStopped);
        });
    }
};

// ---------------------------------------------------------------- pages that slide + fade when swapped
class PageFade : public QWidget
{
public:
    // dir: +1 new page arrives from the right, -1 from the left, 0 rises from below
    static void run(QWidget* host, const std::function<void()>& change, int dir = 0)
    {
        if (!host->isVisible()) { change(); return; }
        const QPixmap old = host->grab();
        change();
        const QList<QWidget*> stale = host->findChildren<QWidget*>(QStringLiteral("pagefade"), Qt::FindDirectChildrenOnly);
        for (QWidget* w : stale) { w->hide(); w->deleteLater(); }
        new PageFade(host, old, dir);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        const qreal v = m_t.value();                      // 1 -> 0
        p.setOpacity(v * v);
        p.drawPixmap(QPointF(-m_dir * (1 - v) * 40, m_dir ? 0 : -(1 - v) * 18), m_old);
    }

private:
    PageFade(QWidget* host, const QPixmap& old, int dir) : QWidget(host), m_old(old), m_dir(dir)
    {
        setObjectName(QStringLiteral("pagefade"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGeometry(host->rect());
        m_t.set(1.0);
        connect(&m_t, &Tween::changed, this, [this] { update(); if (m_t.value() <= 0.001) deleteLater(); });
        show();
        raise();
        m_t.to(0.0, 280);
    }
    QPixmap m_old;
    int     m_dir;
    Tween   m_t{this};
};

// ---------------------------------------------------------------- rounded surface; optional album-art glow
class TintWidget : public QWidget
{
public:
    TintWidget(qreal strength, int radius, QWidget* parent = nullptr)
        : QWidget(parent), m_strength(strength), m_radius(radius)
    {
        m_from = m_to = Theme::defaultTint();
        bindUpdate(this, { &m_t });
    }
    void setTint(const QColor& c)
    {
        if (c == m_to) return;
        m_from = current();
        m_to = c;
        m_t.set(0.0);
        m_t.to(1.0, 900, QEasingCurve::InOutQuad);
    }
    QColor current() const { return Theme::mix(m_from, m_to, m_t.value()); }
    void setSolid(bool solid) { m_solid = solid; update(); }
    void setAlwaysTint(bool on) { m_alwaysTint = on; update(); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath path;
        path.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), m_radius, m_radius);
        const qreal pa = m_solid ? 1.0 : Theme::panelAlpha();
        QColor base = Theme::bg();
        base.setAlphaF(float(pa));
        p.fillPath(path, base);
        if (m_strength > 0.0 && (m_alwaysTint || Theme::cur().coverTint)) {
            // a soft glow of the cover colour from the top-right corner
            QColor tint = current();
            if (Theme::isLight()) tint = Theme::mix(tint, QColor(Qt::white), 0.45);
            tint.setAlphaF(float(m_strength * pa));
            QColor clear = tint;
            clear.setAlpha(0);
            QRadialGradient g(QPointF(width() * 0.85, -40), qMax(360.0, width() * 0.75));
            g.setColorAt(0, tint);
            g.setColorAt(1, clear);
            p.fillPath(path, g);
        }
        p.setPen(QPen(Theme::line(), 1));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
    }

private:
    qreal  m_strength;
    int    m_radius;
    QColor m_from, m_to;
    bool   m_solid = false, m_alwaysTint = false;
    Tween  m_t{this, 1.0};
};

// ---------------------------------------------------------------- message that drops in from the top
class Toast : public QWidget
{
public:
    explicit Toast(QWidget* host) : QWidget(host), m_host(host)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        hide();
        bindUpdate(this, { &m_t });
        m_hide.setSingleShot(true);
        connect(&m_hide, &QTimer::timeout, this, [this] { m_t.to(0.0, 260, QEasingCurve::InCubic); });
        connect(&m_t, &Tween::changed, this, [this] { if (m_t.value() <= 0.002 && m_t.target() == 0.0) hide(); });
    }
    void showMessage(const QString& text)
    {
        m_text = text;
        const QFontMetrics fm(Theme::font(13, QFont::DemiBold));
        resize(qBound(160, fm.horizontalAdvance(text) + 68, qMax(160, m_host->width() - 40)), 48);
        move((m_host->width() - width()) / 2, qMax(16, m_host->height() - height() - 108));
        m_t.set(0.0);
        m_t.to(1.0, 420, bounce(1.7));
        show();
        raise();
        m_hide.start(2600);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const qreal t = m_t.value();
        p.setOpacity(qBound<qreal>(0.0, t * 1.4, 1.0));
        p.translate(0, (1.0 - t) * 30.0);
        const QRectF r = QRectF(rect()).adjusted(2, 2, -2, -4);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 70));
        p.drawRoundedRect(r.translated(0, 3), 14, 14);
        p.setBrush(Theme::fg());
        p.drawRoundedRect(r, 14, 14);
        p.setBrush(Theme::accent());
        p.drawEllipse(QPointF(r.left() + 20, r.center().y()), 4.5, 4.5);
        p.setPen(Theme::bg());
        const QFont f = Theme::font(13, QFont::DemiBold);
        p.setFont(f);
        const QRectF tr = r.adjusted(34, 0, -14, 0);
        p.drawText(tr, int(Qt::AlignLeft | Qt::AlignVCenter), QFontMetrics(f).elidedText(m_text, Qt::ElideRight, int(tr.width())));
    }

private:
    QWidget* m_host;
    QString  m_text;
    QTimer   m_hide;
    Tween    m_t{this};
};

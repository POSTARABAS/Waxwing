#pragma once
#include <QtWidgets>
#include <cmath>
#include <functional>
#include "../core/lyrics.h"
#include "controls.h"

// ============================================================================
//  LyricsView: large lyrics. The current line lights up and grows, the view
//  glides to keep it in place; click a line to seek; wheel to look around.
// ============================================================================
class LyricsView : public QWidget
{
    Q_OBJECT
public:
    explicit LyricsView(QWidget* parent = nullptr) : QWidget(parent)
    {
        setMouseTracking(true);
        bindUpdate(this, { &m_scroll, &m_fade });
        m_resume.setSingleShot(true);
        m_resume.setInterval(3600);
        connect(&m_resume, &QTimer::timeout, this, [this] { scrollToActive(); });
    }

    void setMessage(const QString& msg)
    {
        m_lines.clear();
        m_timed.clear();
        m_synced = false;
        m_msg = msg;
        m_active = m_prev = -1;
        relayout();
        m_scroll.set(0);
        update();
    }
    void setDoc(const LyricsDoc& d, int offsetMs)
    {
        m_msg.clear();
        m_lines = d.lines;
        m_synced = d.synced;
        m_offset = offsetMs;
        m_timed.clear();
        for (int i = 0; i < m_lines.size(); ++i)
            if (m_lines[i].timeMs >= 0) m_timed.push_back(i);
        m_active = m_prev = -1;
        m_snap = true;
        relayout();
        m_scroll.set(0);
        update();
    }
    void setOffset(int ms)
    {
        m_offset = ms;
        m_active = m_prev = -1;
        m_snap = true;
        setPosition(m_pos);
    }
    // Called ~60 times a second with the playback position.
    void setPosition(qint64 ms)
    {
        m_pos = ms;
        if (!m_synced || m_timed.isEmpty()) return;
        const qint64 pos = ms + 80;                       // highlight a hair early; the glide takes a moment
        int lo = 0, hi = int(m_timed.size()) - 1, ans = -1;
        while (lo <= hi) {
            const int mid = (lo + hi) / 2;
            if (m_lines[m_timed[mid]].timeMs + m_offset <= pos) { ans = mid; lo = mid + 1; }
            else hi = mid - 1;
        }
        const int idx = ans >= 0 ? m_timed[ans] : -1;
        if (idx == m_active) return;
        m_prev = m_active;
        m_active = idx;
        m_fade.set(0.0);
        m_fade.to(1.0, 360, QEasingCurve::OutCubic);
        scrollToActive();
    }

signals:
    void seekRequested(qint64 ms);

protected:
    void resizeEvent(QResizeEvent* e) override
    {
        QWidget::resizeEvent(e);
        relayout();
        m_snap = true;
        scrollToActive();
    }
    void wheelEvent(QWheelEvent* e) override
    {
        const int d = e->pixelDelta().y() != 0 ? e->pixelDelta().y() : e->angleDelta().y();
        if (d == 0) { e->ignore(); return; }
        m_scroll.to(qBound<qreal>(0, m_scroll.target() - d, maxScroll()), 220, QEasingCurve::OutCubic);
        m_manual.restart();
        m_resume.start();
        e->accept();
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        const int i = lineAt(e->position().toPoint());
        if (i == m_hover) return;
        m_hover = i;
        setCursor(clickable(i) ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
    void leaveEvent(QEvent*) override { m_hover = -1; update(); }
    void mousePressEvent(QMouseEvent* e) override { if (e->button() == Qt::LeftButton) e->accept(); else e->ignore(); }
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        if (e->button() != Qt::LeftButton) return;
        const int i = lineAt(e->position().toPoint());
        if (clickable(i)) emit seekRequested(qMax<qint64>(0, m_lines[i].timeMs + m_offset));
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        if (m_lines.isEmpty()) {
            if (m_msg.isEmpty()) return;
            p.setPen(Theme::fgA(175));
            p.setFont(Theme::font(19, QFont::Medium));
            p.drawText(rect().adjusted(30, 0, -30, 0), int(Qt::AlignCenter | Qt::TextWordWrap), m_msg);
            return;
        }
        const QFont lf = lineFont(), hf = headerFont();
        const int tw = textWidth(), x0 = leftX();
        const int off = int(m_scroll.value());
        const int pad = padTop();
        for (int i = 0; i < m_lines.size(); ++i) {
            const LyricLine& L = m_lines[i];
            if (L.text.trimmed().isEmpty()) continue;
            const int y = pad + m_top[i] - off;
            if (y + m_h[i] < 0) continue;
            if (y > height()) break;
            qreal a, act = 0.0;
            if (L.header) {
                a = 0.5;
            } else if (m_synced && L.timeMs >= 0) {
                if (i == m_active)    act = m_fade.value();
                else if (i == m_prev) act = 1.0 - m_fade.value();
                a = 0.34 + 0.66 * act;
                if (i == m_hover && act < 0.5) a = 0.72;
            } else {
                a = m_synced ? 0.34 : 0.92;
            }
            // soft fade at the top and bottom edges
            const qreal mid = y + m_h[i] / 2.0;
            a *= qBound(0.12, qMin(mid, height() - mid) / 70.0, 1.0);
            p.setFont(L.header ? hf : lf);
            p.setPen(Theme::fgA(int(255 * a)));
            if (act > 0.01) {                                 // accent marker beside the current line
                p.save();
                p.setPen(Qt::NoPen);
                p.setBrush(Theme::accentA(int(255 * act)));
                p.drawRoundedRect(QRectF(x0 - 18, y + 4, 4, (m_h[i] - 8) * act), 2, 2);
                p.restore();
            }
            p.drawText(QRectF(x0 + 6 * act, y, tw, m_h[i]), int(Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap), L.text);
        }
    }
    QSize sizeHint() const override        { return QSize(520, 400); }
    QSize minimumSizeHint() const override { return QSize(120, 120); }

private:
    QFont lineFont() const   { return Theme::display(qBound(21, width() / 22, 34), QFont::Bold); }
    QFont headerFont() const { return Theme::font(14, QFont::DemiBold); }
    int   textWidth() const  { return qBound(160, width() - 64, 880); }
    int   leftX() const      { return qMax(28, (width() - textWidth()) / 2); }
    int   padTop() const     { return height() / 3; }
    qreal maxScroll() const  { return qMax<qreal>(0, m_total + padTop() + height() / 2 - height()); }
    bool clickable(int i) const
    {
        return i >= 0 && i < m_lines.size() && m_synced && m_lines[i].timeMs >= 0 && !m_lines[i].header;
    }
    int lineAt(const QPoint& pt) const
    {
        const int y = pt.y() - padTop() + int(m_scroll.value());
        for (int i = 0; i < m_lines.size() && i < m_top.size(); ++i) {
            if (m_lines[i].text.trimmed().isEmpty()) continue;
            if (y >= m_top[i] - 6 && y <= m_top[i] + m_h[i] + 6) return i;
        }
        return -1;
    }
    void relayout()
    {
        const int n = int(m_lines.size());
        m_top.resize(n);
        m_h.resize(n);
        const QFontMetrics fm(lineFont()), hfm(headerFont());
        const int tw = textWidth();
        int y = 0;
        for (int i = 0; i < n; ++i) {
            const LyricLine& L = m_lines[i];
            m_top[i] = y;
            if (L.text.trimmed().isEmpty()) { m_h[i] = 20; y += 20; continue; }
            if (L.header)                   { m_h[i] = hfm.height(); y += m_h[i] + 8; continue; }
            const QRect r = fm.boundingRect(QRect(0, 0, tw, 100000), int(Qt::AlignLeft | Qt::TextWordWrap), L.text);
            m_h[i] = qMax(r.height(), fm.height());
            y += m_h[i] + 16;
        }
        m_total = y;
        const qreal mx = maxScroll();
        if (m_scroll.value() > mx) m_scroll.set(mx);
        update();
    }
    void scrollToActive()
    {
        if (m_active < 0 || m_active >= m_lines.size() || m_active >= m_top.size()) return;
        if (m_manual.isValid() && m_manual.elapsed() < 3500) return;     // the user is looking around
        const qreal target = qBound<qreal>(0, padTop() + m_top[m_active] + m_h[m_active] / 2.0 - height() * 0.38,
                                           maxScroll());
        if (m_snap) { m_scroll.set(target); m_snap = false; }
        else        { m_scroll.to(target, 560, QEasingCurve::OutCubic); }
    }

    QVector<LyricLine> m_lines;
    QVector<int>       m_timed;                 // indices of lines that have a time
    QVector<int>       m_top, m_h;
    int                m_total = 0;
    bool               m_synced = false;
    bool               m_snap = true;
    QString            m_msg;
    int                m_offset = 0;
    qint64             m_pos = 0;
    int                m_active = -1, m_prev = -1, m_hover = -1;
    Tween              m_scroll{this, 0.0};
    Tween              m_fade{this, 1.0};
    QElapsedTimer      m_manual;
    QTimer             m_resume;
};

// Lyrics plus where they came from and a timing nudge.
class LyricsPanel : public QWidget
{
public:
    LyricsView* view;
    std::function<void(int ms)> onOffsetChanged;

    explicit LyricsPanel(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(0, 0, 0, 0);
        v->setSpacing(6);
        view = new LyricsView;
        v->addWidget(view, 1);
        auto* foot = new QHBoxLayout;
        foot->setContentsMargins(20, 0, 12, 0);
        foot->setSpacing(6);
        m_info = roleLabel(QString(), "small", true);
        foot->addWidget(m_info, 1);
        m_syncLbl = roleLabel(QStringLiteral("Timing"), "small");
        m_minus = new IconButton(Ico::Minus, 30, QStringLiteral("Show lyrics earlier"));
        m_plus = new IconButton(Ico::Plus, 30, QStringLiteral("Show lyrics later"));
        m_minus->setFilled(true);
        m_plus->setFilled(true);
        m_off = roleLabel(QString(), "small");
        m_off->setAlignment(Qt::AlignCenter);
        m_off->setFixedWidth(58);
        foot->addWidget(m_syncLbl);
        foot->addWidget(m_minus);
        foot->addWidget(m_off);
        foot->addWidget(m_plus);
        v->addLayout(foot);
        connect(m_minus, &QAbstractButton::clicked, this, [this] { nudge(-250); });
        connect(m_plus, &QAbstractButton::clicked, this, [this] { nudge(250); });
        showMessage(QString());
    }

    void showMessage(const QString& msg)
    {
        view->setMessage(msg);
        m_info->clear();
        setSyncVisible(false);
    }
    void setDoc(const LyricsDoc& d, int offsetMs)
    {
        if (d.instrumental) { showMessage(QStringLiteral("This track is instrumental.")); return; }
        m_offset = offsetMs;
        view->setDoc(d, offsetMs);
        setSyncVisible(d.synced);
        QStringList parts;
        if (!d.textSource.isEmpty()) parts << QStringLiteral("Lyrics from ") + d.textSource + QLatin1Char('.');
        if (d.synced) {
            QString t = QStringLiteral("Timing from ") + d.timeSource;
            if (d.matchedPct >= 0) t += QStringLiteral(" (%1% of lines matched)").arg(d.matchedPct);
            parts << t + QLatin1Char('.');
        } else {
            parts << QStringLiteral("This song has no timing data, so it can\u2019t scroll along.");
        }
        if (d.approx) parts << QStringLiteral("The timing is from a different length of this song, so adjust it if needed.");
        m_info->setText(parts.join(QLatin1Char(' ')));
        updateLabel();
    }

private:
    void nudge(int delta)
    {
        m_offset = qBound(-30000, m_offset + delta, 30000);
        view->setOffset(m_offset);
        updateLabel();
        if (onOffsetChanged) onOffsetChanged(m_offset);
    }
    void updateLabel()
    {
        m_off->setText((m_offset > 0 ? QStringLiteral("+") : QString())
                       + QString::number(m_offset / 1000.0, 'f', 2) + QStringLiteral(" s"));
    }
    void setSyncVisible(bool on)
    {
        for (QWidget* w : { static_cast<QWidget*>(m_syncLbl), static_cast<QWidget*>(m_minus),
                            static_cast<QWidget*>(m_plus), static_cast<QWidget*>(m_off) })
            w->setVisible(on);
    }

    QLabel     *m_info = nullptr, *m_syncLbl = nullptr, *m_off = nullptr;
    IconButton *m_minus = nullptr, *m_plus = nullptr;
    int         m_offset = 0;
};

// The sleeve with its record sliding out, used by the full screen view.
class SleeveArt : public QWidget
{
public:
    explicit SleeveArt(QWidget* parent = nullptr) : QWidget(parent)
    {
        bindUpdate(this, { &m_out });
        m_timer.setInterval(16);
        connect(&m_timer, &QTimer::timeout, this, [this] { m_angle = std::fmod(m_angle + 3.2, 360.0); if (isVisible()) update(); });
    }
    void setCover(const QPixmap& pm) { m_pm = pm; update(); }
    void setPlaying(bool p)
    {
        m_out.to(p ? 1.0 : 0.0, 700, bounce(1.3));
        if (p) m_timer.start(); else m_timer.stop();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const qreal out = m_out.value();
        // sleeve side a; the record adds up to 0.4a on the right
        const qreal a = qMax<qreal>(10.0, qMin((width() - 24) / 1.4, height() - 28.0));
        const qreal total = a * (1.0 + 0.4 * qBound(0.0, out, 1.0));
        const QRectF sleeve((width() - total) / 2.0, (height() - a) / 2.0, a, a);
        const qreal R = a * 0.47;
        drawRecord(&p, QPointF(sleeve.center().x() + a * 0.43 * out, sleeve.center().y()), R, m_pm, m_angle);
        p.setPen(Qt::NoPen);
        for (int i = 6; i >= 1; --i) {
            p.setBrush(QColor(0, 0, 0, 12));
            p.drawRoundedRect(sleeve.adjusted(-i, -i + 6, i, i + 6), 16 + i, 16 + i);
        }
        drawCover(&p, sleeve, m_pm, 16);
    }

private:
    QPixmap m_pm;
    qreal   m_angle = 0;
    QTimer  m_timer;
    Tween   m_out{this};
};

// ============================================================================
//  Stage: the full screen "now playing" view. It opens as a circle growing out
//  of the turntable and can be dragged down or closed with Esc.
// ============================================================================
class Stage : public TintWidget
{
public:
    std::function<void()> onStateChanged;
    LyricsPanel* lyrics;

    explicit Stage(QWidget* host, QWidget* parent) : TintWidget(0.9, 22, parent), m_host(host)
    {
        setSolid(true);
        setAlwaysTint(true);
        hide();
        host->installEventFilter(this);

        m_close = new IconButton(Ico::Down, 38, QStringLiteral("Close (Esc)"), this);
        m_close->setFilled(true);
        m_from = new ElidedLabel(Theme::font(13, QFont::DemiBold), Theme::Color::subRole(), Qt::AlignCenter, this);
        m_tabs = new Segmented({ QStringLiteral("Cover"), QStringLiteral("Lyrics") }, {}, this);
        m_tabs->onPick = [this](int i) { setLyricsMode(i == 1); };
        m_tabs->setCurrent(0);

        m_body = new QWidget(this);
        m_body->installEventFilter(this);
        m_art = new SleeveArt(m_body);
        m_title = new ElidedLabel(Theme::display(32, QFont::ExtraBold), Theme::Color::fgRole(), Qt::AlignCenter, m_body);
        m_artist = new ElidedLabel(Theme::font(16, QFont::Medium), Theme::Color::subRole(), Qt::AlignCenter, m_body);
        lyrics = new LyricsPanel(m_body);

        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(18, 14, 18, 16);
        auto* top = new QHBoxLayout;
        top->addWidget(m_close);
        top->addWidget(m_from, 1);
        top->addWidget(m_tabs);
        v->addLayout(top);
        v->addWidget(m_body, 1);

        connect(m_close, &QAbstractButton::clicked, this, [this] { closeStage(); });
        connect(&m_open, &Tween::changed, this, [this] { place(); });
        connect(&m_lyr, &Tween::changed, this, [this] { layoutBody(); });
    }

    bool isOpen() const     { return m_open.target() > 0.5; }
    bool lyricsMode() const { return m_lyr.target() > 0.5; }

    // origin: centre of the circle, in this widget's parent coordinates
    void openStage(bool withLyrics, const QPoint& origin)
    {
        if (!isOpen()) m_lyr.set(withLyrics ? 1.0 : 0.0);
        else           m_lyr.to(withLyrics ? 1.0 : 0.0, 520);
        m_origin = origin;
        m_drop = 0;
        m_tabs->setCurrent(withLyrics ? 1 : 0);
        show();
        raise();
        m_open.to(1.0, 560, QEasingCurve::InOutCubic);
        place();
        layoutBody();
        if (onStateChanged) onStateChanged();
    }
    void closeStage()
    {
        if (!isOpen()) return;
        m_open.to(0.0, 420, QEasingCurve::InOutCubic);
        if (onStateChanged) onStateChanged();
    }
    void setLyricsMode(bool on)
    {
        m_tabs->setCurrent(on ? 1 : 0);
        m_lyr.to(on ? 1.0 : 0.0, 520);
        if (onStateChanged) onStateChanged();
    }
    void setTrack(const QString& title, const QString& artist, const QPixmap& cover, const QColor& tint, const QString& from)
    {
        m_title->setText(title);
        m_artist->setText(artist);
        m_art->setCover(cover);
        m_from->setText(from);
        setTint(tint);
    }
    void setPlaying(bool p) { m_art->setPlaying(p); }

protected:
    bool eventFilter(QObject* o, QEvent* e) override
    {
        if (o == m_host && (e->type() == QEvent::Resize || e->type() == QEvent::Move)) place();
        else if (o == m_body && e->type() == QEvent::Resize) layoutBody();
        return QWidget::eventFilter(o, e);
    }
    // Drag down to dismiss.
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() != Qt::LeftButton) return;
        m_dragging = true;
        m_dragY = e->globalPosition().y();
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        if (!m_dragging) return;
        m_drop = qMax(0.0, e->globalPosition().y() - m_dragY);
        place();
    }
    void mouseReleaseEvent(QMouseEvent*) override
    {
        if (!m_dragging) return;
        m_dragging = false;
        if (m_drop > height() * 0.14) { closeStage(); return; }
        // spring back
        const qreal from = m_drop;
        auto* a = new QVariantAnimation(this);
        a->setStartValue(from);
        a->setEndValue(0.0);
        a->setDuration(460);
        a->setEasingCurve(bounce(1.8));
        connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { m_drop = v.toReal(); place(); });
        a->start(QAbstractAnimation::DeleteWhenStopped);
    }

private:
    void place()
    {
        if (!isVisible()) return;
        const QRect area = m_host->geometry();
        const qreal t = qBound(0.0, m_open.value(), 1.0);
        setGeometry(area.translated(0, int(m_drop)));
        if (t >= 0.999) {
            clearMask();
        } else {
            const QPointF c = m_origin - pos();
            const qreal reach = std::hypot(qMax(std::abs(c.x()), std::abs(width() - c.x())),
                                         qMax(std::abs(c.y()), std::abs(height() - c.y())));
            const int r = qMax(1, int(reach * t));
            setMask(QRegion(int(c.x()) - r, int(c.y()) - r, 2 * r, 2 * r, QRegion::Ellipse));
        }
        if (t <= 0.001 && m_open.target() == 0.0) { hide(); m_drop = 0; }
    }

    // Positions art, names and lyrics for the current blend (m_lyr: 0 = cover only, 1 = with lyrics).
    void layoutBody()
    {
        const int W = m_body->width(), H = m_body->height();
        if (W < 10 || H < 10) return;
        const qreal t = qBound(0.0, m_lyr.value(), 1.0);
        const int th = m_title->height(), ah = m_artist->height();
        auto lerp = [t](qreal a, qreal b) { return a + (b - a) * t; };

        const qreal nameH = th + 2 + ah + 14;
        const qreal h0 = qBound(180.0, H - nameH - 40, 500.0);       // cover only
        const qreal w0 = W;
        const qreal lw = qBound<qreal>(230.0, W * 0.36, 440.0);      // cover column next to lyrics
        const qreal h1 = qBound<qreal>(150.0, lw / 1.35, H - nameH - 40);

        const qreal aw = lerp(w0, lw), ahh = lerp(h0, h1);
        const qreal cx = lerp(W / 2.0, lw / 2.0);
        const qreal y = (H - (ahh + nameH)) / 2.0;
        m_art->setGeometry(int(cx - aw / 2), int(y), int(aw), int(ahh));
        const qreal tw = lerp(qMin(W - 40, 820), lw - 8);
        m_title->setGeometry(int(cx - tw / 2), int(y + ahh + 8), int(tw), th);
        m_artist->setGeometry(int(cx - tw / 2), int(y + ahh + 8 + th + 2), int(tw), ah);

        const int lx = int(lw) + 8;
        lyrics->setGeometry(int(lerp(W, lx)), 0, qMax(100, W - lx), H);
        lyrics->setVisible(t > 0.001);
    }

    QWidget*     m_host;
    QWidget*     m_body = nullptr;
    IconButton*  m_close = nullptr;
    Segmented*   m_tabs = nullptr;
    ElidedLabel *m_from = nullptr, *m_title = nullptr, *m_artist = nullptr;
    SleeveArt*   m_art = nullptr;
    Tween        m_open{this}, m_lyr{this};
    QPointF      m_origin;
    qreal        m_drop = 0, m_dragY = 0;
    bool         m_dragging = false;
};

#pragma once
#include <QtWidgets>
#include <cmath>
#include <functional>
#include "controls.h"

// ============================================================================
//  Turntable: the record shows the current cover as its label. It spins up and
//  down with playback, and the tonearm creeps inwards as the song progresses.
// ============================================================================
class Turntable : public QWidget
{
public:
    std::function<void()> onClick;

    explicit Turntable(QWidget* parent = nullptr) : QWidget(parent)
    {
        setCursor(Qt::PointingHandCursor);
        setToolTip(QStringLiteral("Open the full screen view"));
        setAccessibleName(QStringLiteral("Turntable"));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setMinimumHeight(150);
        setMaximumHeight(300);
        bindUpdate(this, { &m_arm, &m_swap, &m_hover });
        m_timer.setInterval(16);
        connect(&m_timer, &QTimer::timeout, this, [this] {
            m_speed += ((m_playing ? 1.0 : 0.0) - m_speed) * 0.045;   // motor inertia
            if (!m_playing && m_speed < 0.01) { m_speed = 0; m_timer.stop(); }
            m_angle = std::fmod(m_angle + 3.2 * m_speed, 360.0);
            if (isVisible()) update();
        });
    }

    // `key` identifies the song: a new key swaps the record, the same key only refreshes its art.
    void setRecord(const QString& key, const QPixmap& label)
    {
        if (key != m_key) {
            m_oldLabel = m_label;
            m_oldAngle = m_angle;
            m_key = key;
            m_angle = 0;
            m_swap.set(0.0);
            m_swap.to(1.0, 620, QEasingCurve::OutCubic);
        }
        m_label = label;
        update();
    }
    void setPlaying(bool on)
    {
        m_playing = on;
        m_arm.to(on ? 1.0 : 0.0, 650, QEasingCurve::InOutCubic);
        if (on) m_timer.start();
        else if (m_speed > 0) m_timer.start();
    }
    void setProgress(qreal p)
    {
        p = qBound(0.0, p, 1.0);
        if (std::abs(p - m_progress) < 0.002) return;
        m_progress = p;
        if (!m_timer.isActive()) update();
    }

protected:
    void enterEvent(QEnterEvent*) override { m_hover.to(1.0, 160); }
    void leaveEvent(QEvent*) override      { m_hover.to(0.0, 260); }
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::LeftButton && rect().contains(e->position().toPoint()) && onClick) onClick();
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const qreal R = qMax<qreal>(20.0, qMin((width() - 8) / 2.16, (height() - 8) / 2.0));
        const QPointF c((width() - 2.16 * R) / 2.0 + R, height() / 2.0);
        const qreal s = m_swap.value();

        if (s < 1.0) {                                    // the previous record leaves upwards
            p.setOpacity(1.0 - s);
            drawRecord(&p, c + QPointF(-s * R * 0.5, -s * R * 0.35), R * (1.0 - 0.12 * s), m_oldLabel, m_oldAngle);
        }
        p.setOpacity(qBound(0.0, s * 1.6, 1.0));
        drawRecord(&p, c + QPointF((1.0 - s) * R * 0.55, 0), R * (0.9 + 0.1 * s), m_label, m_angle);
        p.setOpacity(1.0);

        paintArm(p, c, R);

        if (m_hover.value() > 0.01) {
            p.setOpacity(m_hover.value());
            const QPointF at(c.x() - R * 0.78, c.y() + R * 0.78);
            p.setPen(Qt::NoPen);
            p.setBrush(Theme::fg());
            p.drawEllipse(at, 15, 15);
            drawIcon(p, QRectF(at.x() - 8, at.y() - 8, 16, 16), Ico::Expand, Theme::bg());
        }
    }

private:
    void paintArm(QPainter& p, const QPointF& c, qreal R)
    {
        // The needle sits where a circle around the spindle meets the arm's reach from its pivot.
        const QPointF pivot(1.0, -0.82);
        const qreal reach = 1.34;
        const qreal onRecord = 0.93 - 0.37 * m_progress;
        const qreal r = 1.16 + (onRecord - 1.16) * m_arm.value();
        const qreal d = std::hypot(pivot.x(), pivot.y());
        const qreal a = (r * r - reach * reach + d * d) / (2 * d);
        const qreal h = std::sqrt(qMax(0.0, r * r - a * a));
        const QPointF u(pivot.x() / d, pivot.y() / d), perp(-u.y(), u.x());
        const QPointF needle = c + (u * a + perp * h) * R;
        const QPointF base = c + pivot * R;

        QLineF line(base, needle);
        const QPointF dir = QPointF(line.dx(), line.dy()) / qMax<qreal>(1.0, line.length());
        const QPointF side(-dir.y(), dir.x());
        const QPointF elbow = base + dir * line.length() * 0.62 - side * R * 0.07;
        const QPointF head = needle - dir * R * 0.14;

        QPainterPath arm(base);
        arm.quadTo(elbow, head);
        const QColor metal = Theme::mix(QColor(0xd9, 0xd5, 0xe0), Theme::accent2(), 0.12);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(0, 0, 0, 70), R * 0.050, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(arm.translated(2, 3));
        p.setPen(QPen(metal, R * 0.036, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(arm);
        // cartridge
        p.setPen(QPen(Theme::accent2(), R * 0.095, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(head, needle);
        // pivot and counterweight
        p.setPen(QPen(metal, R * 0.085, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(base, base - dir * R * 0.17);
        p.setPen(Qt::NoPen);
        p.setBrush(Theme::greyAt(0.22));
        p.drawEllipse(base, R * 0.105, R * 0.105);
        p.setBrush(metal);
        p.drawEllipse(base, R * 0.045, R * 0.045);
    }

    QString m_key;
    QPixmap m_label, m_oldLabel;
    qreal   m_angle = 0, m_oldAngle = 0, m_speed = 0, m_progress = 0;
    bool    m_playing = false;
    QTimer  m_timer;
    Tween   m_arm{this}, m_swap{this, 1.0}, m_hover{this};
};

// ---------------------------------------------------------------- icon over a small label
class ToolTile : public QAbstractButton
{
public:
    ToolTile(Ico ico, const QString& label, const QString& tip, QWidget* parent = nullptr)
        : QAbstractButton(parent), m_ico(ico)
    {
        setText(label);
        setToolTip(tip);
        setAccessibleName(label);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setFixedHeight(48);
        setMinimumWidth(56);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        bindUpdate(this, { &m_hover, &m_press, &m_on });
    }
    void setActive(bool a) { m_on.to(a ? 1.0 : 0.0, 220); }

protected:
    void enterEvent(QEnterEvent*) override { m_hover.to(1.0, 160); }
    void leaveEvent(QEvent*) override      { m_hover.to(0.0, 260); }
    void mousePressEvent(QMouseEvent* e) override { QAbstractButton::mousePressEvent(e); m_press.to(0.92, 90); }
    void mouseReleaseEvent(QMouseEvent* e) override { QAbstractButton::mouseReleaseEvent(e); m_press.to(1.0, 460, bounce(2.6)); }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const qreal hv = m_hover.value(), on = m_on.value();
        p.translate(width() / 2.0, height() / 2.0);
        p.scale(m_press.value(), m_press.value());
        p.translate(-width() / 2.0, -height() / 2.0);
        p.setPen(hasFocus() ? QPen(Theme::accent(), 2) : QPen(Qt::NoPen));
        p.setBrush(Theme::mix(Theme::fgA(int(12 + 20 * hv)), Theme::accentA(56), on));
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 12, 12);
        const QColor col = Theme::mix(Theme::mix(Theme::subtext(), Theme::fg(), hv), Theme::fg(), on);
        drawIcon(p, QRectF(width() / 2.0 - 9, 7, 18, 18), m_ico, Theme::mix(col, Theme::accent(), on));
        p.setPen(col);
        p.setFont(Theme::font(11, QFont::DemiBold));
        p.drawText(QRectF(0, 27, width(), 16), Qt::AlignCenter, text());
    }

private:
    Ico   m_ico;
    Tween m_hover{this}, m_press{this, 1.0}, m_on{this};
};

// ============================================================================
//  Deck: the permanent player column on the left. MainWindow wires the controls.
// ============================================================================
class Deck : public TintWidget
{
public:
    static constexpr int kWidth = 292;

    Turntable*    turntable;
    ElidedLabel  *title, *artist;
    IconButton   *add, *shuffle, *prev, *next, *repeat, *mute;
    PlayButton*   play;
    SmoothSlider *seek, *volume;
    QLabel       *timeL, *timeR;
    ToolTile     *lyrics, *queue, *info, *expand;

    explicit Deck(QWidget* parent = nullptr) : TintWidget(0.62, 22, parent)
    {
        setFixedWidth(kWidth);
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(16, 14, 16, 14);
        v->setSpacing(0);

        // ---- brand
        auto* brand = new QHBoxLayout;
        brand->setSpacing(9);
        m_logo = new QLabel;
        m_logo->setFixedSize(28, 28);
        auto* name = new QLabel(QStringLiteral("Waxwing"));
        name->setStyleSheet(QStringLiteral("font-family:'Waxwing Display';font-size:23px;font-weight:800;"));
        brand->addWidget(m_logo);
        brand->addWidget(name);
        brand->addStretch(1);
        v->addLayout(brand);
        v->addSpacing(4);

        turntable = new Turntable;
        v->addWidget(turntable, 1);
        v->addSpacing(6);
        v->addStretch(0);

        // ---- what's playing
        auto* now = new QHBoxLayout;
        now->setSpacing(6);
        auto* names = new QVBoxLayout;
        names->setSpacing(0);
        title = new ElidedLabel(Theme::display(19), Theme::Color::fgRole());
        artist = new ElidedLabel(Theme::font(13), Theme::Color::subRole());
        names->addWidget(title);
        names->addWidget(artist);
        add = new IconButton(Ico::Plus, 34, QStringLiteral("Add this song to a playlist"));
        add->setFilled(true);
        now->addLayout(names, 1);
        now->addWidget(add, 0, Qt::AlignVCenter);
        v->addLayout(now);
        v->addSpacing(8);

        // ---- seek
        seek = new SmoothSlider(true);
        v->addWidget(seek);
        auto* times = new QHBoxLayout;
        times->setContentsMargins(6, 0, 6, 0);
        timeL = roleLabel(QStringLiteral("0:00"), "small");
        timeR = roleLabel(QStringLiteral("0:00"), "small");
        times->addWidget(timeL);
        times->addStretch(1);
        times->addWidget(timeR);
        v->addLayout(times);
        v->addSpacing(4);

        // ---- transport
        auto* tr = new QHBoxLayout;
        tr->setSpacing(0);
        shuffle = new IconButton(Ico::Shuffle, 36, QStringLiteral("Shuffle"));
        prev = new IconButton(Ico::Prev, 44, QStringLiteral("Previous"));
        play = new PlayButton(62);
        play->setToolTip(QStringLiteral("Play or pause (Space)"));
        next = new IconButton(Ico::Next, 44, QStringLiteral("Next"));
        repeat = new IconButton(Ico::Repeat, 36, QStringLiteral("Repeat"));
        QWidget* row[] = { shuffle, prev, play, next, repeat };
        for (int i = 0; i < 5; ++i) {
            if (i) tr->addStretch(1);
            tr->addWidget(row[i], 0, Qt::AlignVCenter);
        }
        v->addLayout(tr);
        v->addSpacing(8);

        // ---- volume
        auto* vol = new QHBoxLayout;
        vol->setSpacing(4);
        mute = new IconButton(Ico::Volume, 32, QStringLiteral("Mute"));
        volume = new SmoothSlider(false);
        vol->addWidget(mute);
        vol->addWidget(volume, 1);
        v->addLayout(vol);
        v->addSpacing(10);

        // ---- views
        auto* tools = new QHBoxLayout;
        tools->setSpacing(6);
        lyrics = new ToolTile(Ico::Lyrics, QStringLiteral("Lyrics"), QStringLiteral("Lyrics (Ctrl+L)"));
        queue = new ToolTile(Ico::Queue, QStringLiteral("Queue"), QStringLiteral("Play queue"));
        info = new ToolTile(Ico::Info, QStringLiteral("Details"), QStringLiteral("Song details (Ctrl+Shift+I)"));
        expand = new ToolTile(Ico::Expand, QStringLiteral("Expand"), QStringLiteral("Full screen view"));
        for (ToolTile* t : { lyrics, queue, info, expand }) tools->addWidget(t);
        v->addLayout(tools);

        connect(&themeBus(), &ThemeBus::changed, this, [this] { refreshLogo(); });
        refreshLogo();
    }

private:
    void refreshLogo() { m_logo->setPixmap(Theme::appIcon().pixmap(28, 28)); }
    QLabel* m_logo = nullptr;
};

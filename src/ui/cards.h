#pragma once
#include <QtWidgets>
#include "controls.h"

// ============================================================================
//  Home / search cards.
//    Sleeve: a record sleeve; its record slides out on hover and spins while playing
//    Tile:   compact quick-access row
//    Hero:   the big "top result"
// ============================================================================
class MediaCard : public QWidget
{
    Q_OBJECT
public:
    enum Layout { Sleeve, Tile, Hero };
    enum Kind { TrackCard, PlaylistCard };
    static constexpr int kSleeveW = 176, kSleeveH = 218, kTileH = 62;

    MediaCard(Layout layout, Kind kind, QWidget* parent = nullptr)
        : QWidget(parent), m_layout(layout), m_kind(kind)
    {
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        setFocusPolicy(Qt::TabFocus);
        if (layout == Sleeve)    setFixedSize(kSleeveW, kSleeveH);
        else if (layout == Tile) { setFixedHeight(kTileH); setMinimumWidth(120); }
        else                     { setFixedHeight(172); }
        bindUpdate(this, { &m_hover, &m_press, &m_out, &m_appear });
        m_spin.setInterval(33);
        connect(&m_spin, &QTimer::timeout, this, [this] { m_angle += 5.4; if (isVisible()) update(); });
    }

    Layout layoutKind() const { return m_layout; }
    Kind   kind() const       { return m_kind; }
    int     trackId() const   { return m_trackId; }
    QString playlistId() const { return m_playlistId; }
    void setTrackId(int id)                { m_trackId = id; }
    void setPlaylistId(const QString& id)  { m_playlistId = id; }

    void setTexts(const QString& title, const QString& sub)
    {
        if (title == m_title && sub == m_sub) return;
        m_title = title;
        m_sub = sub;
        setAccessibleName(title);
        update();
    }
    void setBadge(const QString& b) { m_badge = b; update(); }
    void setCover(const QPixmap& pm) { m_covers = { pm }; update(); }
    void setCovers(const QVector<QPixmap>& pms) { m_covers = pms; update(); }
    void setCurrent(bool current, bool playing)
    {
        if (current == m_current && playing == m_playing) return;
        m_current = current;
        m_playing = playing;
        if (playing && m_layout != Tile) m_spin.start(); else m_spin.stop();
        m_out.to(current ? 1.0 : (underMouse() ? 1.0 : 0.0), 420, bounce(1.2));
        update();
    }
    // Staggered entrance when a shelf is filled.
    void appear(int delayMs)
    {
        m_appear.set(0.0);
        QTimer::singleShot(delayMs, this, [this] { m_appear.to(1.0, 420, QEasingCurve::OutCubic); });
    }

signals:
    void activated();
    void playClicked();
    void contextRequested(const QPoint& globalPos);

protected:
    void enterEvent(QEnterEvent*) override
    {
        m_hover.to(1.0, 180);
        m_out.to(1.0, 420, bounce(1.3));
    }
    void leaveEvent(QEvent*) override
    {
        m_hover.to(0.0, 280);
        if (!m_current) m_out.to(0.0, 320, QEasingCurve::InOutCubic);
    }
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::LeftButton) m_press.to(0.975, 90);
    }
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        m_press.to(1.0, 420, bounce(2.4));
        if (e->button() != Qt::LeftButton || !rect().contains(e->position().toPoint())) return;
        if (playButtonRect().contains(e->position())) emit playClicked();
        else                                          emit activated();
    }
    void keyPressEvent(QKeyEvent* e) override
    {
        if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) emit activated();
        else QWidget::keyPressEvent(e);
    }
    void contextMenuEvent(QContextMenuEvent* e) override { emit contextRequested(e->globalPos()); }

    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
        const qreal hv = m_hover.value(), ap = m_appear.value();
        p.setOpacity(qBound<qreal>(0.0, ap, 1.0));
        p.translate(width() / 2.0, height() / 2.0 + (1.0 - ap) * 16);
        p.scale(m_press.value(), m_press.value());
        p.translate(-width() / 2.0, -height() / 2.0);
        if (m_layout == Sleeve)    paintSleeve(p, hv);
        else if (m_layout == Tile) paintTile(p, hv);
        else                       paintHero(p, hv);
    }

private:
    QRectF playButtonRect() const
    {
        if (m_layout == Sleeve) return QRectF(8 + 138 - 50, 8 + 138 - 50, 42, 42);
        if (m_layout == Tile)   return QRectF(width() - 50, (height() - 38) / 2.0, 38, 38);
        return QRectF(width() - 74, height() - 74, 52, 52);
    }
    void paintArt(QPainter& p, const QRectF& r, qreal radius)
    {
        if (m_kind == PlaylistCard) drawPlaylistCover(&p, r, m_covers, radius);
        else                        drawCover(&p, r, m_covers.isEmpty() ? QPixmap() : m_covers.first(), radius);
    }
    QPixmap labelArt() const { return m_covers.isEmpty() ? QPixmap() : m_covers.first(); }

    void paintPlayButton(QPainter& p, qreal show)
    {
        if (show <= 0.01) return;
        const QRectF r = playButtonRect();
        p.save();
        p.setOpacity(p.opacity() * show);
        p.translate(r.center().x(), r.center().y() + (1.0 - show) * 8);
        const qreal s = r.width() / 2;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 60));
        p.drawEllipse(QPointF(0, 2), s, s);
        p.setBrush(Theme::accent());
        p.drawEllipse(QPointF(0, 0), s, s);
        const qreal is = s * 0.95;
        drawIcon(p, QRectF(-is / 2, -is / 2, is, is), m_current && m_playing ? Ico::Pause : Ico::Play, Theme::onAccent());
        p.restore();
    }

    void paintSleeve(QPainter& p, qreal hv)
    {
        const qreal art = 138;
        const qreal out = m_out.value();
        const QRectF sleeve(8, 8, art, art);
        // the record peeks out to the right of its sleeve
        const qreal rad = art / 2 - 5;
        if (out > 0.01)
            drawRecord(&p, QPointF(sleeve.center().x() + out * 30, sleeve.center().y()), rad, labelArt(), m_angle);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, int(40 + 30 * hv)));
        p.drawRoundedRect(sleeve.translated(0, 4), 10, 10);
        paintArt(p, sleeve, 10);
        p.setPen(QPen(Theme::fgA(26), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(sleeve.adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
        paintPlayButton(p, qMax(hv, m_current ? 1.0 : 0.0));

        const int tw = kSleeveW - 16;
        const QFont tf = Theme::font(14, QFont::DemiBold), sf = Theme::font(12);
        p.setFont(tf);
        p.setPen(m_current ? Theme::mix(Theme::accent(), Theme::fg(), 0.18) : Theme::fg());
        p.drawText(QRectF(8, 160, tw, 22), int(Qt::AlignLeft | Qt::AlignVCenter),
                   QFontMetrics(tf).elidedText(m_title, Qt::ElideRight, tw));
        p.setFont(sf);
        p.setPen(Theme::subtext());
        const QFontMetrics sfm(sf);
        p.drawText(QRectF(8, 183, tw, 34), int(Qt::AlignLeft | Qt::AlignTop),
                   sfm.elidedText(m_sub, Qt::ElideRight, tw));
    }

    void paintTile(QPainter& p, qreal hv)
    {
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        p.setPen(Qt::NoPen);
        p.setBrush(m_current ? Theme::accentA(int(40 + 16 * hv)) : Theme::fgA(int(16 + 18 * hv)));
        p.drawRoundedRect(r, 14, 14);
        const QRectF art(7, 7, height() - 14, height() - 14);
        paintArt(p, art, 9);
        const qreal tx = art.right() + 12;
        const int tw = int(qMax<qreal>(10, width() - tx - (hv > 0.05 || m_current ? 56 : 12)));
        const QFont tf = Theme::font(13, QFont::DemiBold), sf = Theme::font(12);
        p.setFont(tf);
        p.setPen(Theme::fg());
        p.drawText(QRectF(tx, height() / 2.0 - 18, tw, 18), int(Qt::AlignLeft | Qt::AlignVCenter),
                   QFontMetrics(tf).elidedText(m_title, Qt::ElideRight, tw));
        p.setFont(sf);
        p.setPen(Theme::subtext());
        p.drawText(QRectF(tx, height() / 2.0 + 1, tw, 17), int(Qt::AlignLeft | Qt::AlignVCenter),
                   QFontMetrics(sf).elidedText(m_sub, Qt::ElideRight, tw));
        paintPlayButton(p, qMax(hv, m_current ? 1.0 : 0.0));
    }

    void paintHero(QPainter& p, qreal hv)
    {
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        p.setPen(Qt::NoPen);
        p.setBrush(Theme::fgA(int(16 + 14 * hv)));
        p.drawRoundedRect(r, 20, 20);
        const QRectF art(18, 18, height() - 36, height() - 36);
        const qreal out = 0.55 + 0.45 * m_out.value();
        drawRecord(&p, QPointF(art.center().x() + out * 46, art.center().y()), art.width() / 2 - 5, labelArt(), m_angle);
        paintArt(p, art, 12);
        const qreal tx = art.right() + 74;
        const int tw = int(qMax<qreal>(40, width() - tx - 90));
        const QFont tf = Theme::display(28), sf = Theme::font(14);
        p.setFont(tf);
        p.setPen(m_current ? Theme::mix(Theme::accent(), Theme::fg(), 0.18) : Theme::fg());
        p.drawText(QRectF(tx, art.top() + 18, tw, 40), int(Qt::AlignLeft | Qt::AlignVCenter),
                   QFontMetrics(tf).elidedText(m_title, Qt::ElideRight, tw));
        p.setFont(sf);
        p.setPen(Theme::subtext());
        p.drawText(QRectF(tx, art.top() + 62, tw, 22), int(Qt::AlignLeft | Qt::AlignVCenter),
                   QFontMetrics(sf).elidedText(m_sub, Qt::ElideRight, tw));
        if (!m_badge.isEmpty()) {
            const QFont bf = Theme::font(12, QFont::DemiBold);
            const QRectF b(tx, art.top() + 94, QFontMetrics(bf).horizontalAdvance(m_badge) + 22, 24);
            p.setPen(Qt::NoPen);
            p.setBrush(Theme::accentA(56));
            p.drawRoundedRect(b, 8, 8);
            p.setPen(Theme::fg());
            p.setFont(bf);
            p.drawText(b, Qt::AlignCenter, m_badge);
        }
        paintPlayButton(p, qMax(0.9 + 0.1 * hv, m_current ? 1.0 : 0.0));
    }

    Layout  m_layout;
    Kind    m_kind;
    int     m_trackId = -1;
    QString m_playlistId, m_title, m_sub, m_badge;
    QVector<QPixmap> m_covers;
    bool    m_current = false, m_playing = false;
    qreal   m_angle = 0;
    QTimer  m_spin;
    Tween   m_hover{this}, m_press{this, 1.0}, m_out{this}, m_appear{this, 1.0};
};

// ---------------------------------------------------------------- loading placeholders
class SkeletonCard : public QWidget
{
public:
    explicit SkeletonCard(QWidget* parent = nullptr) : QWidget(parent)
    {
        setFixedSize(MediaCard::kSleeveW, MediaCard::kSleeveH);
        m_timer.setInterval(40);
        connect(&m_timer, &QTimer::timeout, this, [this] { if (isVisible()) update(); });
        m_timer.start();
        m_clock.start();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        // a highlight sweeping left to right
        const qreal t = std::fmod(m_clock.elapsed() / 1100.0, 1.0);
        QLinearGradient g(-width() + t * width() * 3, 0, t * width() * 3, 0);
        g.setColorAt(0.0, Theme::fgA(14));
        g.setColorAt(0.5, Theme::fgA(34));
        g.setColorAt(1.0, Theme::fgA(14));
        p.setBrush(g);
        p.drawRoundedRect(QRectF(8, 8, 138, 138), 10, 10);
        p.drawRoundedRect(QRectF(8, 164, 112, 13), 6, 6);
        p.drawRoundedRect(QRectF(8, 188, 74, 10), 5, 5);
    }

private:
    QTimer        m_timer;
    QElapsedTimer m_clock;
};

// ---------------------------------------------------------------- titled, horizontally laid out row of cards
class Shelf : public QWidget
{
public:
    explicit Shelf(const QString& title, QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(0, 0, 0, 0);
        v->setSpacing(4);
        auto* head = new QHBoxLayout;
        head->setContentsMargins(8, 0, 0, 0);
        m_title = roleLabel(title, "h2");
        m_more = new Button(QStringLiteral("Show all"), Button::Ghost);
        m_more->hide();
        head->addWidget(m_title);
        head->addStretch();
        head->addWidget(m_more);
        v->addLayout(head);
        m_grid = new QGridLayout;
        m_grid->setContentsMargins(0, 0, 0, 0);
        m_grid->setHorizontalSpacing(8);
        m_grid->setVerticalSpacing(8);
        m_grid->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        v->addLayout(m_grid);
        connect(m_more, &QPushButton::clicked, this, [this] {
            m_expanded = !m_expanded;
            m_more->setText(m_expanded ? QStringLiteral("Show less") : QStringLiteral("Show all"));
            relayout();
        });
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
        hide();
    }
    void setTitle(const QString& t) { m_title->setText(t); }
    QString title() const { return m_title->text(); }
    void setCards(const QList<MediaCard*>& cards)
    {
        clear();
        for (MediaCard* c : cards) { c->setParent(this); m_items.push_back(c); }
        m_loading = false;
        m_cols = 0;
        relayout();
        int n = 0;
        for (MediaCard* c : cards) { c->appear(qMin(n, 8) * 40); ++n; }
    }
    void setSkeleton(int count)
    {
        clear();
        for (int i = 0; i < count; ++i) m_items.push_back(new SkeletonCard(this));
        m_loading = true;
        m_cols = 0;
        relayout();
    }
    bool hasContent() const { return !m_items.isEmpty(); }
    bool isLoading() const  { return m_loading; }

    QSize minimumSizeHint() const override { return QSize(MediaCard::kSleeveW, QWidget::minimumSizeHint().height()); }

protected:
    void resizeEvent(QResizeEvent* e) override
    {
        QWidget::resizeEvent(e);
        const int c = columns();
        if (c != m_cols) relayout();
    }

private:
    int columns() const { return qMax(1, (width() + 8) / (MediaCard::kSleeveW + 8)); }
    void clear()
    {
        for (QWidget* w : m_items) { w->hide(); w->deleteLater(); }
        m_items.clear();
    }
    void relayout()
    {
        m_cols = columns();
        for (QWidget* w : m_items) { m_grid->removeWidget(w); w->hide(); }
        const int limit = m_expanded ? int(m_items.size()) : qMin<int>(m_cols, int(m_items.size()));
        for (int i = 0; i < limit; ++i) {
            m_grid->addWidget(m_items[i], i / m_cols, i % m_cols);
            m_items[i]->show();
        }
        m_more->setVisible(!m_loading && m_items.size() > m_cols);
        updateGeometry();
    }
    QLabel*      m_title = nullptr;
    Button*      m_more = nullptr;
    QGridLayout* m_grid = nullptr;
    QList<QWidget*> m_items;
    int  m_cols = 0;
    bool m_expanded = false, m_loading = false;
};

// ---------------------------------------------------------------- quick-access tiles: two rows, 2-4 columns
class TileGrid : public QWidget
{
public:
    explicit TileGrid(QWidget* parent = nullptr) : QWidget(parent)
    {
        m_grid = new QGridLayout(this);
        m_grid->setContentsMargins(0, 0, 0, 0);
        m_grid->setHorizontalSpacing(10);
        m_grid->setVerticalSpacing(10);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    }
    void setCards(const QList<MediaCard*>& cards)
    {
        for (MediaCard* c : m_cards) { c->hide(); c->deleteLater(); }
        m_cards = cards;
        for (MediaCard* c : m_cards) c->setParent(this);
        m_cols = 0;
        relayout();
        int n = 0;
        for (MediaCard* c : m_cards) c->appear(n++ * 35);
    }
    int count() const { return int(m_cards.size()); }
    QSize minimumSizeHint() const override { return QSize(200, QWidget::minimumSizeHint().height()); }

protected:
    void resizeEvent(QResizeEvent* e) override
    {
        QWidget::resizeEvent(e);
        if (columns() != m_cols) relayout();
    }

private:
    int columns() const { return qBound(2, width() / 250, 4); }
    void relayout()
    {
        const int old = m_cols;
        m_cols = columns();
        for (MediaCard* c : m_cards) { m_grid->removeWidget(c); c->hide(); }
        for (int c = 0; c < qMax(old, m_cols); ++c) m_grid->setColumnStretch(c, c < m_cols ? 1 : 0);
        for (int i = 0; i < qMin<int>(int(m_cards.size()), m_cols * 2); ++i) {
            m_grid->addWidget(m_cards[i], i / m_cols, i % m_cols);
            m_cards[i]->show();
        }
        updateGeometry();
    }
    QGridLayout* m_grid = nullptr;
    QList<MediaCard*> m_cards;
    int m_cols = 0;
};

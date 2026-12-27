#pragma once
#include <QtWidgets>
#include <functional>
#include "../core/library.h"
#include "controls.h"

// ============================================================================
//  The playlist shelf along the bottom. Each sleeve opens its playlist, its art
//  plays it, and songs can be dragged onto it.
// ============================================================================
class PlaylistSleeve : public QAbstractButton
{
    Q_OBJECT
public:
    explicit PlaylistSleeve(const QString& playlistId, QWidget* parent = nullptr)
        : QAbstractButton(parent), m_id(playlistId)
    {
        setFixedSize(194, 64);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setAcceptDrops(true);
        bindUpdate(this, { &m_hover, &m_press, &m_drop, &m_sel, &m_in });
        m_spin.setInterval(33);
        connect(&m_spin, &QTimer::timeout, this, [this] { m_angle += 6; if (isVisible()) update(); });
    }

    QString playlistId() const { return m_id; }
    void setInfo(const QString& name, const QString& sub)
    {
        m_name = name;
        m_sub = sub;
        setAccessibleName(name);
        setToolTip(name);
        update();
    }
    void setCovers(const QVector<QPixmap>& v) { m_covers = v; update(); }
    void setSelected(bool s) { if (s != m_selected) { m_selected = s; m_sel.to(s ? 1.0 : 0.0, 260); } }
    void setPlayingFrom(bool from, bool playing)
    {
        m_from = from;
        if (from && playing) m_spin.start(); else m_spin.stop();
        update();
    }
    void appear() { m_in.set(0.0); m_in.to(1.0, 520, bounce(1.8)); }

signals:
    void contextRequested(const QPoint& globalPos);
    void trackDropped(int trackId);
    void playRequested();

protected:
    void enterEvent(QEnterEvent*) override { m_hover.to(1.0, 170); }
    void leaveEvent(QEvent*) override      { m_hover.to(0.0, 260); }
    void mousePressEvent(QMouseEvent* e) override
    {
        QAbstractButton::mousePressEvent(e);
        if (e->button() == Qt::LeftButton) m_press.to(0.96, 90);
    }
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::LeftButton && e->position().x() < 62) {   // the art plays / pauses
            setDown(false);
            emit playRequested();
        } else {
            QAbstractButton::mouseReleaseEvent(e);
        }
        m_press.to(1.0, 480, bounce(2.4));
    }
    void contextMenuEvent(QContextMenuEvent* e) override { emit contextRequested(e->globalPos()); }
    void dragEnterEvent(QDragEnterEvent* e) override
    {
        if (!e->mimeData()->hasFormat(QLatin1String(kTrackMime))) return;
        e->acceptProposedAction();
        m_drop.to(1.0, 220, bounce(2.2));
    }
    void dragMoveEvent(QDragMoveEvent* e) override
    {
        if (e->mimeData()->hasFormat(QLatin1String(kTrackMime))) e->acceptProposedAction();
    }
    void dragLeaveEvent(QDragLeaveEvent*) override { m_drop.to(0.0, 200); }
    void dropEvent(QDropEvent* e) override
    {
        m_drop.to(0.0, 260);
        if (!e->mimeData()->hasFormat(QLatin1String(kTrackMime))) return;
        e->acceptProposedAction();
        emit trackDropped(e->mimeData()->data(QLatin1String(kTrackMime)).toInt());
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
        const qreal hv = m_hover.value(), dr = m_drop.value(), in = m_in.value();
        const QRectF r = QRectF(rect()).adjusted(2, 2, -2, -2);
        p.setOpacity(qBound(0.0, in, 1.0));
        p.translate(r.center() + QPointF(0, (1.0 - in) * 20));
        p.scale(m_press.value() + 0.02 * dr, m_press.value() + 0.02 * dr);
        p.translate(-r.center());

        p.setPen(Qt::NoPen);
        p.setBrush(Theme::mix(Theme::fgA(int(14 + 20 * hv)), Theme::accentA(52), m_sel.value()));
        p.drawRoundedRect(r, 14, 14);
        if (dr > 0.01) {
            p.setBrush(Theme::accentA(int(50 * dr)));
            p.setPen(QPen(Theme::accentA(int(qMin(1.0, dr) * 255)), 2));
            p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 14, 14);
        }

        const QRectF cov(r.left() + 7, r.center().y() - 23, 46, 46);
        if (m_from) drawRecord(&p, QPointF(cov.right() - 4, cov.center().y()), 21,
                               m_covers.isEmpty() ? QPixmap() : m_covers.first(), m_angle);
        drawPlaylistCover(&p, cov, m_covers, 9);
        if (hv > 0.02) {
            p.save();
            p.setOpacity(p.opacity() * hv);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 130));
            p.drawRoundedRect(cov, 9, 9);
            const qreal s = 14 + 6 * hv;
            drawIcon(p, QRectF(cov.center().x() - s / 2, cov.center().y() - s / 2, s, s),
                     m_spin.isActive() ? Ico::Pause : Ico::Play, Qt::white);
            p.restore();
        }

        const qreal tx = cov.right() + (m_from ? 24 : 11), tw = r.right() - 8 - tx;
        const QFont nf = Theme::font(13, QFont::DemiBold), sf = Theme::font(12);
        p.setFont(nf);
        p.setPen(m_from ? Theme::mix(Theme::accent(), Theme::fg(), 0.18) : Theme::fg());
        p.drawText(QRectF(tx, r.center().y() - 18, tw, 18), int(Qt::AlignLeft | Qt::AlignVCenter),
                   QFontMetrics(nf).elidedText(m_name, Qt::ElideRight, int(tw)));
        p.setFont(sf);
        p.setPen(Theme::subtext());
        p.drawText(QRectF(tx, r.center().y() + 1, tw, 17), int(Qt::AlignLeft | Qt::AlignVCenter),
                   QFontMetrics(sf).elidedText(m_sub, Qt::ElideRight, int(tw)));
    }

private:
    QString m_id, m_name, m_sub;
    QVector<QPixmap> m_covers;
    bool   m_selected = false, m_from = false;
    qreal  m_angle = 0;
    QTimer m_spin;
    Tween  m_hover{this}, m_press{this, 1.0}, m_drop{this}, m_sel{this}, m_in{this, 1.0};
};

class SleeveStrip : public TintWidget
{
public:
    Button *create, *import;
    QList<PlaylistSleeve*> sleeves;

    explicit SleeveStrip(QWidget* parent = nullptr) : TintWidget(0.0, 18, parent)
    {
        setFixedHeight(84);
        auto* h = new QHBoxLayout(this);
        h->setContentsMargins(14, 8, 10, 8);
        h->setSpacing(12);

        auto* side = new QVBoxLayout;
        side->setSpacing(2);
        side->addWidget(roleLabel(QStringLiteral("Playlists"), "h3"));
        auto* actions = new QHBoxLayout;
        actions->setSpacing(4);
        create = new Button(QStringLiteral("New"), Button::Soft, Ico::Plus);
        create->setToolTip(QStringLiteral("Create a playlist (Ctrl+N)"));
        import = new Button(QStringLiteral("Import"), Button::Soft, Ico::Import);
        import->setToolTip(QStringLiteral("Import from YouTube (Ctrl+I)"));
        actions->addWidget(create);
        actions->addWidget(import);
        side->addLayout(actions);
        h->addLayout(side);

        m_scroll = new SmoothScrollArea(Qt::Horizontal);
        auto* body = new QWidget;
        m_row = new QHBoxLayout(body);
        m_row->setContentsMargins(0, 2, 0, 2);
        m_row->setSpacing(8);
        m_row->addStretch(1);
        m_scroll->setBody(body);
        h->addWidget(m_scroll, 1);

        m_empty = roleLabel(QStringLiteral("No playlists yet. Make one, or bring yours over from YouTube."), "sub", true);
        h->addWidget(m_empty, 1);
    }

    void clearSleeves()
    {
        for (PlaylistSleeve* s : sleeves) { s->hide(); s->deleteLater(); }
        sleeves.clear();
        refreshEmpty();
    }
    void addSleeve(PlaylistSleeve* s)
    {
        m_row->insertWidget(m_row->count() - 1, s);
        sleeves.push_back(s);
        refreshEmpty();
    }
    void reveal(PlaylistSleeve* s)
    {
        s->appear();
        QTimer::singleShot(30, this, [this, s] { if (sleeves.contains(s)) m_scroll->ensureWidgetVisible(s, 20, 0); });
    }
    void refreshEmpty()
    {
        m_empty->setVisible(sleeves.isEmpty());
        m_scroll->setVisible(!sleeves.isEmpty());
    }

private:
    SmoothScrollArea* m_scroll = nullptr;
    QHBoxLayout* m_row = nullptr;
    QLabel*      m_empty = nullptr;
};

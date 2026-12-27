#pragma once
#include <QtWidgets>
#include <cmath>
#include <functional>
#include "../core/library.h"
#include "controls.h"

// ============================================================================
//  TrackView: the song list. Hover glow, rows that slide in, an equaliser on the
//  current song, drag onto a playlist, and (on playlist pages) drag to reorder.
// ============================================================================

// Column positions shared by the list rows and the header above a playlist.
struct TableCols {
    qreal textX, titleEnd, albumX, addedX, durR, moreX;
    bool  album, added;
    explicit TableCols(const QRectF& r)
    {
        album = r.width() > 560;
        added = r.width() > 800;
        textX = r.left() + 108;
        moreX = r.right() - 24;
        durR  = r.right() - 52;
        addedX = r.right() - 220;
        albumX = r.left() + r.width() * (added ? 0.50 : 0.56);
        titleEnd = album ? albumX - 18 : r.right() - 130;
    }
};

struct RowState {
    virtual ~RowState() = default;
    virtual qreal hoverOf(int id) const = 0;
    virtual qreal appearOf(int id) const = 0;
    virtual qreal offsetOf(int id) const = 0;
    virtual int   currentId() const = 0;
    virtual int   selectedId() const = 0;
    virtual bool  nowPlaying() const = 0;
    virtual bool  tableMode() const = 0;
    virtual qreal clockSec() const = 0;
};

class TrackDelegate : public QStyledItemDelegate
{
public:
    static constexpr int kRowHeight = 60;
    TrackDelegate(const RowState* st, QObject* parent) : QStyledItemDelegate(parent), m_st(st) {}

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return QSize(100, kRowHeight); }

    static QRectF rowRect(const QRect& r) { return QRectF(r).adjusted(8, 2, -14, -2); }

    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& ix) const override
    {
        const int id = ix.data(IdRole).toInt();
        const qreal hov = m_st->hoverOf(id);
        const qreal app = m_st->appearOf(id);
        const bool current = (id == m_st->currentId());
        const bool table = m_st->tableMode();

        p->save();
        p->setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
        p->setOpacity(qBound<qreal>(0.0, app, 1.0));

        QRectF r = rowRect(opt.rect);
        r.translate((1.0 - app) * 24.0, m_st->offsetOf(id));

        p->setPen(Qt::NoPen);
        if (current) {
            p->setBrush(Theme::accentA(30));
            p->drawRoundedRect(r, 14, 14);
        }
        if (table && id == m_st->selectedId()) {
            p->setBrush(Theme::fgA(30));
            p->drawRoundedRect(r, 14, 14);
        }
        if (hov > 0.002) {
            p->setBrush(Theme::fgA(int(20 * hov)));
            p->drawRoundedRect(r, 14, 14);
        }

        // --- leading column: number / play arrow / equaliser
        const QPointF c(r.left() + 28, r.center().y());
        if (current && hov > 0.5) {
            const QRectF ib(c.x() - 9, c.y() - 9, 18, 18);
            drawIcon(*p, ib, m_st->nowPlaying() ? Ico::Pause : Ico::Play, Theme::accent());
        } else if (current) {
            drawEq(p, c);
        } else {
            if (hov < 0.99) {
                QColor nc = Theme::subtext();
                nc.setAlphaF(float(1.0 - hov));
                p->setPen(nc);
                p->setFont(Theme::font(13, QFont::Medium));
                p->drawText(QRectF(r.left(), r.top(), 56, r.height()), Qt::AlignCenter, QString::number(ix.row() + 1));
            }
            if (hov > 0.02) {
                const qreal s = 12 + 6 * hov;
                drawIcon(*p, QRectF(c.x() - s / 2, c.y() - s / 2, s, s), Ico::Play, Theme::fgA(int(255 * hov)));
            }
        }

        // --- cover
        const qreal thumb = 42;
        const QRectF tr(r.left() + 52, r.center().y() - thumb / 2, thumb, thumb);
        drawCover(p, tr, ix.data(CoverRole).value<QPixmap>(), 9);

        // --- text
        const qreal textX = tr.right() + 14;
        const TableCols cols(r);
        const bool showAlbum = table ? cols.album : r.width() > 640;
        const qreal albumX = table ? cols.albumX : r.left() + r.width() * 0.57;
        const qreal durRight = table ? cols.durR : r.right() - 18;
        const qreal titleRight = table ? cols.titleEnd : (showAlbum ? albumX - 18 : durRight - 72);

        const QFont tf = Theme::font(14, QFont::DemiBold);
        const QFont af = Theme::font(13);
        const QFontMetrics tfm(tf), afm(af);
        const int tw = int(qMax<qreal>(10, titleRight - textX));
        const QColor soft = Theme::mix(Theme::subtext(), Theme::fg(), hov * 0.5);

        p->setFont(tf);
        p->setPen(current ? Theme::mix(Theme::accent(), Theme::fg(), 0.18) : Theme::fg());
        p->drawText(QRectF(textX, r.center().y() - 20, tw, 20), int(Qt::AlignLeft | Qt::AlignVCenter),
                    tfm.elidedText(ix.data().toString(), Qt::ElideRight, tw));
        p->setFont(af);
        p->setPen(soft);
        p->drawText(QRectF(textX, r.center().y() + 1, tw, 18), int(Qt::AlignLeft | Qt::AlignVCenter),
                    afm.elidedText(ix.data(ArtistRole).toString(), Qt::ElideRight, tw));

        if (showAlbum) {
            const int aw = int((table && cols.added ? cols.addedX : durRight - 56) - 16 - albumX);
            p->drawText(QRectF(albumX, r.top(), aw, r.height()), int(Qt::AlignLeft | Qt::AlignVCenter),
                        afm.elidedText(ix.data(AlbumRole).toString(), Qt::ElideRight, aw));
        }

        p->setPen(Theme::subtext());
        if (table && cols.added)
            p->drawText(QRectF(cols.addedX, r.top(), 130, r.height()), int(Qt::AlignLeft | Qt::AlignVCenter),
                        addedText(ix.data(kAddedRole).toLongLong()));
        const qint64 dur = ix.data(DurationRole).toLongLong();
        p->drawText(QRectF(durRight - 60, r.top(), 60, r.height()), int(Qt::AlignRight | Qt::AlignVCenter),
                    dur > 0 ? fmtTime(dur) : QStringLiteral("--:--"));
        if (table && hov > 0.02)
            drawIcon(*p, QRectF(cols.moreX - 10, r.center().y() - 10, 20, 20), Ico::More, Theme::fgA(int(255 * hov)));
        p->restore();
    }

private:
    static QString addedText(qint64 ms)
    {
        if (ms <= 0) return QStringLiteral("\u2014");
        const QDateTime when = QDateTime::fromMSecsSinceEpoch(ms);
        const qint64 days = when.date().daysTo(QDate::currentDate());
        if (days <= 0) return QStringLiteral("Today");
        if (days == 1) return QStringLiteral("Yesterday");
        if (days < 28) return QStringLiteral("%1 days ago").arg(days);
        return QLocale(QLocale::English).toString(when.date(), QStringLiteral("d MMM yyyy"));
    }

    void drawEq(QPainter* p, const QPointF& c) const
    {
        p->setPen(Qt::NoPen);
        p->setBrush(Theme::accent());
        const qreal t = m_st->clockSec();
        const bool playing = m_st->nowPlaying();
        static const qreal still[4] = { 5.0, 11.0, 8.0, 4.0 };
        for (int i = 0; i < 4; ++i) {
            const qreal h = playing ? 4.0 + 12.0 * (0.5 + 0.5 * std::sin(t * (6.0 + i * 1.9) + i * 1.7)) : still[i];
            p->drawRoundedRect(QRectF(c.x() - 9 + i * 5, c.y() + 8 - h, 3, h), 1.5, 1.5);
        }
    }

    const RowState* m_st;
};

class TrackView : public QListView, public RowState
{
public:
    explicit TrackView(QWidget* parent = nullptr) : QListView(parent)
    {
        setFrameShape(QFrame::NoFrame);
        viewport()->setAutoFillBackground(false);
        setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setSelectionMode(QAbstractItemView::NoSelection);
        setEditTriggers(QAbstractItemView::NoEditTriggers);
        setContextMenuPolicy(Qt::CustomContextMenu);
        setUniformItemSizes(true);
        setMouseTracking(true);
        setItemDelegate(new TrackDelegate(this, this));

        m_scroll = new QPropertyAnimation(verticalScrollBar(), "value", this);
        m_scroll->setEasingCurve(QEasingCurve::OutCubic);

        m_eq = new QTimer(this);
        m_eq->setInterval(33);
        connect(m_eq, &QTimer::timeout, this, [this] { if (isVisible()) viewport()->update(); });
        m_clock.start();
    }

    std::function<void(int)> onPlay;                 // table mode: number column or double click
    std::function<void(int, QPoint)> onMore;
    std::function<void(int, int)> onReorder;         // from row, to row
    void setTableMode(bool on) { m_table = on; setAcceptDrops(on); viewport()->setAcceptDrops(on); }

    // Rows that just changed place glide from where they were.
    void slide(int id, qreal fromDy)
    {
        Tween* t = tweenFor(m_shift, id);
        t->set(fromDy);
        t->to(0.0, 320, bounce(1.2));
    }
    void setEmptyText(const QString& t) { m_empty = t; viewport()->update(); }

    // false = the list never scrolls by itself (it sits inside a page that scrolls instead)
    void setScrollable(bool s)
    {
        m_scrollable = s;
        setVerticalScrollBarPolicy(s ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
    }

    void setNowPlaying(int id, bool playing)
    {
        m_cur = id;
        m_playing = playing;
        if (playing && id >= 0) { if (!m_eq->isActive()) m_eq->start(); }
        else m_eq->stop();
        viewport()->update();
    }

    // Stagger the given rows in (first 16 only).
    void appearIds(const QVector<int>& ids)
    {
        int n = 0;
        for (int id : ids) {
            if (n >= 16) break;
            Tween* t = tweenFor(m_appear, id);
            t->set(0.0);
            QTimer::singleShot(n * 35, t, [t] { t->to(1.0, 480, QEasingCurve::OutCubic); });
            ++n;
        }
    }

    // RowState
    qreal hoverOf(int id) const override  { Tween* t = m_hover.value(id, nullptr);  return t ? t->value() : 0.0; }
    qreal appearOf(int id) const override { Tween* t = m_appear.value(id, nullptr); return t ? t->value() : 1.0; }
    qreal offsetOf(int id) const override { Tween* t = m_shift.value(id, nullptr);  return t ? t->value() : 0.0; }
    int   currentId() const override      { return m_cur; }
    int   selectedId() const override     { return m_selected; }
    bool  nowPlaying() const override     { return m_playing; }
    bool  tableMode() const override      { return m_table; }
    qreal clockSec() const override       { return m_clock.elapsed() / 1000.0; }

protected:
    void mousePressEvent(QMouseEvent* e) override
    {
        m_pressId = -1;
        if (e->button() == Qt::LeftButton) {
            const QModelIndex ix = indexAt(e->position().toPoint());
            if (ix.isValid()) {
                m_pressId = ix.data(IdRole).toInt();
                m_pressPos = e->position().toPoint();
                m_pressTitle = ix.data().toString();
            }
        }
        QListView::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        if ((e->buttons() & Qt::LeftButton) && m_pressId >= 0
            && (e->position().toPoint() - m_pressPos).manhattanLength() >= QApplication::startDragDistance() * 2) {
            startTrackDrag();
            return;
        }
        QListView::mouseMoveEvent(e);
        updateHover(e->position().toPoint());
    }
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        QListView::mouseReleaseEvent(e);
        if (!m_table || e->button() != Qt::LeftButton) return;
        const QPoint pos = e->position().toPoint();
        const QModelIndex ix = indexAt(pos);
        const int id = m_pressId;
        m_pressId = -1;
        if (!ix.isValid() || ix.data(IdRole).toInt() != id) return;
        m_selected = id;
        viewport()->update();
        const QRectF r = TrackDelegate::rowRect(visualRect(ix));
        if (pos.x() < r.left() + 56) { if (onPlay) onPlay(id); }
        else if (pos.x() > TableCols(r).moreX - 18) { if (onMore) onMore(id, viewport()->mapToGlobal(pos)); }
    }
    void mouseDoubleClickEvent(QMouseEvent* e) override
    {
        if (!m_table || e->button() != Qt::LeftButton) { QListView::mouseDoubleClickEvent(e); return; }
        const QModelIndex ix = indexAt(e->position().toPoint());
        if (ix.isValid() && e->position().x() >= 70 && onPlay) onPlay(ix.data(IdRole).toInt());
    }
    void dragEnterEvent(QDragEnterEvent* e) override { acceptReorder(e); }
    void dragMoveEvent(QDragMoveEvent* e) override
    {
        acceptReorder(e);
        m_dropRow = e->isAccepted() ? dropRow(e->position().toPoint()) : -1;
        viewport()->update();
    }
    void dragLeaveEvent(QDragLeaveEvent*) override { m_dropRow = -1; viewport()->update(); }
    void dropEvent(QDropEvent* e) override
    {
        const int gap = m_dropRow;
        m_dropRow = -1;
        viewport()->update();
        if (e->source() != this || gap < 0) return;
        const int id = e->mimeData()->data(QLatin1String(kTrackMime)).toInt();
        for (int from = 0; from < model()->rowCount(); ++from) {
            if (model()->index(from, 0).data(IdRole).toInt() != id) continue;
            const int to = gap > from ? gap - 1 : gap;
            e->acceptProposedAction();
            if (to != from && onReorder) onReorder(from, to);
            return;
        }
    }
    void leaveEvent(QEvent* e) override
    {
        QListView::leaveEvent(e);
        setHovered(-1);
    }
    void scrollContentsBy(int dx, int dy) override
    {
        QListView::scrollContentsBy(dx, dy);
        if (underMouse()) updateHover(viewport()->mapFromGlobal(QCursor::pos()));
        viewport()->update();
    }
    void wheelEvent(QWheelEvent* e) override
    {
        QScrollBar* sb = verticalScrollBar();
        const int delta = e->pixelDelta().y() != 0 ? e->pixelDelta().y() : e->angleDelta().y();
        if (delta == 0 || !m_scrollable || sb->maximum() == 0) { e->ignore(); return; }   // let the parent page scroll
        const int base = (m_scroll->state() == QAbstractAnimation::Running) ? m_scroll->endValue().toInt() : sb->value();
        m_scroll->stop();
        m_scroll->setStartValue(sb->value());
        m_scroll->setEndValue(qBound(sb->minimum(), base - delta, sb->maximum()));
        m_scroll->setDuration(380);
        m_scroll->start();
        e->accept();
    }
    void paintEvent(QPaintEvent* e) override
    {
        QListView::paintEvent(e);
        if (m_dropRow >= 0 && model()->rowCount() > 0) {
            const bool end = m_dropRow >= model()->rowCount();
            const QRect v = visualRect(model()->index(end ? model()->rowCount() - 1 : m_dropRow, 0));
            QPainter p(viewport());
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(Theme::accent());
            const qreal y = (end ? v.bottom() : v.top()) - 1.5;
            p.drawRoundedRect(QRectF(14, y, viewport()->width() - 34, 3), 1.5, 1.5);
            p.drawEllipse(QPointF(14, y + 1.5), 5, 5);
        }
        if (model() && model()->rowCount() == 0 && !m_empty.isEmpty()) {
            QPainter p(viewport());
            p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
            const QRect area = viewport()->rect();
            const qreal cy = area.center().y() - 30;
            drawRecord(&p, QPointF(area.center().x(), cy - 40), 44, QPixmap(), 0);
            p.setPen(Theme::subtext());
            p.setFont(Theme::font(14, QFont::Medium));
            p.drawText(QRectF(40, cy + 24, area.width() - 80, 90), int(Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap), m_empty);
        }
    }

private:
    void acceptReorder(QDropEvent* e)
    {
        if (m_table && e->source() == this && e->mimeData()->hasFormat(QLatin1String(kTrackMime)))
            e->acceptProposedAction();
        else
            e->ignore();
    }
    int dropRow(const QPoint& pos) const
    {
        const QModelIndex ix = indexAt(pos);
        if (!ix.isValid()) return model()->rowCount();
        return ix.row() + (pos.y() > visualRect(ix).center().y() ? 1 : 0);
    }
    void startTrackDrag()
    {
        const int id = m_pressId;
        const QString title = m_pressTitle;
        m_pressId = -1;
        auto* drag = new QDrag(this);
        auto* md = new QMimeData;
        md->setData(QLatin1String(kTrackMime), QByteArray::number(id));
        drag->setMimeData(md);

        const QFont f = Theme::font(13, QFont::DemiBold);
        const QFontMetrics fm(f);
        const QString txt = fm.elidedText(title, Qt::ElideRight, 220);
        QPixmap pm(fm.horizontalAdvance(txt) + 56, 36);
        pm.fill(Qt::transparent);
        {
            QPainter p(&pm);
            p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(Theme::accent());
            p.drawRoundedRect(QRectF(pm.rect()), 12, 12);
            drawIcon(p, QRectF(12, 10, 16, 16), Ico::Note, Theme::onAccent());
            p.setPen(Theme::onAccent());
            p.setFont(f);
            p.drawText(pm.rect().adjusted(36, 0, -8, 0), int(Qt::AlignLeft | Qt::AlignVCenter), txt);
        }
        drag->setPixmap(pm);
        drag->setHotSpot(QPoint(14, 18));
        setHovered(-1);
        drag->exec(Qt::CopyAction);
    }
    Tween* tweenFor(QHash<int, Tween*>& map, int id)
    {
        Tween* t = map.value(id, nullptr);
        if (!t) {
            t = new Tween(this, 0.0);
            connect(t, &Tween::changed, viewport(), QOverload<>::of(&QWidget::update));
            map.insert(id, t);
        }
        return t;
    }
    void updateHover(const QPoint& vpPos)
    {
        const QModelIndex ix = indexAt(vpPos);
        setHovered(ix.isValid() ? ix.data(IdRole).toInt() : -1);
    }
    void setHovered(int id)
    {
        if (id == m_hoverId) return;
        if (m_hoverId >= 0) tweenFor(m_hover, m_hoverId)->to(0.0, 320);
        if (id >= 0)        tweenFor(m_hover, id)->to(1.0, 150);
        m_hoverId = id;
        viewport()->setCursor(id >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    }

    QHash<int, Tween*> m_hover, m_appear, m_shift;
    bool m_table = false, m_playing = false, m_scrollable = true;
    int  m_selected = -1, m_dropRow = -1, m_hoverId = -1, m_cur = -1, m_pressId = -1;
    QPropertyAnimation* m_scroll = nullptr;
    QTimer*       m_eq = nullptr;
    QElapsedTimer m_clock;
    QString       m_empty, m_pressTitle;
    QPoint        m_pressPos;
};

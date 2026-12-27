#pragma once
#include <QtWidgets>
#include <cmath>
#include <functional>
#include "../core/online.h"
#include "controls.h"

// ============================================================================
//  Right-hand drawers: the play queue and the song details.
// ============================================================================

struct SongInfo
{
    bool    valid = false, online = false;
    QString title, artist, album, videoId, path;
    qint64  durationMs = 0;
    QPixmap cover;
    QColor  tint;

    StreamInfo stream;                                   // YouTube songs (from yt-dlp)

    // local files (from the media backend's tags)
    QString codec, format, genre, year, trackNo;
    int     bitrateKbps = 0;

    // what plays next
    bool    hasNext = false;
    QString nextTitle, nextArtist;
    QPixmap nextCover;
};

// Square artwork with rounded corners.
class CoverView : public QWidget
{
public:
    explicit CoverView(int radius, QWidget* parent = nullptr) : QWidget(parent), m_radius(radius) {}
    void setPixmap(const QPixmap& pm) { m_pm = pm; update(); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal s = qMin(width(), height());
        drawCover(&p, QRectF((width() - s) / 2, (height() - s) / 2, s, s), m_pm, m_radius);
    }

private:
    QPixmap m_pm;
    int     m_radius;
};

class Drawer : public TintWidget
{
public:
    static constexpr int kWidth = 312;
    std::function<void()> onClose;

    Drawer(const QString& heading, qreal tint, const QString& closeTip, QWidget* parent = nullptr)
        : TintWidget(tint, 18, parent)
    {
        setFixedWidth(kWidth);
        body = new QVBoxLayout(this);
        body->setContentsMargins(0, 0, 0, 6);
        body->setSpacing(0);
        auto* head = new QHBoxLayout;
        head->setContentsMargins(18, 12, 10, 4);
        head->addWidget(roleLabel(heading, "h2"), 1);
        auto* x = new IconButton(Ico::Close, 30, closeTip);
        head->addWidget(x);
        body->addLayout(head);
        connect(x, &QAbstractButton::clicked, this, [this] { if (onClose) onClose(); });
    }

protected:
    QVBoxLayout* body;
};

// ---------------------------------------------------------------- queue
class QueueDelegate : public QStyledItemDelegate
{
public:
    static constexpr int kSection = Qt::UserRole, kId = Qt::UserRole + 1, kArtist = Qt::UserRole + 2;
    enum Section { Header, Now, Queued, Rest };
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex& ix) const override
    {
        return QSize(100, ix.data(kSection).toInt() == Header ? 38 : 50);
    }
    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& ix) const override
    {
        p->save();
        p->setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const int sec = ix.data(kSection).toInt();
        const QRectF r = QRectF(opt.rect).adjusted(4, 2, -4, -2);
        const QString title = ix.data(Qt::DisplayRole).toString();
        if (sec == Header) {
            const QFont f = Theme::font(13, QFont::Bold);
            p->setFont(f);
            p->setPen(Theme::subtext());
            p->drawText(r.adjusted(10, 8, -6, 0), int(Qt::AlignLeft | Qt::AlignVCenter),
                        QFontMetrics(f).elidedText(title, Qt::ElideRight, int(r.width()) - 16));
            p->restore();
            return;
        }
        const bool now = sec == Now;
        p->setPen(Qt::NoPen);
        if (now) p->setBrush(Theme::accentA(40));
        else if (opt.state & (QStyle::State_MouseOver | QStyle::State_Selected)) p->setBrush(Theme::fgA(24));
        else p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(r, 12, 12);
        if (sec >= Queued) {                                     // drag handle
            p->setBrush(Theme::fgA((opt.state & QStyle::State_MouseOver) ? 130 : 60));
            for (int i = 0; i < 2; ++i)
                for (int k = 0; k < 3; ++k)
                    p->drawEllipse(QPointF(r.right() - 16 + i * 5, r.center().y() - 5 + k * 5), 1.3, 1.3);
        }
        const int tw = int(r.width()) - 44;
        const QFont tf = Theme::font(13, QFont::DemiBold), af = Theme::font(12);
        p->setFont(tf);
        p->setPen(now ? Theme::mix(Theme::accent(), Theme::fg(), 0.2) : Theme::fg());
        p->drawText(QRectF(r.left() + 12, r.center().y() - 18, tw, 18), int(Qt::AlignLeft | Qt::AlignVCenter),
                    QFontMetrics(tf).elidedText(title, Qt::ElideRight, tw));
        p->setFont(af);
        p->setPen(Theme::subtext());
        p->drawText(QRectF(r.left() + 12, r.center().y() + 1, tw, 17), int(Qt::AlignLeft | Qt::AlignVCenter),
                    QFontMetrics(af).elidedText(ix.data(kArtist).toString(), Qt::ElideRight, tw));
        p->restore();
    }
};

class QueuePanel : public Drawer
{
public:
    struct Row { int id; QString title, artist; };
    std::function<void(bool queued, int index)> onJump;
    std::function<void(const QVector<int>& queued, const QVector<int>& rest)> onEdit;

    explicit QueuePanel(QWidget* parent = nullptr)
        : Drawer(QStringLiteral("Queue"), 0.0, QStringLiteral("Hide the queue"), parent)
    {
        m_list = new QListWidget;
        m_list->setFrameShape(QFrame::NoFrame);
        m_list->setStyleSheet(QStringLiteral("QListWidget{background:transparent;padding:0 4px;}"
                                             "QListWidget::item:hover,QListWidget::item:selected{background:transparent;}"));
        m_list->setItemDelegate(new QueueDelegate(m_list));
        m_list->setMouseTracking(true);
        m_list->setDragDropMode(QAbstractItemView::InternalMove);
        m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_list->setContextMenuPolicy(Qt::CustomContextMenu);
        body->addWidget(m_list, 1);
        m_empty = roleLabel(QStringLiteral("Nothing queued. Play a song, or right-click one and choose \"Add to queue\"."),
                            "sub", true);
        m_empty->setAlignment(Qt::AlignCenter);
        m_empty->setContentsMargins(24, 30, 24, 30);
        body->addWidget(m_empty, 1);

        connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* it) {
            const int sec = it->data(QueueDelegate::kSection).toInt();
            if (sec == QueueDelegate::Queued || sec == QueueDelegate::Rest) {
                const int at = indexIn(it);
                QTimer::singleShot(0, this, [this, sec, at] { if (onJump) onJump(sec == QueueDelegate::Queued, at); });
            }
        });
        connect(m_list, &QWidget::customContextMenuRequested, this, [this](const QPoint& pt) {
            QListWidgetItem* it = m_list->itemAt(pt);
            if (!it || it->data(QueueDelegate::kSection).toInt() < QueueDelegate::Queued) return;
            Menu menu(this);
            QAction* rm = menu.addAction(QStringLiteral("Remove from queue"));
            if (menu.exec(m_list->viewport()->mapToGlobal(pt)) != rm) return;
            delete it;
            emitOrder();
        });
        connect(m_list->model(), &QAbstractItemModel::rowsMoved, this, [this] {
            QTimer::singleShot(0, this, [this] { emitOrder(); });
        });
        show_({}, {}, {}, QString());
    }

    void show_(const QVector<Row>& now, const QVector<Row>& queued, const QVector<Row>& rest, const QString& from)
    {
        const int scroll = m_list->verticalScrollBar()->value();
        m_list->clear();
        if (!now.isEmpty())    section(QStringLiteral("Now playing"), now, QueueDelegate::Now);
        if (!queued.isEmpty()) section(QStringLiteral("Next in queue"), queued, QueueDelegate::Queued);
        if (!rest.isEmpty())   section(QStringLiteral("Next from: ") + from, rest, QueueDelegate::Rest);
        m_list->setVisible(m_list->count() > 0);
        m_empty->setVisible(m_list->count() == 0);
        m_list->verticalScrollBar()->setValue(scroll);
    }

private:
    void section(const QString& title, const QVector<Row>& rows, int s)
    {
        auto* h = new QListWidgetItem(title, m_list);
        h->setData(QueueDelegate::kSection, int(QueueDelegate::Header));
        h->setData(QueueDelegate::kId, s);
        h->setFlags(Qt::ItemIsEnabled | Qt::ItemIsDropEnabled);
        for (const Row& r : rows) {
            auto* it = new QListWidgetItem(r.title, m_list);
            it->setData(QueueDelegate::kSection, s);
            it->setData(QueueDelegate::kId, r.id);
            it->setData(QueueDelegate::kArtist, r.artist);
            it->setToolTip(r.title + QLatin1Char('\n') + r.artist);
            Qt::ItemFlags fl = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
            if (s >= QueueDelegate::Queued) fl |= Qt::ItemIsDragEnabled;
            it->setFlags(fl);
        }
    }
    int indexIn(QListWidgetItem* item) const
    {
        int n = 0;
        for (int i = m_list->row(item) - 1; i >= 0; --i, ++n)
            if (m_list->item(i)->data(QueueDelegate::kSection).toInt() == QueueDelegate::Header) break;
        return n;
    }
    // A row belongs to whichever heading it now sits under.
    void emitOrder()
    {
        QVector<int> q, rest;
        int under = QueueDelegate::Now;
        for (int i = 0; i < m_list->count(); ++i) {
            const QListWidgetItem* it = m_list->item(i);
            const int sec = it->data(QueueDelegate::kSection).toInt();
            if (sec == QueueDelegate::Header) under = it->data(QueueDelegate::kId).toInt();
            else if (sec != QueueDelegate::Now)
                (under == QueueDelegate::Rest ? rest : q).push_back(it->data(QueueDelegate::kId).toInt());
        }
        if (onEdit) onEdit(q, rest);
    }

    QListWidget* m_list = nullptr;
    QLabel*      m_empty = nullptr;
};

// ---------------------------------------------------------------- song details
class InfoPanel : public Drawer
{
public:
    explicit InfoPanel(QWidget* parent = nullptr)
        : Drawer(QStringLiteral("Details"), 0.55, QStringLiteral("Hide (Ctrl+Shift+I)"), parent)
    {
        m_scroll = new SmoothScrollArea;
        auto* page = new QWidget;
        auto* bv = new QVBoxLayout(page);
        bv->setContentsMargins(18, 8, 18, 14);
        bv->setSpacing(0);

        m_empty = roleLabel(QStringLiteral("Nothing playing yet. Play a song to see its details here."), "sub", true);
        m_empty->setAlignment(Qt::AlignCenter);
        m_empty->setContentsMargins(8, 40, 8, 40);
        bv->addWidget(m_empty);

        m_content = new QWidget;
        auto* cv = new QVBoxLayout(m_content);
        cv->setContentsMargins(0, 0, 0, 0);
        cv->setSpacing(0);

        const int cw = kWidth - 36;
        m_cover = new CoverView(16);
        m_cover->setFixedSize(cw, cw);
        cv->addWidget(m_cover);
        cv->addSpacing(14);
        m_title = roleLabel(QString(), "h2", true);
        m_title->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_artist = roleLabel(QString(), "sub", true);
        m_artist->setTextInteractionFlags(Qt::TextSelectableByMouse);
        cv->addWidget(m_title);
        cv->addSpacing(2);
        cv->addWidget(m_artist);
        cv->addSpacing(18);

        m_aboutHead = roleLabel(QStringLiteral("About"), "h3");
        cv->addWidget(m_aboutHead);
        cv->addSpacing(8);
        m_aboutRows = rowsBox(cv);
        cv->addSpacing(18);
        m_sourceHead = roleLabel(QStringLiteral("Stream"), "h3");
        cv->addWidget(m_sourceHead);
        cv->addSpacing(8);
        m_sourceRows = rowsBox(cv);
        cv->addSpacing(10);
        auto* btns = new QHBoxLayout;
        btns->setSpacing(8);
        m_btnA = new Button(QStringLiteral("Open on YouTube"), Button::Soft);
        m_btnB = new Button(QStringLiteral("Copy link"), Button::Soft);
        btns->addWidget(m_btnA);
        btns->addWidget(m_btnB);
        btns->addStretch(1);
        cv->addLayout(btns);
        cv->addSpacing(18);

        m_next = new QWidget;
        auto* nv = new QVBoxLayout(m_next);
        nv->setContentsMargins(0, 0, 0, 0);
        nv->setSpacing(8);
        nv->addWidget(roleLabel(QStringLiteral("Next in queue"), "h3"));
        auto* nr = new QHBoxLayout;
        nr->setSpacing(10);
        m_nextCover = new CoverView(9);
        m_nextCover->setFixedSize(46, 46);
        auto* nt = new QVBoxLayout;
        nt->setSpacing(0);
        m_nextTitle = new ElidedLabel(Theme::font(13, QFont::DemiBold), Theme::Color::fgRole());
        m_nextArtist = new ElidedLabel(Theme::font(12), Theme::Color::subRole());
        nt->addWidget(m_nextTitle);
        nt->addWidget(m_nextArtist);
        nr->addWidget(m_nextCover);
        nr->addLayout(nt, 1);
        nv->addLayout(nr);
        cv->addWidget(m_next);

        bv->addWidget(m_content);
        bv->addStretch(1);
        m_scroll->setBody(page);
        body->addWidget(m_scroll, 1);

        connect(m_btnA, &QAbstractButton::clicked, this, [this] { if (m_actionA) m_actionA(); });
        connect(m_btnB, &QAbstractButton::clicked, this, [this] { if (m_actionB) m_actionB(); });
        setInfo(SongInfo());
    }

    void setInfo(const SongInfo& s)
    {
        m_empty->setVisible(!s.valid);
        m_content->setVisible(s.valid);
        if (!s.valid) { setTint(Theme::defaultTint()); return; }

        const QString key = s.online ? s.videoId : s.path;
        if (key != m_key) { m_key = key; m_scroll->scrollToTop(); }

        setTint(s.tint.isValid() ? s.tint : Theme::defaultTint());
        m_cover->setPixmap(s.cover);
        m_title->setText(s.title);
        m_artist->setText(s.artist);

        clearRows(m_aboutRows);
        addRow(m_aboutRows, QStringLiteral("Album"), s.album);
        addRow(m_aboutRows, QStringLiteral("Duration"), s.durationMs > 0 ? fmtTime(s.durationMs) : QString());
        addRow(m_aboutRows, QStringLiteral("Genre"), s.genre);
        addRow(m_aboutRows, QStringLiteral("Year"), s.year);
        addRow(m_aboutRows, QStringLiteral("Track"), s.trackNo);
        if (s.online) {
            addRow(m_aboutRows, QStringLiteral("Channel"), s.stream.channel);
            if (s.stream.views > 0) addRow(m_aboutRows, QStringLiteral("Views"), QLocale().toString(s.stream.views));
            const QDate d = QDate::fromString(s.stream.uploadDate, QStringLiteral("yyyyMMdd"));
            if (d.isValid()) addRow(m_aboutRows, QStringLiteral("Uploaded"), QLocale().toString(d, QLocale::LongFormat));
        }
        m_aboutHead->setVisible(m_aboutRows->count() > 0);

        clearRows(m_sourceRows);
        m_actionA = m_actionB = nullptr;
        if (s.online) {
            m_sourceHead->setText(QStringLiteral("Stream"));
            addRow(m_sourceRows, QStringLiteral("Source"), QStringLiteral("YouTube"));
            if (s.stream.known()) {
                QStringList fmt;
                const QString codec = prettyCodec(s.stream.codec);
                if (!codec.isEmpty()) fmt << codec;
                if (!s.stream.container.isEmpty()) fmt << s.stream.container.toUpper();
                addRow(m_sourceRows, QStringLiteral("Format"), fmt.join(QStringLiteral(", ")));
                if (s.stream.bitrateKbps > 0)
                    addRow(m_sourceRows, QStringLiteral("Bitrate"), QStringLiteral("%1 kbps").arg(s.stream.bitrateKbps));
                if (s.stream.sampleRate > 0)
                    addRow(m_sourceRows, QStringLiteral("Sample rate"),
                           QStringLiteral("%1 kHz").arg(s.stream.sampleRate / 1000.0, 0, 'f', s.stream.sampleRate % 1000 ? 1 : 0));
            } else {
                addRow(m_sourceRows, QStringLiteral("Format"), QStringLiteral("Loading\u2026"));
            }
            const QString link = s.stream.webUrl.isEmpty()
                ? QStringLiteral("https://www.youtube.com/watch?v=") + s.videoId : s.stream.webUrl;
            m_btnA->setText(QStringLiteral("Open on YouTube"));
            m_btnB->show();
            m_actionA = [link] { QDesktopServices::openUrl(QUrl(link)); };
            m_actionB = [link] { QGuiApplication::clipboard()->setText(link); };
        } else {
            m_sourceHead->setText(QStringLiteral("File"));
            const QFileInfo fi(s.path);
            addRow(m_sourceRows, QStringLiteral("Name"), fi.fileName());
            addRow(m_sourceRows, QStringLiteral("Folder"), QDir::toNativeSeparators(fi.absolutePath()));
            QStringList fmt;
            const QString codec = prettyCodec(s.codec);
            if (!codec.isEmpty()) fmt << codec;
            const QString container = !s.format.isEmpty() ? s.format : fi.suffix().toUpper();
            if (!container.isEmpty() && container.compare(codec, Qt::CaseInsensitive) != 0) fmt << container;
            addRow(m_sourceRows, QStringLiteral("Format"), fmt.join(QStringLiteral(", ")));
            if (s.bitrateKbps > 0)
                addRow(m_sourceRows, QStringLiteral("Bitrate"), QStringLiteral("%1 kbps").arg(s.bitrateKbps));
            if (fi.exists()) addRow(m_sourceRows, QStringLiteral("Size"), prettySize(fi.size()));
            m_btnA->setText(QStringLiteral("Show in folder"));
            m_btnB->hide();
            const QString path = s.path;
            m_actionA = [path] { revealFile(path); };
        }
        m_btnA->updateGeometry();

        m_next->setVisible(s.hasNext);
        if (s.hasNext) {
            m_nextCover->setPixmap(s.nextCover);
            m_nextTitle->setText(s.nextTitle, false);
            m_nextArtist->setText(s.nextArtist, false);
        }
    }

private:
    static QVBoxLayout* rowsBox(QVBoxLayout* into)
    {
        auto* v = new QVBoxLayout;
        v->setSpacing(7);
        into->addLayout(v);
        return v;
    }
    static void clearRows(QVBoxLayout* rows)
    {
        while (QLayoutItem* it = rows->takeAt(0)) {
            if (QWidget* w = it->widget()) { w->hide(); w->deleteLater(); }
            delete it;
        }
    }
    static void addRow(QVBoxLayout* rows, const QString& key, const QString& value)
    {
        if (value.trimmed().isEmpty()) return;
        auto* row = new QWidget;
        auto* h = new QHBoxLayout(row);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(10);
        QLabel* k = roleLabel(key, "small");
        k->setFixedWidth(80);
        k->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        auto* v = new QLabel(value);
        v->setStyleSheet(QStringLiteral("font-size:13px;"));
        v->setWordWrap(true);
        v->setTextInteractionFlags(Qt::TextSelectableByMouse);
        h->addWidget(k, 0, Qt::AlignTop);
        h->addWidget(v, 1);
        rows->addWidget(row);
    }
    static QString prettySize(qint64 b)
    {
        const double mb = b / (1024.0 * 1024.0);
        if (mb >= 1.0) return QStringLiteral("%1 MB").arg(mb, 0, 'f', 1);
        return QStringLiteral("%1 KB").arg(qMax<qint64>(1, b / 1024));
    }
    static QString prettyCodec(const QString& raw)
    {
        const QString c = raw.trimmed().toLower();
        if (c.isEmpty() || c == QLatin1String("none")) return QString();
        if (c.startsWith(QLatin1String("mp4a.40.5")) || c.startsWith(QLatin1String("mp4a.40.29"))) return QStringLiteral("HE-AAC");
        if (c.startsWith(QLatin1String("mp4a")) || c == QLatin1String("aac")) return QStringLiteral("AAC");
        if (c.contains(QLatin1String("opus"))) return QStringLiteral("Opus");
        if (c.contains(QLatin1String("vorbis"))) return QStringLiteral("Vorbis");
        if (c.contains(QLatin1String("flac"))) return QStringLiteral("FLAC");
        if (c.contains(QLatin1String("mp3")) || c.contains(QLatin1String("mpeg"))) return QStringLiteral("MP3");
        if (c.contains(QLatin1String("alac"))) return QStringLiteral("ALAC");
        return raw.trimmed();
    }
    static void revealFile(const QString& path)
    {
#if defined(Q_OS_WIN)
        QProcess::startDetached(QStringLiteral("explorer.exe"),
                                { QStringLiteral("/select,"), QDir::toNativeSeparators(path) });
#elif defined(Q_OS_MACOS)
        QProcess::startDetached(QStringLiteral("open"), { QStringLiteral("-R"), path });
#else
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
#endif
    }

    SmoothScrollArea* m_scroll = nullptr;
    QLabel      *m_empty = nullptr, *m_title = nullptr, *m_artist = nullptr;
    QLabel      *m_aboutHead = nullptr, *m_sourceHead = nullptr;
    QWidget     *m_content = nullptr, *m_next = nullptr;
    CoverView   *m_cover = nullptr, *m_nextCover = nullptr;
    QVBoxLayout *m_aboutRows = nullptr, *m_sourceRows = nullptr;
    Button      *m_btnA = nullptr, *m_btnB = nullptr;
    std::function<void()> m_actionA, m_actionB;
    ElidedLabel *m_nextTitle = nullptr, *m_nextArtist = nullptr;
    QString      m_key;
};

// ============================================================================
//  DrawerArea: the pages plus the two drawers. A drawer pushes the page aside
//  when there is room, and floats over it on narrow windows.
// ============================================================================
class DrawerArea : public QWidget
{
public:
    std::function<void()> onChange;

    DrawerArea(QWidget* content, QueuePanel* queue, InfoPanel* info, QWidget* parent = nullptr)
        : QWidget(parent), m_content(content), m_drawers{ queue, info }
    {
        content->setParent(this);
        for (int i = 0; i < 2; ++i) {
            m_drawers[i]->setParent(this);
            m_drawers[i]->hide();
            m_t[i] = new Tween(this);
            connect(m_t[i], &Tween::changed, this, [this] { place(); });
        }
        queue->onClose = [this] { close(); };
        info->onClose = [this] { close(); };
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    enum Which { None = -1, Queue = 0, Info = 1 };
    Which current() const { return m_open; }

    void open(Which w)
    {
        if (w == m_open) return;
        m_open = w;
        for (int i = 0; i < 2; ++i) {
            if (i == w) {
                m_drawers[i]->show();
                m_drawers[i]->raise();
                m_t[i]->to(1.0, 440, bounce(0.9));
            } else if (m_t[i]->target() > 0.5) {
                m_t[i]->to(0.0, 300, QEasingCurve::InOutCubic);
            }
        }
        if (onChange) onChange();
    }
    void toggle(Which w) { open(w == m_open ? None : w); }
    void close() { open(None); }

protected:
    void resizeEvent(QResizeEvent* e) override
    {
        QWidget::resizeEvent(e);
        place();
    }

private:
    void place()
    {
        const int w = width(), h = height();
        const int full = Drawer::kWidth + 8;
        const bool push = w - full >= 600;
        qreal most = 0;
        for (int i = 0; i < 2; ++i) {
            const qreal t = m_t[i]->value();
            if (t <= 0.001 && m_t[i]->target() == 0.0) { m_drawers[i]->hide(); continue; }
            most = qMax(most, t);
            m_drawers[i]->setSolid(!push);
            m_drawers[i]->setGeometry(w - int(std::round(Drawer::kWidth * t)), 0, Drawer::kWidth, h);
        }
        const int used = push ? int(std::round(full * qBound(0.0, most, 1.0))) : 0;
        m_content->setGeometry(0, 0, w - used, h);
    }

    QWidget* m_content;
    Drawer*  m_drawers[2];
    Tween*   m_t[2];
    Which    m_open = None;
};

#pragma once
#include <QtWidgets>
#include <functional>
#include "../core/library.h"
#include "cards.h"
#include "controls.h"
#include "tracklist.h"

// ============================================================================
//  The top bar and the three main pages: Home / search, Library, Playlist.
//  They build the widgets; MainWindow fills and wires them.
// ============================================================================

// Round profile picture (the signed-in Google / YouTube account).
class AvatarButton : public QAbstractButton
{
public:
    explicit AvatarButton(int size, QWidget* parent = nullptr) : QAbstractButton(parent)
    {
        setFixedSize(size, size);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setAccessibleName(QStringLiteral("Account"));
        bindUpdate(this, { &m_hover });
    }
    void setProfile(const QPixmap& pm, const QString& name, bool signedIn)
    {
        m_pm = pm;
        m_name = name;
        m_in = signedIn;
        update();
    }

protected:
    void enterEvent(QEnterEvent*) override { m_hover.to(1.0, 160); }
    void leaveEvent(QEvent*) override      { m_hover.to(0.0, 260); }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const qreal d = qMin(width(), height()), hot = m_hover.value();
        const QRectF r = QRectF(3, 3, d - 6, d - 6).adjusted(-hot, -hot, hot, hot);
        QPainterPath clip;
        clip.addEllipse(r);
        p.save();
        p.setClipPath(clip);
        if (m_in && !m_pm.isNull()) {
            drawCover(&p, r, m_pm, 0);
        } else if (m_in) {
            p.fillRect(r, Theme::accent());
            p.setFont(Theme::font(int(d * 0.42), QFont::Bold));
            p.setPen(Theme::onAccent());
            const QString t = m_name.trimmed().left(1).toUpper();
            p.drawText(r, Qt::AlignCenter, t.isEmpty() ? QStringLiteral("?") : t);
        } else {
            p.fillRect(r, Theme::fgA(30));
            p.setPen(Qt::NoPen);
            p.setBrush(Theme::subtext());
            const QPointF c = r.center();
            p.drawEllipse(QPointF(c.x(), c.y() - r.height() * 0.14), r.width() * 0.19, r.width() * 0.19);
            p.drawEllipse(QPointF(c.x(), c.y() + r.height() * 0.52), r.width() * 0.38, r.height() * 0.33);
        }
        p.restore();
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(hasFocus() ? Theme::accent() : Theme::fgA(int(40 + 130 * hot)), 1.4));
        p.drawEllipse(r);
    }

private:
    QPixmap m_pm;
    QString m_name;
    bool    m_in = false;
    Tween   m_hover{this};
};

class TopBar : public QWidget
{
public:
    Segmented*    tabs;
    QLineEdit*    search;
    IconButton   *refresh, *themes, *settings;
    AvatarButton* avatar;

    explicit TopBar(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* h = new QHBoxLayout(this);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(8);
        tabs = new Segmented({ QStringLiteral("Home"), QStringLiteral("Library") }, { Ico::Home, Ico::Library });
        search = new QLineEdit;
        search->setPlaceholderText(QStringLiteral("Search YouTube and your playlists"));
        search->setClearButtonEnabled(true);
        search->setFixedHeight(40);
        search->setMaximumWidth(520);
        m_searchIcon = search->addAction(makeIcon(Ico::Search, Theme::subtext()), QLineEdit::LeadingPosition);
        refresh = new IconButton(Ico::Refresh, 38, QStringLiteral("Refresh recommendations"));
        themes = new IconButton(Ico::Palette, 38, QStringLiteral("Themes (Ctrl+T)"));
        settings = new IconButton(Ico::Gear, 38, QStringLiteral("Settings"));
        avatar = new AvatarButton(38);
        h->addWidget(tabs);
        h->addSpacing(4);
        h->addWidget(search, 100);
        h->addStretch(1);
        h->addWidget(refresh);
        h->addWidget(themes);
        h->addWidget(settings);
        h->addWidget(avatar);
        connect(&themeBus(), &ThemeBus::changed, this, [this] { m_searchIcon->setIcon(makeIcon(Ico::Search, Theme::subtext())); });
    }

protected:
    void resizeEvent(QResizeEvent* e) override
    {
        QWidget::resizeEvent(e);
        tabs->setCompact(width() < 600);
    }

private:
    QAction* m_searchIcon = nullptr;
};

// ---------------------------------------------------------------- the yt-dlp setup / update banner
class Banner : public QWidget
{
public:
    QLabel* text;
    Button *primary, *secondary;

    explicit Banner(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* h = new QHBoxLayout(this);
        h->setContentsMargins(16, 12, 12, 12);
        h->setSpacing(8);
        text = roleLabel(QString(), "h3", true);
        primary = new Button(QString(), Button::Primary);
        secondary = new Button(QString(), Button::Ghost);
        h->addWidget(text, 1);
        h->addWidget(primary);
        h->addWidget(secondary);
        setMaximumHeight(0);
        hide();
        connect(&m_t, &Tween::changed, this, [this] {
            const int full = qMax(60, heightForWidth(width()) > 0 ? heightForWidth(width()) : sizeHint().height());
            setMaximumHeight(int(full * qBound(0.0, m_t.value(), 1.0)));
            if (m_t.value() <= 0.001 && m_t.target() == 0.0) hide();
            if (m_t.value() >= 0.999) setMaximumHeight(QWIDGETSIZE_MAX);
        });
    }
    void slide(bool open)
    {
        if (open) {
            show();
            if (m_t.target() < 0.5) m_t.to(1.0, 380);
        } else if (m_t.target() > 0.5) {
            m_t.to(0.0, 260);
        }
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        p.setPen(Qt::NoPen);
        p.setBrush(Theme::accentA(36));
        p.drawRoundedRect(r, 14, 14);
        p.setBrush(Theme::accent());
        p.drawRoundedRect(QRectF(r.left(), r.top() + 10, 4, r.height() - 20), 2, 2);
    }

private:
    Tween m_t{this};
};

// ---------------------------------------------------------------- Home + search results
class HomePage : public TintWidget
{
public:
    QLabel*         greeting;
    Segmented*      chips;
    Banner*         banner;
    QLabel*         status;
    QStackedWidget* views;                 // 0 = feed, 1 = search results

    // feed
    SmoothScrollArea* feedScroll;
    TileGrid*       tiles;
    Shelf          *playlists, *recent, *more, *ytPlaylists, *trending;
    QList<Shelf*>   discover;
    QLabel*         empty;

    // search results
    SmoothScrollArea* resultScroll;
    QWidget        *topWrap, *songsWrap;
    MediaCard*      top;
    TrackView*      songs;
    Shelf          *resultPlaylists, *resultYt, *resultMore;

    HomePage(const QStringList& discoverTitles, QWidget* parent = nullptr) : TintWidget(0.45, 18, parent)
    {
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(12, 14, 4, 4);
        v->setSpacing(8);

        auto* head = new QHBoxLayout;
        head->setContentsMargins(8, 0, 14, 0);
        greeting = roleLabel(QString(), "h1");
        greeting->setMinimumWidth(0);
        greeting->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        head->addWidget(greeting, 1);
        v->addLayout(head);
        auto* chipRow = new QHBoxLayout;
        chipRow->setContentsMargins(8, 0, 8, 0);
        chips = new Segmented({ QStringLiteral("All"), QStringLiteral("Your playlists"),
                                QStringLiteral("Recently played"), QStringLiteral("Discover") });
        chips->setCurrent(0);
        chipRow->addWidget(chips);
        chipRow->addStretch(1);
        v->addLayout(chipRow);

        auto* bannerRow = new QHBoxLayout;
        bannerRow->setContentsMargins(8, 0, 16, 0);
        banner = new Banner;
        bannerRow->addWidget(banner);
        v->addLayout(bannerRow);
        status = roleLabel(QString(), "sub", true);
        status->setContentsMargins(10, 0, 16, 0);
        status->hide();
        v->addWidget(status);

        views = new QStackedWidget;
        v->addWidget(views, 1);

        // ---- feed
        feedScroll = new SmoothScrollArea;
        auto* feed = new QWidget;
        auto* fv = new QVBoxLayout(feed);
        fv->setContentsMargins(0, 6, 8, 16);
        fv->setSpacing(22);
        m_tilesWrap = new QWidget;
        auto* tw = new QVBoxLayout(m_tilesWrap);
        tw->setContentsMargins(8, 0, 8, 0);
        tiles = new TileGrid;
        tw->addWidget(tiles);
        fv->addWidget(m_tilesWrap);
        trending = new Shelf(QStringLiteral("Trending songs"));
        playlists = new Shelf(QStringLiteral("Your playlists"));
        recent = new Shelf(QStringLiteral("Recently played"));
        more = new Shelf(QStringLiteral("More like this"));
        ytPlaylists = new Shelf(QStringLiteral("Playlists for you"));
        for (Shelf* s : { playlists, recent, more, ytPlaylists, trending }) fv->addWidget(s);
        for (const QString& t : discoverTitles) {
            auto* s = new Shelf(t);
            discover.push_back(s);
            fv->addWidget(s);
        }
        empty = roleLabel(QString(), "sub", true);
        empty->setAlignment(Qt::AlignCenter);
        empty->setContentsMargins(30, 50, 30, 50);
        fv->addWidget(empty);
        fv->addStretch(1);
        feedScroll->setBody(feed);
        views->addWidget(feedScroll);

        // ---- results
        resultScroll = new SmoothScrollArea;
        auto* res = new QWidget;
        auto* rv = new QVBoxLayout(res);
        rv->setContentsMargins(0, 6, 8, 16);
        rv->setSpacing(22);
        topWrap = new QWidget;
        auto* hv = new QVBoxLayout(topWrap);
        hv->setContentsMargins(8, 0, 8, 0);
        hv->addWidget(roleLabel(QStringLiteral("Top result"), "h2"));
        top = new MediaCard(MediaCard::Hero, MediaCard::TrackCard);
        hv->addWidget(top);
        rv->addWidget(topWrap);
        songsWrap = new QWidget;
        auto* sv = new QVBoxLayout(songsWrap);
        sv->setContentsMargins(0, 0, 0, 0);
        auto* sh = roleLabel(QStringLiteral("Songs"), "h2");
        sh->setContentsMargins(8, 0, 0, 0);
        sv->addWidget(sh);
        songs = new TrackView;
        songs->setScrollable(false);
        sv->addWidget(songs);
        rv->addWidget(songsWrap);
        resultPlaylists = new Shelf(QStringLiteral("Your playlists"));
        resultYt = new Shelf(QStringLiteral("YouTube playlists"));
        resultMore = new Shelf(QStringLiteral("More results"));
        for (Shelf* s : { resultPlaylists, resultYt, resultMore }) rv->addWidget(s);
        rv->addStretch(1);
        resultScroll->setBody(res);
        views->addWidget(resultScroll);
        topWrap->hide();
        songsWrap->hide();
        refreshGreeting();
    }

    void setTilesVisible(bool on) { m_tilesWrap->setVisible(on); }
    void showView(int i)
    {
        if (views->currentIndex() == i) return;
        PageFade::run(views, [this, i] { views->setCurrentIndex(i); });
        chips->setVisible(i == 0);
        refreshGreeting();
    }
    void setQuery(const QString& q) { m_query = q; refreshGreeting(); }
    void refreshGreeting()
    {
        if (views->currentIndex() == 1) {
            greeting->setText(QStringLiteral("Results for \u201c%1\u201d").arg(m_query));
            return;
        }
        const int h = QTime::currentTime().hour();
        greeting->setText(h < 5 ? QStringLiteral("Still up?")
                        : h < 12 ? QStringLiteral("Good morning")
                        : h < 18 ? QStringLiteral("Good afternoon")
                                 : QStringLiteral("Good evening"));
    }

private:
    QWidget* m_tilesWrap = nullptr;
    QString  m_query;
};

// ---------------------------------------------------------------- the offline library
class LibraryPage : public TintWidget
{
public:
    QLabel*     count;
    PlayButton* play;
    IconButton* shuffle;
    QLineEdit*  filter;
    Button     *addFiles, *addFolder;
    TrackView*  view;

    explicit LibraryPage(QWidget* parent = nullptr) : TintWidget(0.45, 18, parent)
    {
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(6, 14, 4, 6);
        v->setSpacing(10);
        auto* head = new QHBoxLayout;
        head->setContentsMargins(14, 0, 14, 0);
        head->setSpacing(12);
        head->addWidget(roleLabel(QStringLiteral("Your Library"), "h1"));
        count = roleLabel(QString(), "sub");
        count->setMinimumWidth(0);
        head->addWidget(count, 1, Qt::AlignBottom);
        v->addLayout(head);

        auto* bar = new QHBoxLayout;
        bar->setContentsMargins(14, 0, 14, 0);
        bar->setSpacing(8);
        play = new PlayButton(48);
        play->setToolTip(QStringLiteral("Play your library"));
        shuffle = new IconButton(Ico::Shuffle, 38, QStringLiteral("Shuffle"));
        filter = new QLineEdit;
        filter->setPlaceholderText(QStringLiteral("Filter songs"));
        filter->setClearButtonEnabled(true);
        filter->setMaximumWidth(260);
        filter->setMinimumWidth(110);
        addFiles = new Button(QStringLiteral("Add files"), Button::Soft, Ico::File);
        addFiles->setToolTip(QStringLiteral("Add music files (Ctrl+O)"));
        addFolder = new Button(QStringLiteral("Add folder"), Button::Soft, Ico::Folder);
        bar->addWidget(play);
        bar->addWidget(shuffle);
        bar->addSpacing(6);
        bar->addWidget(filter, 1);
        bar->addStretch(1);
        bar->addWidget(addFiles);
        bar->addWidget(addFolder);
        v->addLayout(bar);

        view = new TrackView;
        v->addWidget(view, 1);
    }
};

// ---------------------------------------------------------------- playlist page
class MosaicCover : public QWidget
{
public:
    explicit MosaicCover(QWidget* parent = nullptr) : QWidget(parent) { bindUpdate(this, { &m_out }); }
    void setCovers(const QVector<QPixmap>& v) { m_covers = v; update(); }
    void reveal() { m_out.set(0.0); m_out.to(1.0, 700, bounce(1.3)); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal s = height();
        const QRectF art(0, 0, s, s);
        const qreal peek = qMin<qreal>(width() - s, s * 0.3) * m_out.value();
        if (peek > 1)
            drawRecord(&p, QPointF(s / 2 + peek, s / 2), s / 2 - 3, m_covers.isEmpty() ? QPixmap() : m_covers.first(), 0);
        drawPlaylistCover(&p, art, m_covers, s > 90 ? 14 : 8);
    }

private:
    QVector<QPixmap> m_covers;
    Tween m_out{this, 1.0};
};

class PlaylistHeader : public QWidget
{
public:
    static constexpr int kTall = 178, kShort = 66;
    MosaicCover* cover;
    PlayButton*  play;
    IconButton  *shuffle, *moreBtn;

    explicit PlaylistHeader(QWidget* parent = nullptr) : QWidget(parent)
    {
        cover = new MosaicCover(this);
        m_name = new ElidedLabel(Theme::display(36, QFont::ExtraBold), Theme::Color::fgRole(), Qt::AlignLeft, this);
        m_small = new ElidedLabel(Theme::display(19), Theme::Color::fgRole(), Qt::AlignLeft, this);
        m_meta = new ElidedLabel(Theme::font(13), Theme::Color::subRole(), Qt::AlignLeft, this);
        m_name->setShrinkToFit(24);
        m_small->setShrinkToFit(15);
        play = new PlayButton(50, this);
        shuffle = new IconButton(Ico::Shuffle, 38, QStringLiteral("Shuffle"), this);
        moreBtn = new IconButton(Ico::More, 38, QStringLiteral("Rename or delete"), this);
        setFixedHeight(kTall);
        connect(&m_t, &Tween::changed, this, [this] {
            setFixedHeight(int(kTall + (kShort - kTall) * m_t.value()));
            place();
        });
    }
    void setTexts(const QString& name, const QString& meta)
    {
        m_name->setText(name, false);
        m_small->setText(name, false);
        m_meta->setText(meta, false);
    }
    void setCompact(bool on, bool animate = true)
    {
        const qreal to = on ? 1.0 : 0.0;
        if (std::abs(m_t.target() - to) < 0.01 && animate) return;
        if (animate) m_t.to(to, 280, QEasingCurve::InOutCubic);
        else m_t.set(to);
    }

protected:
    void resizeEvent(QResizeEvent* e) override { QWidget::resizeEvent(e); place(); }

private:
    void place()
    {
        const qreal t = qBound(0.0, m_t.value(), 1.0);
        auto L = [t](qreal a, qreal b) { return int(a + (b - a) * t); };
        const int w = width();
        const int cs = L(146, 46);
        cover->setGeometry(L(20, 16), L(16, 10), int(cs * (1.0 + 0.3 * (1 - t))), cs);
        const int tx = L(20 + 146 * 1.3 + 22, 76);
        const bool shrunk = t > 0.5;
        m_name->setVisible(!shrunk);
        m_meta->setVisible(!shrunk);
        m_small->setVisible(shrunk);
        m_name->setGeometry(tx, 22, qMax(40, w - tx - 16), m_name->height());
        m_meta->setGeometry(tx, 78, qMax(40, w - tx - 16), m_meta->height());
        const int bx = L(tx, w - 150), by = L(108, 8);
        play->setGeometry(bx, by, 50, 50);
        shuffle->setGeometry(bx + 58, by + 6, 38, 38);
        moreBtn->setGeometry(bx + 100, by + 6, 38, 38);
        m_small->setGeometry(tx, 20, qMax(40, bx - tx - 12), m_small->height());
    }

    ElidedLabel *m_name, *m_small, *m_meta;
    Tween m_t{this};
};

class ColumnHeader : public QWidget
{
public:
    explicit ColumnHeader(TrackView* view, QWidget* parent = nullptr) : QWidget(parent), m_view(view) { setFixedHeight(30); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const QRectF r = QRectF(0, 0, m_view->viewport()->width(), height()).adjusted(8, 0, -14, 0);
        const TableCols cols(r);
        p.setFont(Theme::font(12, QFont::DemiBold));
        p.setPen(Theme::subtext());
        const int left = int(Qt::AlignLeft | Qt::AlignVCenter);
        p.drawText(QRectF(r.left(), 0, 56, height()), Qt::AlignCenter, QStringLiteral("#"));
        p.drawText(QRectF(r.left() + 52, 0, 120, height()), left, QStringLiteral("Title"));
        if (cols.album) p.drawText(QRectF(cols.albumX, 0, 120, height()), left, QStringLiteral("Album"));
        if (cols.added) p.drawText(QRectF(cols.addedX, 0, 120, height()), left, QStringLiteral("Date added"));
        p.drawText(QRectF(cols.durR - 80, 0, 80, height()), int(Qt::AlignRight | Qt::AlignVCenter), QStringLiteral("Length"));
        p.setPen(QPen(Theme::line(), 1));
        p.drawLine(QPointF(14, height() - 0.5), QPointF(width() - 18, height() - 0.5));
    }

private:
    TrackView* m_view;
};

class PlaylistPage : public TintWidget
{
public:
    PlaylistHeader* header;
    ColumnHeader*   columns;
    TrackView*      view;

    explicit PlaylistPage(QWidget* parent = nullptr) : TintWidget(0.75, 18, parent)
    {
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(0, 0, 4, 6);
        v->setSpacing(2);
        view = new TrackView;
        view->setTableMode(true);
        header = new PlaylistHeader;
        columns = new ColumnHeader(view);
        v->addWidget(header);
        v->addWidget(columns);
        v->addWidget(view, 1);
        QObject::connect(view->verticalScrollBar(), &QScrollBar::valueChanged, header, [this](int value) {
            // only fold when the list stays scrollable afterwards, or it would flap open and shut
            const int gain = PlaylistHeader::kTall - PlaylistHeader::kShort;
            if (value > 36 && view->verticalScrollBar()->maximum() > gain + 40) header->setCompact(true);
            else if (value <= 4) header->setCompact(false);
        });
    }
    void reset()
    {
        view->verticalScrollBar()->setValue(0);
        header->setCompact(false, false);
        header->cover->reveal();
    }

protected:
    void resizeEvent(QResizeEvent* e) override
    {
        TintWidget::resizeEvent(e);
        columns->update();
    }
};

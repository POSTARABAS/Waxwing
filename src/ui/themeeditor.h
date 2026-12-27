#pragma once
#include <QtWidgets>
#include <functional>
#include "controls.h"

// ============================================================================
//  Theme editor: presets, gradients, colours, panel glass and a custom
//  background picture. Everything applies live; "Done" keeps it and
//  "Cancel" puts the old look back.
// ============================================================================

// A clickable miniature of the app in one theme.
class ThemeSwatch : public QAbstractButton
{
public:
    static constexpr int kW = 148, kH = 112;
    explicit ThemeSwatch(const Theme::Data& d, QWidget* parent = nullptr) : QAbstractButton(parent), m_d(d)
    {
        setCheckable(true);
        setFixedSize(kW, kH);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setAccessibleName(d.name);
        bindUpdate(this, { &m_hover, &m_sel });
        connect(this, &QAbstractButton::toggled, this, [this](bool on) { m_sel.to(on ? 1.0 : 0.0, 340, bounce(2.0)); });
    }
    void setData(const Theme::Data& d) { m_d = d; update(); }
    const Theme::Data& data() const { return m_d; }

protected:
    void enterEvent(QEnterEvent*) override { m_hover.to(1.0, 180); }
    void leaveEvent(QEvent*) override      { m_hover.to(0.0, 280); }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const qreal hv = m_hover.value(), sel = m_sel.value();
        const QRectF pv(5, 5 - 2 * hv, width() - 10, 80);

        p.save();
        QPainterPath clip;
        clip.addRoundedRect(pv, 14, 14);
        p.setClipPath(clip);
        const bool light = Theme::luminance(m_d.bg) > 0.55;
        if (m_d.grad.size() >= 2) p.fillRect(pv, Theme::gradientFor(pv, m_d.grad, m_d.angle));
        else p.fillRect(pv, light ? Theme::mix(m_d.bg, Qt::black, 0.09) : Theme::mix(m_d.bg, Qt::black, 0.45));
        QColor pc = m_d.bg;
        pc.setAlphaF(float(m_d.grad.size() >= 2 ? qBound(0.35, m_d.panel / 100.0, 1.0) : 1.0));
        p.setPen(Qt::NoPen);
        p.setBrush(pc);
        const QRectF deck(pv.left() + 7, pv.top() + 7, 40, pv.height() - 14);
        const QRectF page(deck.right() + 5, deck.top(), pv.right() - deck.right() - 12, deck.height());
        p.drawRoundedRect(deck, 8, 8);
        p.drawRoundedRect(page, 8, 8);
        // record on the deck, two rows on the page
        p.setBrush(QColor(0x0e, 0x0c, 0x12));
        p.drawEllipse(QPointF(deck.center().x(), deck.top() + 21), 14, 14);
        p.setBrush(m_d.accent);
        p.drawEllipse(QPointF(deck.center().x(), deck.top() + 21), 6, 6);
        p.drawRoundedRect(QRectF(deck.center().x() - 8, deck.bottom() - 16, 16, 9), 4, 4);
        const QColor f = light ? QColor(0x1d, 0x18, 0x29) : QColor(Qt::white);
        QColor fl = f; fl.setAlpha(190);
        QColor fl2 = f; fl2.setAlpha(80);
        p.setBrush(fl);
        p.drawRoundedRect(QRectF(page.left() + 9, page.top() + 9, 38, 6), 3, 3);
        p.setBrush(fl2);
        for (int i = 0; i < 3; ++i)
            p.drawRoundedRect(QRectF(page.left() + 9, page.top() + 23 + i * 12, page.width() - 20 - i * 8, 5), 2.5, 2.5);
        p.restore();

        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Theme::fgA(int(34 + 50 * hv)), 1));
        p.drawRoundedRect(pv.adjusted(0.5, 0.5, -0.5, -0.5), 14, 14);
        if (sel > 0.01) {
            p.setPen(QPen(Theme::accent(), 3));
            const qreal g = 3.0 * sel;
            p.drawRoundedRect(pv.adjusted(-g, -g, g, g), 14 + g, 14 + g);
        }
        p.setPen(isChecked() ? Theme::fg() : Theme::subtext());
        const QFont nf = Theme::font(13, isChecked() ? QFont::Bold : QFont::Medium);
        p.setFont(nf);
        p.drawText(QRectF(0, 90, width(), 20), Qt::AlignCenter,
                   QFontMetrics(nf).elidedText(m_d.name, Qt::ElideRight, width()));
    }

private:
    Theme::Data m_d;
    Tween m_hover{this}, m_sel{this};
};

// Fixed-size children laid out in as many columns as fit.
class WrapGrid : public QWidget
{
public:
    WrapGrid(int cellW, int cellH, int gap, QWidget* parent = nullptr) : QWidget(parent), m_w(cellW), m_h(cellH), m_gap(gap)
    {
        QSizePolicy sp(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setSizePolicy(sp);
    }
    void add(QWidget* w) { w->setParent(this); m_items.push_back(w); w->show(); place(); }
    QSize sizeHint() const override        { return QSize(m_w * 4 + m_gap * 3, height()); }
    QSize minimumSizeHint() const override { return QSize(m_w, m_h); }

protected:
    void resizeEvent(QResizeEvent* e) override { QWidget::resizeEvent(e); place(); }

private:
    void place()
    {
        const int cols = qMax(1, (width() + m_gap) / (m_w + m_gap));
        for (int i = 0; i < m_items.size(); ++i)
            m_items[i]->move((i % cols) * (m_w + m_gap), (i / cols) * (m_h + m_gap));
        const int rows = (int(m_items.size()) + cols - 1) / cols;
        const int h = rows * m_h + qMax(0, rows - 1) * m_gap;
        if (h != height()) setFixedHeight(h);
    }
    int m_w, m_h, m_gap;
    QList<QWidget*> m_items;
};

// A button that shows a colour and opens the colour picker.
class ColorButton : public QAbstractButton
{
public:
    std::function<void(const QColor&)> onPicked;
    explicit ColorButton(const QString& label, QWidget* parent = nullptr) : QAbstractButton(parent)
    {
        setText(label);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setFixedSize(132, 40);
        bindUpdate(this, { &m_hover });
        connect(this, &QAbstractButton::clicked, this, [this] {
            const QColor c = QColorDialog::getColor(m_c, window(), text(), QColorDialog::DontUseNativeDialog);
            if (!c.isValid() || c == m_c) return;
            m_c = c;
            update();
            if (onPicked) onPicked(c);
        });
    }
    void setColor(const QColor& c) { m_c = c; update(); }

protected:
    void enterEvent(QEnterEvent*) override { m_hover.to(1.0, 160); }
    void leaveEvent(QEvent*) override      { m_hover.to(0.0, 260); }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        if (!isEnabled()) p.setOpacity(0.4);
        p.setPen(hasFocus() ? QPen(Theme::accent(), 2) : QPen(Qt::NoPen));
        p.setBrush(Theme::fgA(int(18 + 20 * m_hover.value())));
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 12, 12);
        p.setPen(QPen(Theme::fgA(90), 1));
        p.setBrush(m_c);
        p.drawEllipse(QRectF(10, height() / 2.0 - 11, 22, 22));
        p.setPen(Theme::fg());
        p.setFont(Theme::font(13, QFont::DemiBold));
        p.drawText(QRectF(42, 0, width() - 46, height()), int(Qt::AlignLeft | Qt::AlignVCenter), text());
    }

private:
    QColor m_c{Qt::gray};
    Tween  m_hover{this};
};

class ThemeEditor : public QWidget
{
public:
    std::function<void()> onDone;

    explicit ThemeEditor(QWidget* parent = nullptr) : QWidget(parent), m_orig(Theme::cur()), m_d(Theme::cur())
    {
        // the custom slot starts from what the user saved before, or from the current look
        {
            QSettings s;
            s.beginGroup(QStringLiteral("theme"));
            const QByteArray js = s.value(QStringLiteral("custom")).toByteArray();
            m_custom = js.isEmpty() ? m_d : Theme::fromJson(QJsonDocument::fromJson(js).object());
            m_custom.id = QStringLiteral("custom");
            m_custom.name = QStringLiteral("Custom");
            if (m_d.id == QLatin1String("custom")) m_custom = m_d;
        }
        seedGradient();
        m_timer.setSingleShot(true);
        connect(&m_timer, &QTimer::timeout, this, [this] { flush(); });

        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(8);

        auto* scroll = new SmoothScrollArea;
        auto* body = new QWidget;
        auto* bl = new QVBoxLayout(body);
        bl->setContentsMargins(4, 2, 14, 6);
        bl->setSpacing(10);
        scroll->setBody(body);
        root->addWidget(scroll, 1);

        bl->addWidget(roleLabel(QStringLiteral("Pick a theme, then fine-tune it. Everything updates live."), "sub", true));

        // ---- presets
        auto* grid = new WrapGrid(ThemeSwatch::kW, ThemeSwatch::kH, 10);
        for (const Theme::Data& p : Theme::presets()) {
            auto* sw = new ThemeSwatch(p);
            m_swatches.push_back(sw);
            grid->add(sw);
            const QString id = p.id;
            connect(sw, &QAbstractButton::clicked, this, [this, id] { pickPreset(id); });
        }
        m_customSwatch = new ThemeSwatch(m_custom);
        grid->add(m_customSwatch);
        connect(m_customSwatch, &QAbstractButton::clicked, this, [this] { pickPreset(QStringLiteral("custom")); });
        bl->addWidget(grid);

        // ---- colours
        bl->addSpacing(8);
        bl->addWidget(roleLabel(QStringLiteral("Colors"), "h2"));
        auto* colRow = new QHBoxLayout;
        colRow->setSpacing(10);
        m_accentBtn = new ColorButton(QStringLiteral("Accent"));
        m_bgBtn = new ColorButton(QStringLiteral("Background"));
        colRow->addWidget(m_accentBtn);
        colRow->addWidget(m_bgBtn);
        colRow->addStretch(1);
        bl->addLayout(colRow);
        m_accentBtn->onPicked = [this](const QColor& c) { toCustom(); m_d.accent = c; changed(true); };
        m_bgBtn->onPicked = [this](const QColor& c) { toCustom(); m_d.bg = c; changed(true); };
        m_tint = new Toggle(QStringLiteral("Tint the player with the colours of the current album art"));
        bl->addWidget(m_tint);
        connect(m_tint, &QAbstractButton::toggled, this, [this](bool on) { if (m_syncing) return; toCustom(); m_d.coverTint = on; changed(false); });

        // ---- gradient
        bl->addSpacing(8);
        bl->addWidget(roleLabel(QStringLiteral("Gradient backdrop"), "h2"));
        m_gradOn = new Toggle(QStringLiteral("Show a gradient behind the panels"));
        bl->addWidget(m_gradOn);
        auto* gRow = new QHBoxLayout;
        gRow->setSpacing(10);
        const QStringList gl = { QStringLiteral("Start"), QStringLiteral("Middle"), QStringLiteral("End") };
        for (int k = 0; k < 3; ++k) {
            m_gradBtn[k] = new ColorButton(gl[k]);
            gRow->addWidget(m_gradBtn[k]);
            m_gradBtn[k]->onPicked = [this, k](const QColor& c) {
                toCustom();
                m_gradDraft[k] = c;
                if (m_gradOn->isChecked()) m_d.grad = gradFromDraft();
                changed(false);
            };
        }
        gRow->addStretch(1);
        bl->addLayout(gRow);
        m_angle = slider(bl, QStringLiteral("Angle"), 0, 360, QStringLiteral("\u00B0"));
        connect(m_gradOn, &QAbstractButton::toggled, this, [this](bool on) {
            if (m_syncing) return;
            toCustom();
            m_d.grad = on ? gradFromDraft() : QVector<QColor>();
            if (on && m_d.panel > 70) m_d.panel = 60;       // the gradient only shows through glassy panels
            syncEnabled();
            changed(false);
            syncSliders();
        });
        connect(m_angle, &QSlider::valueChanged, this, [this](int v) { if (m_syncing) return; toCustom(); m_d.angle = v; changed(false); });

        // ---- panels
        bl->addSpacing(8);
        bl->addWidget(roleLabel(QStringLiteral("Panels"), "h2"));
        m_panel = slider(bl, QStringLiteral("Panel opacity"), 20, 100, QStringLiteral("%"));
        bl->addWidget(roleLabel(QStringLiteral("Lower it to let the gradient or your background image shine through."), "small", true));
        connect(m_panel, &QSlider::valueChanged, this, [this](int v) {
            if (m_syncing) return;
            if (!m_d.image.isEmpty()) { m_d.imgPanel = v; }
            else { toCustom(); m_d.panel = v; }
            changed(false);
        });

        // ---- background image
        bl->addSpacing(8);
        bl->addWidget(roleLabel(QStringLiteral("Background image"), "h2"));
        auto* imgRow = new QHBoxLayout;
        imgRow->setSpacing(10);
        auto* choose = new Button(QStringLiteral("Choose image\u2026"), Button::Soft, Ico::File);
        m_removeImg = new Button(QStringLiteral("Remove"), Button::Ghost, Ico::Close);
        m_imgName = roleLabel(QString(), "small");
        imgRow->addWidget(choose);
        imgRow->addWidget(m_removeImg);
        imgRow->addWidget(m_imgName, 1);
        bl->addLayout(imgRow);
        m_imgError = roleLabel(QString(), "error", true);
        m_imgError->hide();
        bl->addWidget(m_imgError);
        m_blur = slider(bl, QStringLiteral("Blur"), 0, 40, QString());
        m_dim = slider(bl, QStringLiteral("Dim"), 0, 90, QStringLiteral("%"));
        connect(choose, &QPushButton::clicked, this, [this] { chooseImage(); });
        connect(m_removeImg, &QPushButton::clicked, this, [this] { m_d.image.clear(); syncAll(); changed(false); });
        connect(m_blur, &QSlider::valueChanged, this, [this](int v) { if (m_syncing) return; m_d.blur = v; changed(false); });
        connect(m_dim, &QSlider::valueChanged, this, [this](int v) { if (m_syncing) return; m_d.dim = v; changed(false); });
        bl->addStretch(1);

        // ---- footer
        auto* row = new QHBoxLayout;
        auto* reset = new Button(QStringLiteral("Reset to default"), Button::Ghost, Ico::Refresh);
        auto* cancel = new Button(QStringLiteral("Cancel"), Button::Soft);
        auto* done = new Button(QStringLiteral("Done"), Button::Primary);
        row->addWidget(reset);
        row->addStretch(1);
        row->addWidget(cancel);
        row->addWidget(done);
        root->addLayout(row);
        connect(reset, &QPushButton::clicked, this, [this] { resetDefault(); });
        connect(cancel, &QPushButton::clicked, this, [this] { reject(); });
        connect(done, &QPushButton::clicked, this, [this] { accept(); });

        syncAll();
    }

    void accept()
    {
        m_timer.stop();
        Theme::setTheme(m_d, true, true);
        if (m_d.id == QLatin1String("custom")) m_custom = m_d;
        cleanupImages(m_d.image);              // old managed background copies that are no longer in use
        if (onDone) onDone();
    }
    void reject()
    {
        m_timer.stop();
        Theme::setTheme(m_orig, false, true);
        cleanupImages(m_orig.image);
        if (onDone) onDone();
    }

private:
    QSlider* slider(QVBoxLayout* into, const QString& label, int lo, int hi, const QString& unit)
    {
        auto* row = new QHBoxLayout;
        row->setSpacing(12);
        QLabel* l = roleLabel(label, "sub");
        l->setFixedWidth(110);
        auto* s = new QSlider(Qt::Horizontal);
        s->setRange(lo, hi);
        s->setCursor(Qt::PointingHandCursor);
        s->setMaximumWidth(420);
        QLabel* v = roleLabel(QString::number(lo) + unit, "small");
        v->setFixedWidth(46);
        v->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        connect(s, &QSlider::valueChanged, v, [v, unit](int x) { v->setText(QString::number(x) + unit); });
        row->addWidget(l);
        row->addWidget(s, 1);
        row->addWidget(v);
        row->addStretch(0);
        into->addLayout(row);
        return s;
    }

    void seedGradient()
    {
        if (m_d.grad.size() >= 2) {
            m_gradDraft[0] = m_d.grad.first();
            m_gradDraft[2] = m_d.grad.last();
            m_gradDraft[1] = m_d.grad.size() > 2 ? m_d.grad[m_d.grad.size() / 2]
                                                 : Theme::mix(m_gradDraft[0], m_gradDraft[2], 0.5);
        } else {
            m_gradDraft[0] = m_d.accent;
            m_gradDraft[2] = Theme::mix(m_d.accent, QColor(Qt::black), 0.75);
            m_gradDraft[1] = Theme::mix(m_gradDraft[0], m_gradDraft[2], 0.5);
        }
    }
    QVector<QColor> gradFromDraft() const { return { m_gradDraft[0], m_gradDraft[1], m_gradDraft[2] }; }

    // Editing any control turns the current theme into the "Custom" one (seeded from what you were looking at).
    void toCustom()
    {
        if (m_d.id == QLatin1String("custom")) return;
        m_d.id = QStringLiteral("custom");
        m_d.name = QStringLiteral("Custom");
    }

    void pickPreset(const QString& id)
    {
        const Theme::Data keep = m_d;
        if (id == QLatin1String("custom")) {
            Theme::Data c = m_custom;
            c.image = keep.image; c.blur = keep.blur; c.dim = keep.dim; c.imgPanel = keep.imgPanel;
            m_d = c;
        } else if (const Theme::Data* p = Theme::findPreset(id)) {
            if (keep.id == QLatin1String("custom")) m_custom = keep;
            Theme::Data n = *p;
            n.image = keep.image; n.blur = keep.blur; n.dim = keep.dim; n.imgPanel = keep.imgPanel;
            m_d = n;
        }
        seedGradient();
        syncAll();
        changed(true);
    }

    void resetDefault()
    {
        if (m_d.id == QLatin1String("custom")) m_custom = m_d;
        m_d = *Theme::findPreset(QStringLiteral("waxwing"));
        seedGradient();
        syncAll();
        changed(true);
    }

    void imageError(const QString& t) { m_imgError->setText(t); m_imgError->show(); }

    void chooseImage()
    {
        QSettings s;
        const QString start = s.value(QStringLiteral("lastBgDir"),
                                      QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).toString();
        const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Choose a background image"), start,
            QStringLiteral("Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.tif *.tiff);;All files (*)"));
        if (f.isEmpty()) return;
        m_imgError->hide();
        s.setValue(QStringLiteral("lastBgDir"), QFileInfo(f).absolutePath());
        if (!QImageReader(f).canRead()) { imageError(QStringLiteral("That file couldn't be read as an image.")); return; }
        // keep our own copy so moving or deleting the original never breaks the theme
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/backgrounds");
        QDir().mkpath(dir);
        const QString dest = dir + QStringLiteral("/background-%1.%2")
                                       .arg(QDateTime::currentMSecsSinceEpoch()).arg(QFileInfo(f).suffix().toLower());
        if (!QFile::copy(f, dest)) { imageError(QStringLiteral("Couldn't copy the image into Waxwing's data folder.")); return; }
        m_d.image = dest;
        syncAll();
        changed(false);
    }

    // Deletes background copies made earlier that nothing points at any more.
    void cleanupImages(const QString& keep)
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/backgrounds");
        const QStringList files = QDir(dir).entryList({ QStringLiteral("background-*") }, QDir::Files);
        const QString keepName = keep.isEmpty() ? QString() : QFileInfo(keep).fileName();
        for (const QString& n : files)
            if (n != keepName) QFile::remove(dir + QLatin1Char('/') + n);
    }

    void changed(bool restyle)
    {
        m_restyle = m_restyle || restyle;
        m_customSwatch->setData(m_d.id == QLatin1String("custom") ? m_d : m_custom);
        markSwatches();
        m_timer.start(restyle ? 0 : 40);
    }
    void flush()
    {
        Theme::setTheme(m_d, false, m_restyle);
        m_restyle = false;
    }
    void markSwatches()
    {
        for (ThemeSwatch* s : m_swatches) s->setChecked(s->data().id == m_d.id);
        m_customSwatch->setChecked(m_d.id == QLatin1String("custom"));
    }
    void syncEnabled()
    {
        const bool on = m_d.grad.size() >= 2;
        for (auto* b : m_gradBtn) b->setEnabled(on);
        m_angle->setEnabled(on);
        const bool img = !m_d.image.isEmpty();
        m_blur->setEnabled(img);
        m_dim->setEnabled(img);
        m_removeImg->setEnabled(img);
    }
    void syncSliders()
    {
        const bool was = m_syncing;
        m_syncing = true;
        const bool img = !m_d.image.isEmpty();
        m_panel->setValue(img ? m_d.imgPanel : m_d.panel);
        m_angle->setValue(m_d.angle);
        m_blur->setValue(m_d.blur);
        m_dim->setValue(m_d.dim);
        m_syncing = was;
    }
    void syncAll()
    {
        m_accentBtn->setColor(m_d.accent);
        m_bgBtn->setColor(m_d.bg);
        for (int k = 0; k < 3; ++k) m_gradBtn[k]->setColor(m_gradDraft[k]);
        m_syncing = true;
        m_tint->setChecked(m_d.coverTint);
        m_gradOn->setChecked(m_d.grad.size() >= 2);
        syncSliders();
        m_syncing = false;
        m_imgName->setText(m_d.image.isEmpty() ? QStringLiteral("No image") : QFileInfo(m_d.image).fileName());
        syncEnabled();
        m_customSwatch->setData(m_d.id == QLatin1String("custom") ? m_d : m_custom);
        markSwatches();
    }

    Theme::Data m_orig, m_d, m_custom;
    QColor m_gradDraft[3];
    QList<ThemeSwatch*> m_swatches;
    ThemeSwatch* m_customSwatch = nullptr;
    ColorButton *m_accentBtn = nullptr, *m_bgBtn = nullptr;
    ColorButton* m_gradBtn[3] = { nullptr, nullptr, nullptr };
    Toggle      *m_tint = nullptr, *m_gradOn = nullptr;
    QSlider     *m_angle = nullptr, *m_panel = nullptr, *m_blur = nullptr, *m_dim = nullptr;
    Button*      m_removeImg = nullptr;
    QLabel      *m_imgName = nullptr, *m_imgError = nullptr;
    QTimer m_timer;
    bool m_restyle = false;
    bool m_syncing = false;
};

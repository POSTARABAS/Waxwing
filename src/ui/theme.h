#pragma once
#include <QtWidgets>
#include <cmath>

// ============================================================================
//  Theme engine
//
//  A theme is a surface colour, an accent, an optional gradient, the opacity of
//  the panels and an optional background picture. Custom-painted widgets read
//  the colour tokens below while painting; the few native controls (text boxes,
//  menus, lists) are styled by one stylesheet that is rebuilt on theme change.
// ============================================================================
namespace Theme {

inline QColor mix(const QColor& a, const QColor& b, qreal t)
{
    t = qBound<qreal>(0.0, t, 1.0);
    return QColor::fromRgbF(float(a.redF()   + (b.redF()   - a.redF())   * t),
                            float(a.greenF() + (b.greenF() - a.greenF()) * t),
                            float(a.blueF()  + (b.blueF()  - a.blueF())  * t),
                            float(a.alphaF() + (b.alphaF() - a.alphaF()) * t));
}
inline qreal luminance(const QColor& c)
{
    return 0.2126 * c.redF() + 0.7152 * c.greenF() + 0.0722 * c.blueF();
}

struct Data {
    QString id = QStringLiteral("waxwing");
    QString name = QStringLiteral("Waxwing");
    QColor  bg{0x23, 0x1C, 0x30};          // panel colour; decides light / dark text
    QColor  accent{0xFF, 0x6A, 0x5C};
    QVector<QColor> grad;                  // 2+ stops = gradient behind the panels
    int     angle = 160;                   // degrees: 0 = left to right, 90 = top to bottom
    bool    coverTint = true;              // tint pages with the current album art
    int     panel = 100;                   // panel opacity (%) - below 100 lets the backdrop show through

    // user background (independent of the chosen theme)
    QString image;
    int     blur = 12;                     // 0..40
    int     dim = 45;                      // 0..90 (%)
    int     imgPanel = 62;                 // panel opacity (%) while an image is set
};

inline Data& cur() { static Data d; return d; }

inline bool isLight()          { return luminance(cur().bg) > 0.55; }
inline bool hasImage()         { return !cur().image.isEmpty(); }
inline qreal panelAlpha()      { return qBound(0.15, (hasImage() ? cur().imgPanel : cur().panel) / 100.0, 1.0); }

inline QColor bg()             { return cur().bg; }
inline QColor accent()         { return cur().accent; }
inline QColor fg()             { return isLight() ? QColor(0x1D, 0x18, 0x29) : QColor(0xF5, 0xF1, 0xF8); }
inline QColor fgA(int a)       { QColor c = fg(); c.setAlpha(qBound(0, a, 255)); return c; }
inline QColor contrast(const QColor& c) { return luminance(c) > 0.55 ? QColor(0x1D, 0x14, 0x22) : QColor(Qt::white); }
inline QColor onAccent()       { return contrast(accent()); }
inline QColor accentA(int a)   { QColor c = accent(); c.setAlpha(qBound(0, a, 255)); return c; }
// The second brand colour, derived from the accent so custom themes stay coherent
// (vermilion gives the yellow of a waxwing's tail).
inline QColor accent2()
{
    const QColor a = accent();
    const int h = a.hslHue() < 0 ? 40 : (a.hslHue() + 38) % 360;
    return QColor::fromHsl(h, qMax(150, a.hslSaturation()), qBound(120, a.lightness() + 8, 185));
}
inline QColor greyAt(qreal l)  { return mix(bg(), fg(), l); }
inline QColor subtext()        { return greyAt(0.62); }
inline QColor line()           { return fgA(isLight() ? 28 : 22); }
inline QColor canvas()         { return isLight() ? mix(bg(), QColor(0x5a, 0x50, 0x70), 0.11) : mix(bg(), QColor(Qt::black), 0.45); }

struct Color {
    enum Kind { Fixed, Fg, Sub, FgA };
    Kind   kind = Fixed;
    QColor c;
    int    a = 255;
    Color(const QColor& q) : c(q) {}
    Color(Qt::GlobalColor g) : c(g) {}
    static Color fgRole()            { Color k{QColor()}; k.kind = Fg;  return k; }
    static Color subRole()           { Color k{QColor()}; k.kind = Sub; return k; }
    static Color fgAlpha(int alpha)  { Color k{QColor()}; k.kind = FgA; k.a = alpha; return k; }
    QColor get() const
    {
        switch (kind) {
        case Fg:  return fg();
        case Sub: return subtext();
        case FgA: return fgA(a);
        default:  return c;
        }
    }
};

// ---------------------------------------------------------------- type
inline void loadFonts()
{
    for (const char* n : { "text-400", "text-500", "text-600", "text-700", "display-700", "display-800" })
        QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/%1.ttf").arg(QLatin1String(n)));
}
inline QFont make(const char* family, int px, QFont::Weight w)
{
    QFont f;
    f.setFamilies({ QLatin1String(family), "Segoe UI", "Noto Sans", "Arial" });
    f.setPixelSize(px);
    f.setWeight(w);
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}
inline QFont font(int px, QFont::Weight w = QFont::Normal)    { return make("Waxwing Text", px, w); }
inline QFont display(int px, QFont::Weight w = QFont::Bold)   { return make("Waxwing Display", px, w); }

// Pleasant, dark-ish tint derived from cover art (used for the page gradients).
inline QColor defaultTint() { return QColor(0x5b, 0x34, 0x6e); }

inline QColor tintFrom(const QImage& src)
{
    if (src.isNull()) return defaultTint();
    QImage s = src.scaled(24, 24, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                   .convertToFormat(QImage::Format_RGB32);
    qint64 r = 0, g = 0, b = 0;
    for (int y = 0; y < s.height(); ++y)
        for (int x = 0; x < s.width(); ++x) {
            QRgb c = s.pixel(x, y);
            r += qRed(c); g += qGreen(c); b += qBlue(c);
        }
    const int n = s.width() * s.height();
    QColor c(int(r / n), int(g / n), int(b / n));
    float h = float(c.hsvHueF());
    float sat = float(c.hsvSaturationF());
    float v = float(c.valueF());
    if (h < 0) h = 0;
    sat = qMin(1.0f, sat * 1.25f);
    v = qBound(0.32f, v, 0.62f);
    return QColor::fromHsvF(h, sat, v);
}

// ---------------------------------------------------------------- gradient helper
inline QLinearGradient gradientFor(const QRectF& r, const QVector<QColor>& stops, int angleDeg)
{
    const qreal a = qDegreesToRadians(qreal(angleDeg));
    const QPointF dir(std::cos(a), std::sin(a));
    const qreal len = std::abs(r.width() * dir.x()) + std::abs(r.height() * dir.y());
    const QPointF c = r.center();
    QLinearGradient g(c - dir * (len / 2.0), c + dir * (len / 2.0));
    const int n = int(stops.size());
    for (int i = 0; i < n; ++i) g.setColorAt(n > 1 ? qreal(i) / (n - 1) : 0.0, stops[i]);
    return g;
}

// ---------------------------------------------------------------- presets
inline Data makeTheme(const char* id, const char* name, const char* bg, const char* accent,
                      std::initializer_list<const char*> grad = {}, int angle = 160,
                      bool tint = true, int panel = 100)
{
    Data d;
    d.id = QString::fromLatin1(id);
    d.name = QString::fromUtf8(name);
    d.bg = QColor(QLatin1String(bg));
    d.accent = QColor(QLatin1String(accent));
    for (const char* g : grad) d.grad.push_back(QColor(QLatin1String(g)));
    d.angle = angle;
    d.coverTint = tint;
    d.panel = panel;
    return d;
}

inline const QVector<Data>& presets()
{
    static const QVector<Data> list = {
        makeTheme("waxwing",  "Waxwing",      "#231c30", "#ff6a5c"),
        makeTheme("amoled",   "AMOLED Black", "#000000", "#ffc247", {}, 160, false),
        makeTheme("midnight", "Midnight",     "#101a33", "#6e9bff"),
        makeTheme("graphite", "Graphite",     "#222428", "#f2b84b"),
        makeTheme("aurora",   "Aurora",       "#0e2124", "#3ee6b0", { "#0b5d57", "#1d8a6b", "#3a2a8f" }, 135, false, 62),
        makeTheme("sunset",   "Sunset",       "#261322", "#ff8a5b", { "#ff7e5f", "#d4407c", "#5b2a86" }, 150, false, 60),
        makeTheme("ocean",    "Ocean",        "#0c1c2c", "#36c5f0", { "#0a4d80", "#1b8fd1", "#0b1f3a" }, 160, false, 62),
        makeTheme("rose",     "Rose",         "#29121c", "#ff5c8a", { "#ff5c8a", "#b0245a", "#3b0d2a" }, 145, false, 60),
        makeTheme("neon",     "Neon Nights",  "#150f2c", "#c07bff", { "#3a0ca3", "#7209b7", "#f72585" }, 135, false, 60),
        makeTheme("forest",   "Forest",       "#122018", "#8fe09d", { "#1b5e3b", "#2d8a5f", "#081c15" }, 165, false, 62),
        makeTheme("ember",    "Ember",        "#21130e", "#ffb020", { "#8a2b0b", "#d9541e", "#1a0a05" }, 155, false, 60),
        makeTheme("daylight", "Daylight",     "#fbfbfd", "#e4483c"),
        makeTheme("peach",    "Peach Fizz",   "#fff6f1", "#e8552f", { "#ffd2bd", "#ffb8d1", "#c9d4ff" }, 150, false, 68),
        makeTheme("mint",     "Mint Cream",   "#f5fcf9", "#0c8c68", { "#c6f1de", "#d8f0ff", "#f4f1ff" }, 140, false, 70),
    };
    return list;
}

inline const Data* findPreset(const QString& id)
{
    for (const Data& d : presets()) if (d.id == id) return &d;
    return nullptr;
}

// ---------------------------------------------------------------- persistence
inline QJsonObject toJson(const Data& d)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), d.id);
    o.insert(QStringLiteral("name"), d.name);
    o.insert(QStringLiteral("bg"), d.bg.name());
    o.insert(QStringLiteral("accent"), d.accent.name());
    QJsonArray g;
    for (const QColor& c : d.grad) g.push_back(c.name());
    o.insert(QStringLiteral("grad"), g);
    o.insert(QStringLiteral("angle"), d.angle);
    o.insert(QStringLiteral("tint"), d.coverTint);
    o.insert(QStringLiteral("panel"), d.panel);
    return o;
}

inline Data fromJson(const QJsonObject& o)
{
    Data d;
    d.id = o.value(QLatin1String("id")).toString(QStringLiteral("custom"));
    d.name = o.value(QLatin1String("name")).toString(QStringLiteral("Custom"));
    const QColor bg(o.value(QLatin1String("bg")).toString());
    const QColor ac(o.value(QLatin1String("accent")).toString());
    if (bg.isValid()) d.bg = bg;
    if (ac.isValid()) d.accent = ac;
    for (const QJsonValue& v : o.value(QLatin1String("grad")).toArray()) {
        const QColor c(v.toString());
        if (c.isValid()) d.grad.push_back(c);
    }
    if (d.grad.size() < 2) d.grad.clear();
    d.angle = o.value(QLatin1String("angle")).toInt(160);
    d.coverTint = o.value(QLatin1String("tint")).toBool(true);
    d.panel = qBound(15, o.value(QLatin1String("panel")).toInt(100), 100);
    return d;
}

inline void load()
{
    QSettings s;
    s.beginGroup(QStringLiteral("theme"));
    QString id = s.value(QStringLiteral("id"), QStringLiteral("waxwing")).toString();
    // themes saved by earlier releases used the old default id
    if (id == QLatin1String("pulsify")) id = QStringLiteral("waxwing");
    Data d;
    if (id == QLatin1String("custom"))
        d = fromJson(QJsonDocument::fromJson(s.value(QStringLiteral("custom")).toByteArray()).object());
    else if (const Data* p = findPreset(id))
        d = *p;
    d.image = s.value(QStringLiteral("image")).toString();
    if (!d.image.isEmpty() && !QFileInfo::exists(d.image)) d.image.clear();
    d.blur = qBound(0, s.value(QStringLiteral("blur"), 12).toInt(), 40);
    d.dim = qBound(0, s.value(QStringLiteral("dim"), 45).toInt(), 90);
    d.imgPanel = qBound(15, s.value(QStringLiteral("imgPanel"), 62).toInt(), 100);
    cur() = d;
}

inline void save()
{
    const Data& d = cur();
    QSettings s;
    s.beginGroup(QStringLiteral("theme"));
    s.setValue(QStringLiteral("id"), d.id);
    if (d.id == QLatin1String("custom"))
        s.setValue(QStringLiteral("custom"), QJsonDocument(toJson(d)).toJson(QJsonDocument::Compact));
    s.setValue(QStringLiteral("image"), d.image);
    s.setValue(QStringLiteral("blur"), d.blur);
    s.setValue(QStringLiteral("dim"), d.dim);
    s.setValue(QStringLiteral("imgPanel"), d.imgPanel);
}

// ---------------------------------------------------------------- native controls
inline QString css(const QColor& c)
{
    return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alpha());
}

inline QString styleSheet()
{
    QString s = QStringLiteral(
        "QWidget{color:@fg;}"
        "QDialog,QMessageBox{background:@sheet;}"
        "QLabel{background:transparent;}"
        "QLabel[role=\"h1\"]{font-family:'Waxwing Display';font-size:34px;font-weight:800;}"
        "QLabel[role=\"h2\"]{font-family:'Waxwing Display';font-size:22px;font-weight:700;}"
        "QLabel[role=\"h3\"]{font-size:15px;font-weight:700;}"
        "QLabel[role=\"sub\"]{color:@sub;font-size:13px;}"
        "QLabel[role=\"small\"]{color:@sub;font-size:12px;}"
        "QLabel[role=\"error\"]{color:@danger;font-size:13px;}"
        "QScrollArea{background:transparent;border:none;}"
        "QListView{background:transparent;border:none;outline:none;}"
        "QLineEdit,QPlainTextEdit,QComboBox{background:@field;border:2px solid transparent;border-radius:12px;"
        "padding:0 12px;min-height:36px;font-size:14px;selection-background-color:@accent;selection-color:@onaccent;}"
        "QPlainTextEdit{padding:8px 10px;}"
        "QLineEdit:hover,QComboBox:hover,QPlainTextEdit:hover{background:@field2;}"
        "QLineEdit:focus,QPlainTextEdit:focus,QComboBox:focus{border-color:@accent;}"
        "QComboBox::drop-down{border:none;width:28px;}"
        "QComboBox::down-arrow{image:none;width:0;height:0;}"
        "QComboBox QAbstractItemView{background:@sheet;border:1px solid @line;selection-background-color:@field2;outline:none;padding:4px;}"
        "QScrollBar:vertical{background:transparent;width:12px;margin:0;}"
        "QScrollBar::handle:vertical{background:@line2;border-radius:3px;min-height:48px;margin:2px 3px;}"
        "QScrollBar::handle:vertical:hover{background:@sub;}"
        "QScrollBar:horizontal{background:transparent;height:8px;margin:0;}"
        "QScrollBar::handle:horizontal{background:@line2;border-radius:2px;min-width:48px;margin:2px;}"
        "QScrollBar::add-line,QScrollBar::sub-line{height:0;width:0;}"
        "QScrollBar::add-page,QScrollBar::sub-page{background:transparent;}"
        "QMenu{background:@sheet;border:1px solid @line2;border-radius:12px;padding:6px;font-size:13px;}"
        "QMenu::item{padding:8px 26px 8px 14px;border-radius:8px;background:transparent;}"
        "QMenu::item:selected{background:@field2;}"
        "QMenu::item:disabled{color:@sub;}"
        "QMenu::separator{height:1px;background:@line;margin:5px 8px;}"
        "QToolTip{background:@fg;color:@sheet;border:none;padding:5px 9px;font-size:12px;}"
        "QListWidget{background:@field;border:none;border-radius:12px;outline:none;padding:4px;font-size:14px;}"
        "QListWidget::item{padding:8px;border-radius:8px;}"
        "QListWidget::item:hover,QListWidget::item:selected{background:@field2;color:@fg;}"
        "QListWidget::indicator{width:16px;height:16px;border:2px solid @sub;border-radius:5px;}"
        "QListWidget::indicator:checked{background:@accent;border-color:@accent;}"
        "QSlider{min-height:22px;}"
        "QSlider::groove:horizontal{height:6px;background:@field2;border-radius:3px;}"
        "QSlider::sub-page:horizontal{background:@accent;border-radius:3px;}"
        "QSlider::handle:horizontal{background:@fg;width:16px;height:16px;margin:-5px 0;border-radius:8px;}"
        "QSlider::sub-page:horizontal:disabled{background:@line2;}"
        "QSlider::handle:horizontal:disabled{background:@sub;}"
        "QProgressBar{background:@field;border:none;border-radius:3px;}"
        "QProgressBar::chunk{background:@accent;border-radius:3px;}");
    const QColor sheet = greyAt(0.035);
    const QList<QPair<QString, QString>> map = {
        { "@onaccent", onAccent().name() }, { "@accent", accent().name() }, { "@sheet", sheet.name() },
        { "@field2", css(fgA(34)) }, { "@field", css(fgA(18)) }, { "@line2", css(fgA(48)) }, { "@line", css(line()) },
        { "@sub", subtext().name() }, { "@fg", fg().name() },
        { "@danger", isLight() ? QStringLiteral("#b3261e") : QStringLiteral("#ff9a8f") },
    };
    for (const auto& kv : map) s.replace(kv.first, kv.second);
    return s;
}

// The app icon: a record with a waxwing-red label and a yellow tail-band arc.
inline QIcon appIcon()
{
    QPixmap pm(256, 256);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x23, 0x1c, 0x30));
    p.drawEllipse(QRectF(6, 6, 244, 244));
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 34), 3));
    for (int r : { 104, 90, 76 }) p.drawEllipse(QPointF(128, 128), r, r);
    p.setPen(QPen(accent2(), 16, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(QRectF(32, 32, 192, 192), 10 * 16, 70 * 16);
    p.setPen(Qt::NoPen);
    p.setBrush(accent());
    p.drawEllipse(QPointF(128, 128), 56, 56);
    p.setBrush(QColor(0x23, 0x1c, 0x30));
    p.drawEllipse(QPointF(128, 128), 11, 11);
    p.end();
    return QIcon(pm);
}

} // namespace Theme

class ThemeBus : public QObject
{
    Q_OBJECT
signals:
    void changed();
};
inline ThemeBus& themeBus() { static ThemeBus b; return b; }

namespace Theme {

// full = false: only repaint (panel opacity, blur, gradient colours) - nothing needs restyling.
inline void apply(bool full = true)
{
    if (!qApp) return;
    if (full) {
        QPalette pal;
        pal.setColor(QPalette::Window, bg());
        pal.setColor(QPalette::WindowText, fg());
        pal.setColor(QPalette::Base, greyAt(0.05));
        pal.setColor(QPalette::AlternateBase, greyAt(0.08));
        pal.setColor(QPalette::Text, fg());
        pal.setColor(QPalette::PlaceholderText, subtext());
        pal.setColor(QPalette::Button, greyAt(0.10));
        pal.setColor(QPalette::ButtonText, fg());
        pal.setColor(QPalette::Highlight, accent());
        pal.setColor(QPalette::HighlightedText, onAccent());
        pal.setColor(QPalette::Link, isLight() ? mix(accent(), QColor(Qt::black), 0.25) : mix(accent(), QColor(Qt::white), 0.2));
        qApp->setPalette(pal);
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
        qApp->styleHints()->setColorScheme(isLight() ? Qt::ColorScheme::Light : Qt::ColorScheme::Dark);
#endif
        qApp->setStyleSheet(styleSheet());
        qApp->setWindowIcon(appIcon());
    }
    const QList<QWidget*> all = qApp->allWidgets();
    for (QWidget* w : all) w->update();
    emit themeBus().changed();
}

inline void setTheme(const Data& d, bool persist = true, bool full = true)
{
    cur() = d;
    if (persist) save();
    apply(full);
}

} // namespace Theme

// ============================================================================
//  ThemedCentral: paints the window backdrop (flat canvas, gradient or custom image)
// ============================================================================
class ThemedCentral : public QWidget
{
public:
    explicit ThemedCentral(QWidget* parent = nullptr) : QWidget(parent)
    {
        setAttribute(Qt::WA_OpaquePaintEvent);
        connect(&themeBus(), &ThemeBus::changed, this, [this] { m_key.clear(); update(); });
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        const Theme::Data& d = Theme::cur();
        p.fillRect(rect(), Theme::canvas());
        if (!d.image.isEmpty()) {
            ensureImage();
            if (!m_pix.isNull()) {
                p.drawPixmap(0, 0, m_pix);
                QColor dim = Theme::isLight() ? QColor(255, 255, 255) : QColor(0, 0, 0);
                dim.setAlphaF(d.dim / 100.0);
                p.fillRect(rect(), dim);
                return;
            }
        }
        if (d.grad.size() >= 2)
            p.fillRect(rect(), Theme::gradientFor(QRectF(rect()), d.grad, d.angle));
    }

private:
    void ensureImage()
    {
        const Theme::Data& d = Theme::cur();
        const qreal dpr = devicePixelRatioF();
        const QString key = QStringLiteral("%1|%2x%3|%4|%5").arg(d.image).arg(width()).arg(height()).arg(d.blur).arg(dpr);
        if (key == m_key) return;
        m_key = key;
        if (m_srcPath != d.image) {
            m_srcPath = d.image;
            QImageReader rd(d.image);
            rd.setAutoTransform(true);
            const QSize sz = rd.size();
            if (sz.isValid() && (sz.width() > 3200 || sz.height() > 3200))
                rd.setScaledSize(sz.scaled(3200, 3200, Qt::KeepAspectRatio));
            m_src = rd.read();
        }
        m_pix = QPixmap();
        if (m_src.isNull() || width() < 2 || height() < 2) return;
        const QSize target = (QSizeF(size()) * dpr).toSize();
        QImage img = m_src.scaled(target, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        img = img.copy((img.width() - target.width()) / 2, (img.height() - target.height()) / 2,
                       target.width(), target.height());
        if (d.blur > 0) {                       // cheap blur: shrink and enlarge in two soft steps
            const qreal f = std::sqrt(1.0 + d.blur * 0.5);
            for (int i = 0; i < 2; ++i) {
                const QSize reduced(qMax(2, int(img.width() / f)), qMax(2, int(img.height() / f)));
                img = img.scaled(reduced, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            }
            img = img.scaled(target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        }
        m_pix = QPixmap::fromImage(img);
        m_pix.setDevicePixelRatio(dpr);
    }

    QString m_key, m_srcPath;
    QImage  m_src;
    QPixmap m_pix;
};


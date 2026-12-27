#pragma once
#include <QtWidgets>
#include "theme.h"

// Waxwing's own icon set, drawn on a 24 x 24 grid with round strokes.
enum class Ico {
    None, Play, Pause, Prev, Next, Shuffle, Repeat, RepeatOne, Home, Library, Search, Refresh, Palette,
    Gear, Plus, Import, Lyrics, Info, Queue, Volume, More, Down, Back, Close, Folder, File, Expand, Note, Minus
};

inline void drawIcon(QPainter& p, const QRectF& box, Ico ico, const QColor& col, qreal level = 1.0)
{
    if (ico == Ico::None) return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(box.topLeft());
    p.scale(box.width() / 24.0, box.height() / 24.0);
    const QPen pen(col, 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    QPainterPath a;
    auto line = [&a](qreal x1, qreal y1, qreal x2, qreal y2) { a.moveTo(x1, y1); a.lineTo(x2, y2); };
    auto poly = [&a](std::initializer_list<QPointF> pts) {
        auto it = pts.begin();
        a.moveTo(*it);
        for (++it; it != pts.end(); ++it) a.lineTo(*it);
    };
    auto fill = [&p, &col](const QPainterPath& path) { p.save(); p.setBrush(col); p.drawPath(path); p.restore(); };

    switch (ico) {
    case Ico::Play: { QPainterPath t; t.moveTo(7.5, 4.8); t.lineTo(19, 12); t.lineTo(7.5, 19.2); t.closeSubpath(); fill(t); break; }
    case Ico::Pause: { QPainterPath t; t.addRoundedRect(6.5, 5, 3.6, 14, 1, 1); t.addRoundedRect(13.9, 5, 3.6, 14, 1, 1); fill(t); break; }
    case Ico::Prev:
    case Ico::Next: {
        if (ico == Ico::Next) { p.translate(24, 0); p.scale(-1, 1); }
        QPainterPath t; t.moveTo(18.5, 5.5); t.lineTo(8.5, 12); t.lineTo(18.5, 18.5); t.closeSubpath(); fill(t);
        line(5.5, 5.5, 5.5, 18.5);
        break;
    }
    case Ico::Shuffle:
        a.moveTo(3, 17); a.cubicTo(11, 17, 11, 7, 18, 7);
        a.moveTo(3, 7);  a.cubicTo(11, 7, 11, 17, 18, 17);
        poly({ {17.5, 3.8}, {21, 7}, {17.5, 10.2} });
        poly({ {17.5, 13.8}, {21, 17}, {17.5, 20.2} });
        break;
    case Ico::Repeat:
    case Ico::RepeatOne:
        a.moveTo(4, 12); a.lineTo(4, 10); a.quadTo(4, 7, 7, 7); a.lineTo(19, 7);
        a.moveTo(20, 12); a.lineTo(20, 14); a.quadTo(20, 17, 17, 17); a.lineTo(5, 17);
        poly({ {16, 3.8}, {19.5, 7}, {16, 10.2} });
        poly({ {8, 13.8}, {4.5, 17}, {8, 20.2} });
        if (ico == Ico::RepeatOne) poly({ {11, 10.6}, {12.6, 9.8}, {12.6, 14.4} });
        break;
    case Ico::Home:
        poly({ {3.5, 11}, {12, 3.8}, {20.5, 11} });
        poly({ {6, 9.5}, {6, 20}, {18, 20}, {18, 9.5} });
        poly({ {10, 20}, {10, 14.5}, {14, 14.5}, {14, 20} });
        break;
    case Ico::Library:
        line(5, 4, 5, 20); line(10, 4, 10, 20); poly({ {14.5, 5}, {19.5, 19.5} });
        break;
    case Ico::Search: a.addEllipse(QRectF(4, 4, 12.5, 12.5)); line(15, 15, 20, 20); break;
    case Ico::Refresh:
        a.arcMoveTo(QRectF(4.5, 4.5, 15, 15), 40); a.arcTo(QRectF(4.5, 4.5, 15, 15), 40, 285);
        poly({ {19.8, 4.2}, {18.6, 8.9}, {13.9, 8} });
        break;
    case Ico::Palette: {
        a.moveTo(12, 3.5);
        a.cubicTo(6, 3.5, 3, 7.8, 3.5, 12.5); a.cubicTo(4, 17.5, 8, 20.5, 12, 20.5);
        a.cubicTo(15, 20.5, 13, 16, 15.5, 15); a.cubicTo(17.5, 14.2, 20.5, 16, 20.5, 12);
        a.cubicTo(20.5, 7, 17, 3.5, 12, 3.5);
        QPainterPath d; for (QPointF c : { QPointF(8, 9), QPointF(12.5, 7.5), QPointF(16.3, 10), QPointF(8, 14) }) d.addEllipse(c, 0.8, 0.8);
        fill(d);
        break;
    }
    case Ico::Gear:
        line(4, 7, 20, 7); line(4, 17, 20, 17);
        { QPainterPath k; k.addEllipse(QPointF(9, 7), 2.6, 2.6); k.addEllipse(QPointF(15, 17), 2.6, 2.6); fill(k); }
        break;
    case Ico::Plus: line(12, 5, 12, 19); line(5, 12, 19, 12); break;
    case Ico::Minus: line(5, 12, 19, 12); break;
    case Ico::Import: line(12, 3.5, 12, 14.5); poly({ {7.5, 10.5}, {12, 15}, {16.5, 10.5} }); poly({ {4.5, 16}, {4.5, 20}, {19.5, 20}, {19.5, 16} }); break;
    case Ico::Lyrics:
        poly({ {4, 6}, {20, 6} }); line(4, 11, 15, 11); line(4, 16, 11, 16);
        { QPainterPath n; n.addEllipse(QPointF(16.6, 18), 2.1, 2.1); fill(n); line(18.6, 18, 18.6, 11.5); }
        break;
    case Ico::Info: a.addEllipse(QRectF(3.5, 3.5, 17, 17)); line(12, 11, 12, 16.5); line(12, 7.6, 12, 7.7); break;
    case Ico::Queue:
        line(4, 6, 20, 6); line(4, 11.5, 13, 11.5); line(4, 17, 11, 17);
        { QPainterPath t; t.moveTo(15.5, 11.5); t.lineTo(21, 15); t.lineTo(15.5, 18.5); t.closeSubpath(); fill(t); }
        break;
    case Ico::Volume: {
        QPainterPath s; s.moveTo(3.5, 9.5); s.lineTo(7, 9.5); s.lineTo(12, 5); s.lineTo(12, 19); s.lineTo(7, 14.5); s.lineTo(3.5, 14.5); s.closeSubpath();
        fill(s);
        if (level <= 0.005) { line(15.5, 9.5, 20.5, 14.5); line(20.5, 9.5, 15.5, 14.5); }
        else {
            a.arcMoveTo(QRectF(8, 8, 8, 8), 45); a.arcTo(QRectF(8, 8, 8, 8), 45, -90);
            if (level > 0.45) { a.arcMoveTo(QRectF(5, 5, 15, 14), 45); a.arcTo(QRectF(5, 5, 15, 14), 45, -90); }
        }
        break;
    }
    case Ico::More: { QPainterPath d; for (qreal x : { 5.0, 12.0, 19.0 }) d.addEllipse(QPointF(x, 12), 1.1, 1.1); fill(d); break; }
    case Ico::Down: poly({ {5, 9}, {12, 16}, {19, 9} }); break;
    case Ico::Back: line(5, 12, 20, 12); poly({ {11, 6}, {5, 12}, {11, 18} }); break;
    case Ico::Close: line(6, 6, 18, 18); line(18, 6, 6, 18); break;
    case Ico::Folder: poly({ {3.5, 6}, {9, 6}, {11, 8.5}, {20.5, 8.5}, {20.5, 19}, {3.5, 19}, {3.5, 6} }); break;
    case Ico::File: poly({ {6, 3.5}, {14, 3.5}, {18.5, 8}, {18.5, 20.5}, {6, 20.5}, {6, 3.5} }); line(12, 10.5, 12, 16.5); line(9, 13.5, 15, 13.5); break;
    case Ico::Expand: poly({ {14, 4}, {20, 4}, {20, 10} }); line(20, 4, 14, 10); poly({ {10, 20}, {4, 20}, {4, 14} }); line(4, 20, 10, 14); break;
    case Ico::Note:
        line(10, 17.5, 10, 5.5); poly({ {10, 5.5}, {18, 4}, {18, 15.5} });
        { QPainterPath n; n.addEllipse(QPointF(7.6, 17.5), 2.6, 2.3); n.addEllipse(QPointF(15.6, 15.8), 2.6, 2.3); fill(n); }
        break;
    default: break;
    }
    p.drawPath(a);
    p.restore();
}

inline QIcon makeIcon(Ico ico, const QColor& col, int px = 18)
{
    QPixmap pm(QSize(px, px) * 2);
    pm.setDevicePixelRatio(2);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    drawIcon(p, QRectF(0, 0, px, px), ico, col);
    p.end();
    return QIcon(pm);
}

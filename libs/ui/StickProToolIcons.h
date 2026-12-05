/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include <QColor>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QString>

namespace StickProToolIcons {
// Use factory IDs, never translated tooltips. Unknown plugins keep their icons.
inline QIcon iconFor(const QString &id)
{
    enum Shape { Brush, Fill, Line, Ellipse, Rectangle, Move, Transform, Path, Text, Sampler, Lasso, RectSelect, EllipseSelect };
    Shape shape;
    QColor color;
    if (id=="KritaShape/KisToolBrush") {shape=Brush;color=QColor("#ffad61");}
    else if (id=="KritaFill/KisToolFill") {shape=Fill;color=QColor("#58dfb2");}
    else if (id=="KritaShape/KisToolLine") {shape=Line;color=QColor("#79caff");}
    else if (id=="KritaShape/KisToolEllipse") {shape=Ellipse;color=QColor("#51d9d1");}
    else if (id=="KritaShape/KisToolRectangle") {shape=Rectangle;color=QColor("#51d9d1");}
    else if (id=="KritaTransform/KisToolMove") {shape=Move;color=QColor("#ffd166");}
    else if (id=="KisToolTransform") {shape=Transform;color=QColor("#ffd166");}
    else if (id=="PathTool") {shape=Path;color=QColor("#c79aff");}
    else if (id=="SvgTextTool") {shape=Text;color=QColor("#ff91cc");}
    else if (id=="KritaSelected/KisToolColorSampler") {shape=Sampler;color=QColor("#ffdb61");}
    else if (id=="KisToolSelectOutline") {shape=Lasso;color=QColor("#68cfff");}
    else if (id=="KisToolSelectRectangular") {shape=RectSelect;color=QColor("#68cfff");}
    else if (id=="KisToolSelectElliptical") {shape=EllipseSelect;color=QColor("#68cfff");}
    else return {};
    QPixmap pix(96,96);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(1.5,1.5);
    QPen pen(color,4.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin);
    p.setPen(pen);p.setBrush(Qt::NoBrush);
    auto line=[&](qreal x,qreal y,qreal a,qreal b){p.drawLine(QPointF(x,y),QPointF(a,b));};
    auto dot=[&](qreal x,qreal y){p.save();p.setPen(Qt::NoPen);p.setBrush(color);p.drawEllipse(QPointF(x,y),4.5,4.5);p.restore();};
    switch(shape) {
    case Brush: {
        line(24,40,49,15);
        QPainterPath tip;tip.moveTo(26,36);tip.cubicTo(9,33,18,49,7,54);tip.cubicTo(22,59,35,46,26,36);
        p.fillPath(tip,color);
        p.setPen(QPen(QColor("#fff2d2"),2.5,Qt::SolidLine,Qt::RoundCap));line(31,33,45,19);
        break;
    }
    case Fill: {
        QPolygonF bucket;bucket<<QPointF(29,10)<<QPointF(49,30)<<QPointF(29,50)<<QPointF(9,30);
        p.drawPolygon(bucket);line(10,30,49,30);line(29,10,29,4);
        QPainterPath drop;drop.moveTo(51,40);drop.cubicTo(44,49,45,56,51,57);drop.cubicTo(58,56,58,49,51,40);p.fillPath(drop,color);break;
    }
    case Line: line(11,52,53,12);dot(11,52);dot(53,12);break;
    case Ellipse: p.drawEllipse(QRectF(9,13,46,38));break;
    case Rectangle:p.drawRoundedRect(QRectF(10,13,44,38),4,4);break;
    case Move:
        line(10,32,54,32);line(32,10,32,54);
        line(10,32,19,23);line(10,32,19,41);line(54,32,45,23);line(54,32,45,41);
        line(32,10,23,19);line(32,10,41,19);line(32,54,23,45);line(32,54,41,45);break;
    case Transform:
        p.drawRect(QRectF(13,13,38,38));dot(13,13);dot(51,13);dot(13,51);dot(51,51);line(23,41,41,23);line(34,23,41,23);line(41,23,41,30);break;
    case Path:{
        QPainterPath curve;curve.moveTo(10,48);curve.cubicTo(17,1,46,6,54,40);p.drawPath(curve);
        p.setPen(QPen(color,2,Qt::DashLine));line(10,48,17,1);line(54,40,46,6);dot(10,48);dot(54,40);dot(17,8);dot(46,6);break;}
    case Text:line(11,14,53,14);line(32,14,32,51);line(23,51,41,51);break;
    case Sampler:line(13,51,44,20);line(17,55,48,24);line(39,15,53,29);line(9,55,17,55);line(9,55,13,51);break;
    case Lasso:{pen.setStyle(Qt::DashLine);p.setPen(pen);QPainterPath loop;loop.moveTo(15,15);loop.cubicTo(54,0,62,46,33,50);loop.cubicTo(3,54,4,25,15,15);p.drawPath(loop);break;}
    case RectSelect:pen.setStyle(Qt::DashLine);p.setPen(pen);p.drawRect(QRectF(9,12,46,40));break;
    case EllipseSelect:pen.setStyle(Qt::DashLine);p.setPen(pen);p.drawEllipse(QRectF(9,12,46,40));break;
    }
    p.end();
    return QIcon(pix);
}
inline QString buttonStyle()
{
    return QStringLiteral("QToolButton {border:1px solid transparent;border-radius:6px;padding:0px;}"
        "QToolButton:hover:enabled {background:#3a4457;border-color:#7893b5;}"
        "QToolButton:checked:enabled {background:#284b60;border:2px solid #ffad61;}"
        "QToolButton:focus {border:1px solid #dbe7f5;}"
        "QToolButton:disabled {background:transparent;border-color:transparent;}");
}
}

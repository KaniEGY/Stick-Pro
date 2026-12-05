/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include <QPainter>
#include <QColor>
#include <QRect>
#include <QtGlobal>

namespace StickProTimelineStyle {
inline QRectF tile(const QRect &cell)
{
    const qreal inset = qMin<qreal>(2.0, qMin(cell.width(), cell.height()) / 5.0);
    return QRectF(cell).adjusted(inset,inset,-inset,-inset);
}
inline void paintTile(QPainter *p, const QRect &cell, const QColor &color,
                      bool filled, bool editable)
{
    if (cell.isEmpty()) return;
    p->save();
    p->setClipRect(cell,Qt::IntersectClip);
    const QRectF r=tile(cell);
    if (r.width()<3 || r.height()<3) {
        if (filled) p->fillRect(cell,color);
        else {p->setPen(color);p->drawRect(cell.adjusted(0,0,-1,-1));}
    } else {
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(QPen(color,1.2));
        p->setBrush(filled ? QBrush(color) : Qt::NoBrush);
        const qreal radius=qMin<qreal>(4.0,qMin(r.width(),r.height())/3.0);
        p->drawRoundedRect(r,radius,radius);
        if (filled && editable && r.width()>=12 && r.height()>=12) {
            const QColor ink=color.lightness()>135?QColor("#343946"):QColor("#f3f5f8");
            p->setPen(Qt::NoPen);
            p->setBrush(ink);
            p->drawEllipse(r.center(),1.9,1.9);
        }
    }
    p->restore();
}
inline void selectionOutline(QPainter *p,const QRect &cell,bool editable)
{
    if (cell.width()<2 || cell.height()<2) return;
    p->save();
    p->setClipRect(cell,Qt::IntersectClip);
    p->setRenderHint(QPainter::Antialiasing);
    p->setBrush(Qt::NoBrush);
    const qreal width=cell.width()>=8 && cell.height()>=8?2.0:1.0;
    p->setPen(QPen(editable?QColor("#50e982"):QColor("#8abf9b"),width));
    const qreal inset=width/2.0+0.5;
    const QRectF r=QRectF(cell).adjusted(inset,inset,-inset,-inset);
    if (!r.isEmpty()) p->drawRoundedRect(r,qMin<qreal>(3.0,r.width()/3),qMin<qreal>(3.0,r.height()/3));
    p->restore();
}
inline void layerAccent(QPainter *p,const QRect &cell,const QColor &highlight,bool rtl)
{
    if (cell.width()<5 || cell.height()<5) return;
    p->save();
    p->setClipRect(cell,Qt::IntersectClip);
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(Qt::NoPen);
    p->setBrush(highlight.lighter(125));
    const int x=rtl?cell.right()-3:cell.left()+1;
    p->drawRoundedRect(QRectF(x,cell.top()+2,2,cell.height()-4),1,1);
    p->restore();
}
}

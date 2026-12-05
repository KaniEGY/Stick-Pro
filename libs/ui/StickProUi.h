/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "StickProVersion.h"
#include <QAction>
#include <QDockWidget>
#include <QList>
#include <QToolButton>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLocale>
#include <QMainWindow>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSignalBlocker>
#include <QToolBar>
#include <QVBoxLayout>

// Native presentation layer. Krita continues to own the canvas, documents,
// painting, undo, animation, brush resources and export.
namespace StickProUi {
inline QString label(const char *en, const char *ar)
{
    return QLocale().language() == QLocale::Arabic
        ? QString::fromUtf8(ar) : QString::fromUtf8(en);
}
inline QIcon modeIcon(bool animation)
{
    QPixmap pix(64, 64);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    if (animation) {
        p.setBrush(QColor("#fff6dd"));
        p.drawRoundedRect(QRectF(9, 23, 46, 32), 6, 6);
        p.save();
        p.translate(9, 20);
        p.rotate(-13);
        p.drawRoundedRect(QRectF(0, -11, 46, 12), 3, 3);
        p.setPen(QPen(QColor("#0877b4"), 3));
        for (int x : {8, 21, 34}) p.drawLine(QPointF(x, -10), QPointF(x + 6, 0));
        p.restore();
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#0877b4"));
        QPolygonF triangle;
        triangle << QPointF(27, 31) << QPointF(27, 48) << QPointF(42, 39.5);
        p.drawPolygon(triangle);
    } else {
        p.setBrush(QColor("#fff6dd"));
        p.drawEllipse(QRectF(7, 7, 50, 49));
        const QColor colors[] = {QColor("#ef5460"), QColor("#46b9f0"),
                                 QColor("#44b77e"), QColor("#ae73ea")};
        const QPointF positions[] = {QPointF(21, 20), QPointF(36, 17),
                                      QPointF(46, 29), QPointF(17, 36)};
        for (int i = 0; i < 4; ++i) {
            p.setBrush(colors[i]); p.drawEllipse(positions[i], 5, 5);
        }
        p.setBrush(QColor("#d75b18"));
        p.drawEllipse(QPointF(39, 45), 8, 7);
    }
    p.end();
    return QIcon(pix);
}
inline QString buttonStyle()
{
    return QStringLiteral(R"QSS(
QPushButton { color:#ffffff; background:#343946; border:2px solid #495164;
 border-radius:10px; padding:8px 14px; font-weight:600; }
QPushButton#stickProDraw { background:#d75b18; border-color:#f88e37; }
QPushButton#stickProAnimate { background:#0877b4; border-color:#43b6ef; }
QPushButton#stickProDraw:hover, QPushButton#stickProAnimate:hover { border-color:#ffe18a; }
QPushButton#stickProDraw:focus, QPushButton#stickProAnimate:focus { border-color:#ffffff; }
QPushButton#stickProDraw:checked, QPushButton#stickProAnimate:checked { border-color:#ffd348; }
QPushButton:disabled { color:#8993a5; background:#30343f; border-color:#3c4350; }
)QSS");
}
inline QPushButton *modeButton(QWidget *parent, bool animation)
{
    auto *button = new QPushButton(modeIcon(animation),
        animation ? label("Animation", "أنيميشن") : label("Drawing", "رسم"), parent);
    button->setObjectName(animation ? QStringLiteral("stickProAnimate") : QStringLiteral("stickProDraw"));
    button->setStyleSheet(buttonStyle());
    button->setIconSize(QSize(24, 24));
    button->setMinimumHeight(38);
    button->setCursor(Qt::PointingHandCursor);
    return button;
}
inline QString dockStyle(const QString &id)
{
    // Scope to known docks. Do not apply a global application stylesheet:
    // that would also change native color widgets and the actual painting canvas.
    QString css=QStringLiteral("QDockWidget::title {background:#30343f;color:#f5f5f5;padding:6px;border-radius:5px;}");
    if (id==QStringLiteral("PresetDocker") || id==QStringLiteral("KisLayerBox") || id==QStringLiteral("TimelineDocker")) {
        css+=QStringLiteral(
            "QScrollBar:vertical {background:#252934;width:12px;margin:0;}"
            "QScrollBar:horizontal {background:#252934;height:12px;margin:0;}"
            "QScrollBar::handle {background:#687589;border-radius:5px;min-width:18px;min-height:18px;}"
            "QScrollBar::add-line,QScrollBar::sub-line {width:0;height:0;}"
            "QScrollBar::add-page,QScrollBar::sub-page {background:transparent;}"
            "QHeaderView::section {background:#343b4a;color:#f3f5f8;border:1px solid #495367;padding:4px;}");
    }
    if (id==QStringLiteral("KisLayerBox") || id==QStringLiteral("PresetDocker")) {
        css+=QStringLiteral("QAbstractItemView {selection-background-color:#285b79;selection-color:#ffffff;}");
    }
    return css;
}
inline void styleWorkspaceDocks(QMainWindow *window)
{
    if (!window) return;
    for (const char *id : {"ToolBox","PresetDocker","KisLayerBox","TimelineDocker","sharedtooldocker"}) {
        if (auto *dock=window->findChild<QDockWidget *>(QString::fromLatin1(id)))
            dock->setStyleSheet(dockStyle(QString::fromLatin1(id)));
    }
}
inline QDockWidget *placeDock(QMainWindow *window, const char *id, Qt::DockWidgetArea area)
{
    auto *dock = window->findChild<QDockWidget *>(QString::fromLatin1(id));
    if (!dock) return nullptr; // optional Krita plugins may be disabled
    if (dock->isFloating()) dock->setFloating(false);
    if (window->dockWidgetArea(dock) != area) window->addDockWidget(area, dock);
    dock->show();
    // Style the dock title only; leave Krita's canvas and painting widgets untouched.
    dock->setStyleSheet(dockStyle(QString::fromLatin1(id)));
    return dock;
}
inline void applyMode(QMainWindow *window, bool animation)
{
    if (!window) return;
    window->setProperty("stickProAnimationMode", animation);
    styleWorkspaceDocks(window);
    placeDock(window, "ToolBox", Qt::LeftDockWidgetArea);
    auto *presets = placeDock(window, "PresetDocker", Qt::RightDockWidgetArea);
    auto *layers = placeDock(window, "KisLayerBox", Qt::RightDockWidgetArea);
    if (presets && layers) window->splitDockWidget(presets, layers, Qt::Vertical);
    if (auto *options = window->findChild<QDockWidget *>(QStringLiteral("sharedtooldocker"))) {
        if (options->isVisible()) placeDock(window, "sharedtooldocker", Qt::RightDockWidgetArea);
    }
    if (animation) {
        if (auto *timeline = placeDock(window, "TimelineDocker", Qt::BottomDockWidgetArea)) timeline->raise();
    } else {
        for (const char *id : {"TimelineDocker", "AnimationCurvesDocker", "OnionSkinsDocker"}) {
            if (auto *dock = window->findChild<QDockWidget *>(QString::fromLatin1(id))) dock->hide();
        }
    }
    if (auto *bar = window->findChild<QToolBar *>(QStringLiteral("stickProModeToolbar"))) {
        for (auto *button : bar->findChildren<QPushButton *>()) {
            const QSignalBlocker blocker(button);
            button->setChecked(button->objectName() == (animation ? QStringLiteral("stickProAnimate") : QStringLiteral("stickProDraw")));
        }
    }
}
// Reuse the exact Krita actions. Their shortcuts, enabled state, undo stack
// and document prompts remain under the engine's control.
inline void installDocumentActions(QMainWindow *window, const QList<QAction *> &actions)
{
    if (!window) return;
    auto *bar = window->findChild<QToolBar *>(QStringLiteral("stickProModeToolbar"));
    if (!bar || bar->property("stickProDocumentActionsInstalled").toBool()) return;
    bool added = false;
    for (auto *action : actions) {
        if (!action) continue;
        if (!added) bar->addSeparator();
        auto *button = new QToolButton(bar);
        button->setDefaultAction(action);
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        button->setIconSize(QSize(22, 22));
        button->setMinimumSize(38, 38);
        button->setCursor(Qt::PointingHandCursor);
        button->setStyleSheet(QStringLiteral(
            "QToolButton {background:#343946;border:2px solid #495164;border-radius:8px;padding:4px;}"
            "QToolButton:hover:enabled {border-color:#ffd348;background:#414b60;}"
            "QToolButton:pressed:enabled {background:#24678c;}"
            "QToolButton:disabled {background:#2c3039;border-color:#363b45;}"));
        bar->addWidget(button);
        added = true;
    }
    if (added) bar->setProperty("stickProDocumentActionsInstalled", true);
}
inline void setWelcomeActive(QMainWindow *window,bool welcome)
{
    if(!window)return;
    auto *bar=window->findChild<QToolBar *>(QStringLiteral("stickProModeToolbar"));
    if(!bar)return;
    // Krita normally hides every toolbar except mainToolBar on its welcome
    // page. Keep the independent Artist and Updates actions accessible.
    bar->show();
    for(const char *id:{"stickProDraw","stickProAnimate"}) {
        if(auto *button=bar->findChild<QPushButton *>(QString::fromLatin1(id)))
            button->setEnabled(!welcome);
    }
}
inline void requestWelcomeMode(QMainWindow *window,bool animation)
{
    if(window)window->setProperty("stickProPendingWelcomeMode",animation?2:1);
}
inline void cancelWelcomeMode(QMainWindow *window)
{
    if(window)window->setProperty("stickProPendingWelcomeMode",0);
}
inline bool finishWelcomeMode(QMainWindow *window)
{
    if(!window)return false;
    const int pending=window->property("stickProPendingWelcomeMode").toInt();
    cancelWelcomeMode(window);
    if(pending!=1 && pending!=2)return false;
    applyMode(window,pending==2);
    return true;
}
inline void installModeToolbar(QMainWindow *window)
{
    if (!window || window->findChild<QToolBar *>(QStringLiteral("stickProModeToolbar"))) return;
    auto *bar = new QToolBar(QStringLiteral("Stick Pro"), window);
    bar->setObjectName(QStringLiteral("stickProModeToolbar"));
    bar->setMovable(false);
    bar->setFloatable(false);
    bar->setStyleSheet(QStringLiteral("QToolBar#stickProModeToolbar {background:#20232b; border:0; spacing:8px; padding:5px;}"));
    auto *title = new QLabel(QStringLiteral("Stick Pro"), bar);
    title->setStyleSheet(QStringLiteral("color:#ffd348;font-size:18px;font-weight:700;padding:0 10px;"));
    bar->addWidget(title);
    auto *draw = modeButton(bar, false);
    auto *animate = modeButton(bar, true);
    draw->setCheckable(true);
    animate->setCheckable(true);
    bar->addWidget(draw);
    bar->addWidget(animate);
    QObject::connect(draw, &QPushButton::clicked, window, [window] { applyMode(window, false); });
    QObject::connect(animate, &QPushButton::clicked, window, [window] { applyMode(window, true); });
    window->addToolBar(Qt::TopToolBarArea, bar);
}
inline QFrame *welcomePanel(QWidget *parent, QPushButton **draw, QPushButton **animate)
{
    auto *panel = new QFrame(parent);
    panel->setObjectName(QStringLiteral("stickProWelcome"));
    panel->setStyleSheet(QStringLiteral("QFrame#stickProWelcome {background:#20232b;border:2px solid #393e4d;border-radius:14px;}"));
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(16, 14, 16, 16);
    layout->setSpacing(9);
    auto *title = new QLabel(QStringLiteral("Stick Pro"), panel);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet(QStringLiteral("color:#ffd348;font-size:29px;font-weight:700;"));
    layout->addWidget(title);
    auto *subtitle = new QLabel(label("Create a new drawing or animation", "ابدأ رسمة أو مشروع أنيميشن جديد"), panel);
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setStyleSheet(QStringLiteral("color:#f1f3f7;font-size:15px;"));
    layout->addWidget(subtitle);
    auto *buttons = new QHBoxLayout;
    *draw = modeButton(panel, false);
    *animate = modeButton(panel, true);
    (*draw)->setMinimumHeight(76);
    (*animate)->setMinimumHeight(76);
    (*draw)->setIconSize(QSize(42,42));
    (*animate)->setIconSize(QSize(42,42));
    buttons->addWidget(*draw, 1);
    buttons->addWidget(*animate, 1);
    layout->addLayout(buttons);
    auto *credit = new QLabel(label("Based on the open-source Krita engine", "مبني على محرك Krita مفتوح المصدر"), panel);
    credit->setAlignment(Qt::AlignCenter);
    credit->setWordWrap(true);
    credit->setStyleSheet(QStringLiteral("color:#b9c0ce;font-size:11px;"));
    layout->addWidget(credit);
    auto *version=new QLabel(QStringLiteral("v" STICKPRO_VERSION "  •  DEVELOPMENT PREVIEW"),panel);
    version->setAlignment(Qt::AlignCenter);
    version->setStyleSheet(QStringLiteral("color:#8795ad;font-size:11px;"));
    layout->addWidget(version);
    return panel;
}
} // namespace StickProUi

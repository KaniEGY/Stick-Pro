/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "StickProUi.h"
#include "StickProToolIcons.h"
#include "StickProTimelineStyle.h"
#include "StickProArtistUi.h"
#include "StickProUpdate.h"
#include <QTemporaryDir>
#include <QImage>
#include "StickProProfile.h"
#include <QStandardPaths>
#include <QApplication>
#include <QWidget>
#include <cstdlib>
#include <iostream>
static void check(bool ok, const char *message)
{
    if (!ok) { std::cerr << message << '\n'; std::exit(1); }
}
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QString());
    QCoreApplication::setApplicationName(QStringLiteral("krita"));
    const QString upstreamResources=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString upstreamCache=QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    StickProProfile::initializeIdentity();
    check(QCoreApplication::applicationName() == QStringLiteral("stickpro"), "separate application identity");
    check(upstreamResources != QStandardPaths::writableLocation(QStandardPaths::AppDataLocation), "separate resource directory");
    check(upstreamCache != QStandardPaths::writableLocation(QStandardPaths::CacheLocation), "separate cache directory");
    const QStringList toolIds={QStringLiteral("KritaShape/KisToolBrush"),QStringLiteral("KritaFill/KisToolFill"),QStringLiteral("KritaShape/KisToolLine"),QStringLiteral("KritaShape/KisToolEllipse"),QStringLiteral("KritaShape/KisToolRectangle"),QStringLiteral("KritaTransform/KisToolMove"),QStringLiteral("KisToolTransform"),QStringLiteral("PathTool"),QStringLiteral("SvgTextTool"),QStringLiteral("KritaSelected/KisToolColorSampler"),QStringLiteral("KisToolSelectOutline"),QStringLiteral("KisToolSelectRectangular"),QStringLiteral("KisToolSelectElliptical")};
    for (const auto &id : toolIds) {
        const auto icon=StickProToolIcons::iconFor(id);
        check(!icon.isNull() && !icon.pixmap(32,32).isNull(),"cartoon tool icon available");
    }
    check(StickProToolIcons::iconFor(QStringLiteral("third-party-unknown")).isNull(),"unknown tool uses native fallback");
    QImage cell(80,40,QImage::Format_ARGB32_Premultiplied);
    cell.fill(QColor("#20232b"));
    {
        QPainter painter(&cell);
        const QRect bounds(4,4,32,30);
        StickProTimelineStyle::paintTile(&painter,bounds,QColor("#c8d0dc"),true,true);
        StickProTimelineStyle::selectionOutline(&painter,bounds,true);
        StickProTimelineStyle::paintTile(&painter,QRect(40,4,32,30),QColor("#c8d0dc"),false,true);
        StickProTimelineStyle::selectionOutline(&painter,QRect(40,4,32,30),false);
        StickProTimelineStyle::paintTile(&painter,QRect(0,0,1,1),QColor("#aabbcc"),true,true);
        StickProTimelineStyle::selectionOutline(&painter,QRect(0,0,1,1),true);
    }
    int greenPixels=0;
    for (int y=0;y<cell.height();++y) for (int x=0;x<40;++x) {
        const QColor pixel=cell.pixelColor(x,y);
        if (pixel.green()>180 && pixel.green()>pixel.red()+50 && pixel.green()>pixel.blue()+35) ++greenPixels;
    }
    check(greenPixels>15,"selection rendered as a visible green outline");
    check(cell.pixelColor(79,39)==QColor("#20232b"),"painting stays within cells");
    check(cell.pixelColor(56,19)==QColor("#20232b"),"blank keyframe stays hollow");
    QTemporaryDir artistDir;
    check(artistDir.isValid(),"temporary profile directory");
    const QString artistPath=artistDir.filePath(QStringLiteral("artist.json"));
    const QString avatarPath=artistDir.filePath(QStringLiteral("avatar.png"));
    QImage avatar(300,200,QImage::Format_ARGB32);avatar.fill(Qt::blue);
    check(avatar.save(avatarPath,"PNG"),"avatar fixture");
    StickProArtist::Profile artist;
    artist.name=QStringLiteral("Test Artist");artist.xp=250;
    artist.brushes.insert(StickProArtist::brushKey(QStringLiteral("Pencil A")),{false,23,2});
    artist.brushes.insert(StickProArtist::brushKey(QStringLiteral("Marker B")),{true,81,1});
    artist.eraserSound=false;artist.eraserVolume=32;
    artist.avatarPng=StickProArtist::loadAvatar(avatarPath);
    check(!artist.avatarPng.isEmpty(),"bounded avatar import");
    for(int i=0;i<5;++i)check(StickProArtist::save(artistPath,artist),"atomic repeated profile save");
    const auto loaded=StickProArtist::load(artistPath);
    check(loaded.name==artist.name && loaded.xp==250 && !loaded.avatarPng.isEmpty(),"profile round trip");
    check(!StickProArtist::brushSound(loaded,QStringLiteral("Pencil A")).enabled && StickProArtist::brushSound(loaded,QStringLiteral("Pencil A")).volume==23,"independent first brush setting");
    check(StickProArtist::brushSound(loaded,QStringLiteral("Marker B")).style==1 && StickProArtist::brushSound(loaded,QStringLiteral("Marker B")).volume==81,"independent second brush setting");
    check(StickProArtist::brushSound(loaded,QStringLiteral("Unknown")).enabled,"unconfigured brush default");
    check(!loaded.eraserSound && loaded.eraserVolume==32,"eraser preferences persisted");
    check(StickProArtist::progress(250).level==2 && StickProArtist::progress(250).current==0,"original XP curve");
    check(StickProArtist::rank(36)==QStringLiteral("S"),"rank curve");
    check(StickProArtist::progress(StickProArtist::MaxXp).level>36,"bounded XP calculation");
    QFile invalid(artistDir.filePath(QStringLiteral("invalid.png")));
    check(invalid.open(QIODevice::WriteOnly),"invalid fixture");
    invalid.write("not an image");invalid.close();
    check(StickProArtist::loadAvatar(invalid.fileName()).isEmpty(),"invalid avatar rejected");
    check(StickProArtist::load(artistPath).name==artist.name,"failed avatar leaves saved profile unchanged");
    const auto wav=StickProArtistUi::toneWav(StickProArtistUi::Event::Save);
    check(wav.startsWith("RIFF") && wav.mid(8,4)=="WAVE" && wav.size()==44+6600,"bounded original PCM sound");
    check(wav!=StickProArtistUi::toneWav(StickProArtistUi::Event::Mode),"distinct sounds");
    check(StickProArtistUi::toneWav(StickProArtistUi::Event::Pencil)!=StickProArtistUi::toneWav(StickProArtistUi::Event::Marker),"distinct drawing sounds");
    check(StickProArtistUi::toneWav(StickProArtistUi::Event::Eraser)!=StickProArtistUi::toneWav(StickProArtistUi::Event::Soft),"distinct eraser sound");
    using UpdateResult=StickProUpdate::Result;
    check(StickProUpdate::evaluate(R"({"tag_name":"v999.0.0","draft":false,"prerelease":false})")==UpdateResult::Newer,"newer release");
    const QByteArray currentRelease=QStringLiteral("{\"tag_name\":\"v%1\",\"draft\":false,\"prerelease\":false}").arg(StickProUpdate::version()).toUtf8();
    check(StickProUpdate::evaluate(currentRelease)==UpdateResult::Current,"same release");
    check(StickProUpdate::evaluate(R"({"tag_name":"v0.0.0","draft":false,"prerelease":false})")==UpdateResult::Current,"older release");
    check(StickProUpdate::evaluate(R"({"tag_name":"v99.0.0","draft":false,"prerelease":true})")==UpdateResult::Invalid,"prerelease rejected");
    check(StickProUpdate::evaluate(R"({"tag_name":"v99.0.0-beta","draft":false,"prerelease":false})")==UpdateResult::Invalid,"malformed tag rejected");
    check(StickProUpdate::evaluate(QByteArray(262145,'x'))==UpdateResult::Invalid,"oversized update rejected");
    QMainWindow window;
    window.setCentralWidget(new QWidget(&window));
    auto makeDock = [&](const char *id) {
        auto *dock = new QDockWidget(QString::fromLatin1(id), &window);
        dock->setObjectName(QString::fromLatin1(id));
        dock->setWidget(new QWidget(dock));
        window.addDockWidget(Qt::RightDockWidgetArea, dock);
        return dock;
    };
    auto *toolbox = makeDock("ToolBox");
    auto *presets = makeDock("PresetDocker");
    auto *layers = makeDock("KisLayerBox");
    auto *timeline = makeDock("TimelineDocker");
    auto *onions = makeDock("OnionSkinsDocker");
    auto *curves = makeDock("AnimationCurvesDocker");
    auto *external=makeDock("ExternalPlugin");
    external->setStyleSheet(QStringLiteral("QDockWidget::title {color: red;}"));
    StickProUi::styleWorkspaceDocks(&window);
    check(!presets->styleSheet().isEmpty() && !layers->styleSheet().isEmpty() && !timeline->styleSheet().isEmpty(),"workspace docks styled");
    check(window.centralWidget()->styleSheet().isEmpty(),"canvas stylesheet untouched");
    check(external->styleSheet()==QStringLiteral("QDockWidget::title {color: red;}"),"third-party dock stylesheet untouched");
    StickProUi::installModeToolbar(&window);
    StickProUi::installModeToolbar(&window);
    check(window.findChildren<QToolBar *>(QStringLiteral("stickProModeToolbar")).size() == 1, "toolbar must not duplicate");
    auto *bar = window.findChild<QToolBar *>(QStringLiteral("stickProModeToolbar"));
    auto *draw = bar->findChild<QPushButton *>(QStringLiteral("stickProDraw"));
    auto *animate = bar->findChild<QPushButton *>(QStringLiteral("stickProAnimate"));
    check(draw && animate, "mode controls missing");
    const auto release=R"({"tag_name":"v999.0.0","draft":false,"prerelease":false,"assets":[{"name":"StickPro-v999.0.0-Windows-x64.zip","browser_download_url":"https://github.com/KaniEGY/Stick-Pro/releases/download/v999.0.0/StickPro-v999.0.0-Windows-x64.zip","size":2048,"digest":"sha256:aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"}]})";
    const auto asset=StickProUpdate::selectAsset(release);
    check(asset.size==2048 && asset.sha256.size()==32,"verified release asset selected");
    check(StickProUpdate::verified(asset,2048,asset.sha256),"matching size and digest");
    check(!StickProUpdate::verified(asset,2047,asset.sha256),"reject truncated download");
    check(!StickProUpdate::verified(asset,2048,QByteArray(32,'x')),"reject changed digest");
    QByteArray unsafe(release);unsafe.replace("github.com/KaniEGY/","example.com/KaniEGY/");
    check(StickProUpdate::selectAsset(unsafe).size==0,"reject foreign download origin");
    unsafe=release;unsafe.replace("sha256:","sha512:");
    check(StickProUpdate::selectAsset(unsafe).size==0,"reject missing SHA256");
    check(!StickProUpdate::allowedDownloadHost(QUrl("http://github.com/file")),"reject insecure redirect");
    check(!StickProUpdate::allowedDownloadHost(QUrl("https://github.com.example.com/file")),"reject lookalike host");
    check(StickProUpdate::allowedDownloadHost(QUrl("https://release-assets.githubusercontent.com/file")),"allow GitHub release CDN");
    StickProUpdate::install(&window);
    StickProUpdate::install(&window);
    check(bar->findChildren<QPushButton *>(QStringLiteral("stickProUpdates")).size()==1,"update button installed once");
    StickProArtistUi::install(&window,{});
    StickProArtistUi::install(&window,{});
    check(bar->findChildren<QPushButton *>(QStringLiteral("stickProArtist")).size()==1,"artist button installed once");
    QAction save(QStringLiteral("Save"), &window);
    int saves=0;
    QObject::connect(&save, &QAction::triggered, &window, [&] { ++saves; });
    StickProUi::installDocumentActions(&window, {nullptr, &save});
    StickProUi::installDocumentActions(&window, {&save});
    auto actionButtons=bar->findChildren<QToolButton *>();
    QToolButton *saveButton=nullptr;
    int saveButtons=0;
    for (auto *button : actionButtons) {
        if (button->defaultAction()==&save) {saveButton=button; ++saveButtons;}
    }
    check(saveButtons==1 && saveButton, "exactly one document action button");
    saveButton->click();
    check(saves==1, "document action forwarded exactly once");
    save.setEnabled(false);
    check(!saveButton->isEnabled(), "native action disabled state mirrored");
    saveButton->click();
    check(saves==1, "disabled action cannot trigger");
    window.show();
    app.processEvents();
    StickProUi::setWelcomeActive(&window,true);
    check(!bar->isHidden() && !draw->isEnabled() && !animate->isEnabled(),"welcome keeps toolbar but disables editor mode buttons");
    check(bar->findChild<QPushButton *>(QStringLiteral("stickProUpdates"))->isEnabled(),"welcome updates accessible");
    StickProUi::requestWelcomeMode(&window,true);
    check(window.dockWidgetArea(timeline)==Qt::RightDockWidgetArea,"request does not change docks before document");
    StickProUi::cancelWelcomeMode(&window);
    check(!StickProUi::finishWelcomeMode(&window),"cancelled request does not alter workspace");
    StickProUi::setWelcomeActive(&window,false);
    check(draw->isEnabled() && animate->isEnabled(),"editor mode controls restored");
    StickProUi::requestWelcomeMode(&window,true);
    check(StickProUi::finishWelcomeMode(&window),"pending animation applied on document creation");
    check(!StickProUi::finishWelcomeMode(&window),"pending mode consumed once");
    animate->click();
    check(window.dockWidgetArea(toolbox) == Qt::LeftDockWidgetArea, "toolbox must be left");
    check(window.dockWidgetArea(presets) == Qt::RightDockWidgetArea, "presets must be right");
    check(window.dockWidgetArea(layers) == Qt::RightDockWidgetArea, "layers must be right");
    check(window.dockWidgetArea(timeline) == Qt::BottomDockWidgetArea && !timeline->isHidden(), "timeline must be bottom and visible");
    check(animate->isChecked() && !draw->isChecked(), "animation selection state");
    draw->click();
    check(timeline->isHidden() && onions->isHidden() && curves->isHidden(), "drawing hides animation docks");
    check(draw->isChecked() && !animate->isChecked(), "drawing selection state");
    animate->click();
    check(!timeline->isHidden(), "animation must restore timeline");
    QMainWindow partial;
    StickProUi::applyMode(&partial, true); // optional plugins absent
    QLocale::setDefault(QLocale(QLocale::Arabic));
    QPushButton *homeDraw = nullptr, *homeAnimate = nullptr;
    auto *home = StickProUi::welcomePanel(&window, &homeDraw, &homeAnimate);
    check(home && homeDraw && homeAnimate, "welcome controls missing");
    check(homeDraw->text() == QString::fromUtf8("رسم"), "Arabic drawing label");
    check(homeAnimate->text() == QString::fromUtf8("أنيميشن"), "Arabic animation label");
    check(!homeDraw->icon().isNull() && !homeAnimate->icon().isNull(), "mode icons missing");
    std::cout << "Stick Pro Qt UI smoke tests passed\n";
    return 0;
}

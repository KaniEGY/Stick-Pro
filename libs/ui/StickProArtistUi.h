/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include "StickProArtist.h"
#include "StickProUi.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QScopedValueRollback>
#include <functional>
#include <QDataStream>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPointer>
#include <QSlider>
#include <QScrollArea>
#include <QScreen>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>
#include <cmath>
#ifdef STICKPRO_HAS_MULTIMEDIA
#include <QSoundEffect>
#elif defined(STICKPRO_HAS_WINMM)
#include "StickProNativeSound.h"
#endif

namespace StickProArtistUi {
enum class Event { Mode, Document, Save, Pencil, Marker, Soft, Eraser, Count };
inline Event brushEvent(int style) {
    return style==1?Event::Marker:style==2?Event::Soft:Event::Pencil;
}
inline bool isDrawingEvent(Event event) {
    return event==Event::Pencil || event==Event::Marker || event==Event::Soft || event==Event::Eraser;
}
inline QByteArray toneWav(Event event)
{
    // Original short, quiet UI chimes; PCM16 mono, no external media.
    constexpr int rate=22050;
    const int samples=event==Event::Save?3300:isDrawingEvent(event)?2400:1800;
    QByteArray data;
    QDataStream s(&data,QIODevice::WriteOnly);s.setByteOrder(QDataStream::LittleEndian);
    s.writeRawData("RIFF",4);s<<quint32(36+samples*2);
    s.writeRawData("WAVEfmt ",8);s<<quint32(16)<<quint16(1)<<quint16(1)
        <<quint32(rate)<<quint32(rate*2)<<quint16(2)<<quint16(16);
    s.writeRawData("data",4);s<<quint32(samples*2);
    const double base=event==Event::Mode?520.0:event==Event::Document?390.0:660.0;
    quint32 noiseState=123456789u;
    double smoothNoise=0.0;
    for(int i=0;i<samples;++i) {
        const double t=double(i)/rate, x=double(i)/samples;
        const double env=qMin(1.0,x*18.0)*(1.0-x)*(1.0-x);
        const double f=base*(event==Event::Save && x>0.48?1.5:1.0);
        double wave=std::sin(6.283185307179586*f*t);
        if(isDrawingEvent(event)) {
            noiseState=noiseState*1664525u+1013904223u;
            const double noise=double(noiseState>>16)/32767.5-1.0;
            const double smoothing=event==Event::Pencil?0.70:event==Event::Marker?0.30:event==Event::Eraser?0.13:0.07;
            smoothNoise+=smoothing*(noise-smoothNoise);
            wave=event==Event::Pencil?0.8*noise+0.2*smoothNoise:
                 event==Event::Marker?0.35*noise+0.65*smoothNoise:
                 event==Event::Eraser?0.1*noise+0.9*smoothNoise:smoothNoise;
        }
        s<<qint16(3500.0*env*wave);
    }
    return data;
}
class Controller : public QObject {
public:
    explicit Controller(QObject *parent)
        :QObject(parent),path(QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("stick-pro/artist.json"))),
         profile(StickProArtist::load(path))
    { clock.start(); }
    bool available() const {
#ifdef STICKPRO_HAS_MULTIMEDIA
        return true;
#elif defined(STICKPRO_HAS_WINMM)
        return nativeSound.available();
#else
        return false;
#endif
    }
    void play(Event event,bool preview=false,int previewVolume=45,int drawingVolume=100) {
#if defined(STICKPRO_HAS_MULTIMEDIA) || defined(STICKPRO_HAS_WINMM)
        const bool enabled=event==Event::Mode?profile.modeSound:event==Event::Document?profile.documentSound:
            event==Event::Save?profile.saveSound:event==Event::Eraser?profile.eraserSound:profile.drawingSound;
        if(!preview && (!profile.soundEnabled || !enabled))return;
        if(int(event)<0 || int(event)>=int(Event::Count))return;
        if(qBound(0,preview?previewVolume:profile.volume,100)==0 || drawingVolume<=0)return;
#ifdef STICKPRO_HAS_WINMM
        // One native asynchronous sound at a time, no extra DLL or disk I/O.
        // Precompute the seven original WAV samples once on first use.
        auto &wav=nativeWavs[int(event)];
        if(wav.isEmpty())wav=toneWav(event);
        nativeSound.play(wav.constData(),std::size_t(wav.size()),
                         preview?previewVolume:profile.volume,drawingVolume);
#else
        if(!soundsDir.isValid())return;
        const int n=int(event);
        if(n<0 || n>=int(Event::Count))return;
        if(!effects[n]){
            const QString filePath=QDir(soundsDir.path()).filePath(QString::number(n)+QStringLiteral(".wav"));
            QFile file(filePath);
            const QByteArray wav=toneWav(event);
            if(!file.open(QIODevice::WriteOnly) || file.write(wav)!=wav.size())return;
            file.close();
            auto *sound=new QSoundEffect(this);
            sound->setLoopCount(1);
            sound->setSource(QUrl::fromLocalFile(filePath));
            effects[n]=sound;
        }
        auto *sound=effects[n];
        if(!preview && isDrawingEvent(event) && sound->isPlaying())return;
        sound->setVolume(qBound(0,preview?previewVolume:profile.volume,100)/100.0 *
                         qBound(0,drawingVolume,100)/100.0);
        sound->play();
#endif
#else
        Q_UNUSED(event);Q_UNUSED(preview);Q_UNUSED(previewVolume);Q_UNUSED(drawingVolume);
#endif
    }
    void drawingActivity(const QString &preset,bool eraser) {
        if(!available() || !profile.soundEnabled || (eraser?!profile.eraserSound:!profile.drawingSound))return;
        const qint64 now=clock.elapsed();
        if(lastDrawing>=0 && now-lastDrawing<130)return;
        lastDrawing=now;
        if(eraser){play(Event::Eraser,false,45,profile.eraserVolume);return;}
        const auto option=StickProArtist::brushSound(profile,preset);
        if(option.enabled)play(brushEvent(option.style),false,45,option.volume);
    }
    void successfulSave() {
        play(Event::Save);
        // Cosmetic starter reward, not an engine modification or a measure of frames drawn.
        const qint64 now=clock.elapsed();
        if(lastReward>=0 && now-lastReward<60000)return;
        auto next=profile;next.xp=qMin(StickProArtist::MaxXp,next.xp+10);
        if(StickProArtist::save(path,next)){profile=next;lastReward=now;}
    }
    void showDialog(QWidget *parent,const QString &preset=QString()) {
        if(dialogOpen)return;
        QScopedValueRollback<bool> guard(dialogOpen,true);
        QDialog dialog(parent);
        dialog.setWindowTitle(StickProUi::label("Artist system","نظام الفنان"));
        auto *outer=new QVBoxLayout(&dialog);
        auto *scroll=new QScrollArea(&dialog);
        scroll->setWidgetResizable(true);
        auto *body=new QWidget(scroll);
        scroll->setWidget(body);
        outer->addWidget(scroll,1);
        auto *layout=new QVBoxLayout(body);
        auto *title=new QLabel(StickProUi::label("STICK PRO — ARTIST","STICK PRO — الفنان"),&dialog);
        title->setStyleSheet(QStringLiteral("font-size:20px;font-weight:700;color:#1688c3;"));
        layout->addWidget(title);
        auto draft=profile;
        QLabel *avatar=new QLabel(&dialog);
        avatar->setFixedSize(128,128);avatar->setAlignment(Qt::AlignCenter);
        auto refresh=[&]{
            QPixmap pix;
            if(!draft.avatarPng.isEmpty())pix.loadFromData(draft.avatarPng,"PNG");
            if(pix.isNull()){
                avatar->setPixmap(QPixmap());
                avatar->setText(StickProUi::label("No avatar","بدون صورة"));
            }else{avatar->setText(QString());avatar->setPixmap(pix);}
        };
        refresh();
        layout->addWidget(avatar,0,Qt::AlignHCenter);
        auto *choose=new QPushButton(StickProUi::label("Choose avatar","اختيار الصورة"),&dialog);
        auto *remove=new QPushButton(StickProUi::label("Remove avatar","حذف الصورة"),&dialog);
        layout->addWidget(choose);layout->addWidget(remove);
        QObject::connect(choose,&QPushButton::clicked,&dialog,[&]{
            const QString path=QFileDialog::getOpenFileName(&dialog,StickProUi::label("Choose avatar","اختيار الصورة"),QString(),QStringLiteral("PNG / JPEG (*.png *.jpg *.jpeg)"));
            if(path.isEmpty())return;
            const QByteArray png=StickProArtist::loadAvatar(path);
            if(png.isEmpty()){
                QMessageBox::warning(&dialog,StickProUi::label("Invalid image","صورة غير صالحة"),
                    StickProUi::label("Choose a valid PNG or JPEG under 16 MB and 8 megapixels.","اختار صورة PNG أو JPEG سليمة أقل من 16 ميجابايت و8 ميجابيكسل."));
                return;
            }
            draft.avatarPng=png;refresh();
        });
        QObject::connect(remove,&QPushButton::clicked,&dialog,[&]{draft.avatarPng.clear();refresh();});
        auto *form=new QFormLayout;
        auto *name=new QLineEdit(draft.name,&dialog);name->setMaxLength(80);
        form->addRow(StickProUi::label("Artist name","اسم الفنان"),name);
        const auto p=StickProArtist::progress(profile.xp);
        form->addRow(StickProUi::label("Level / rank","المستوى / الرتبة"),new QLabel(QString::number(p.level)+QStringLiteral(" / ")+StickProArtist::rank(p.level),&dialog));
        auto *progress=new QProgressBar(&dialog);progress->setRange(0,p.required);progress->setValue(p.current);progress->setFormat(QStringLiteral("%v / %m XP"));
        form->addRow(QStringLiteral("XP"),progress);
        auto *sound=new QCheckBox(&dialog);sound->setChecked(draft.soundEnabled);sound->setEnabled(available());
        form->addRow(StickProUi::label("Enable sounds","تشغيل الأصوات"),sound);
        auto *mode=new QCheckBox(&dialog);mode->setChecked(draft.modeSound);mode->setEnabled(available());
        form->addRow(StickProUi::label("Workspace sounds","صوت تغيير الوضع"),mode);
        auto *document=new QCheckBox(&dialog);document->setChecked(draft.documentSound);document->setEnabled(available());
        form->addRow(StickProUi::label("Document actions","صوت أوامر المشروع"),document);
        auto *save=new QCheckBox(&dialog);save->setChecked(draft.saveSound);save->setEnabled(available());
        form->addRow(StickProUi::label("Save success","صوت نجاح الحفظ"),save);
        auto *volume=new QSlider(Qt::Horizontal,&dialog);volume->setRange(0,100);volume->setValue(draft.volume);volume->setEnabled(available());
        form->addRow(StickProUi::label("Volume","مستوى الصوت"),volume);
        auto *preview=new QPushButton(StickProUi::label("Preview sound","تجربة الصوت"),&dialog);preview->setEnabled(available());
        QObject::connect(preview,&QPushButton::clicked,&dialog,[&]{play(Event::Save,true,volume->value());});
        form->addRow(preview);
        auto *drawing=new QCheckBox(&dialog);drawing->setChecked(draft.drawingSound);drawing->setEnabled(available());
        form->addRow(StickProUi::label("Drawing sounds","أصوات الرسم"),drawing);
        auto *eraser=new QCheckBox(&dialog);eraser->setChecked(draft.eraserSound);eraser->setEnabled(available());
        form->addRow(StickProUi::label("Eraser sound","صوت الممحاة"),eraser);
        auto *eraserVolume=new QSlider(Qt::Horizontal,&dialog);eraserVolume->setRange(0,100);eraserVolume->setValue(draft.eraserVolume);eraserVolume->setEnabled(available());
        form->addRow(StickProUi::label("Eraser volume","مستوى الممحاة"),eraserVolume);
        const auto option=StickProArtist::brushSound(draft,preset);
        auto *brushEnabled=new QCheckBox(&dialog);brushEnabled->setChecked(option.enabled);
        auto *brushVolume=new QSlider(Qt::Horizontal,&dialog);brushVolume->setRange(0,100);brushVolume->setValue(option.volume);
        auto *brushStyle=new QComboBox(&dialog);
        brushStyle->addItem(StickProUi::label("Pencil","قلم رصاص"));
        brushStyle->addItem(StickProUi::label("Marker","ماركر"));
        brushStyle->addItem(StickProUi::label("Soft","ناعم"));
        brushStyle->setCurrentIndex(option.style);
        auto *brushPreview=new QPushButton(StickProUi::label("Preview brush","تجربة صوت الفرشة"),&dialog);
        const bool canEditBrush=available() && !preset.isEmpty();
        brushEnabled->setEnabled(canEditBrush);brushVolume->setEnabled(canEditBrush);brushStyle->setEnabled(canEditBrush);brushPreview->setEnabled(canEditBrush);
        auto *presetLabel=new QLabel(preset.isEmpty()?StickProUi::label("Select a brush in a document first","اختار فرشة داخل مشروع الأول"):preset.left(120),&dialog);
        presetLabel->setTextFormat(Qt::PlainText);presetLabel->setWordWrap(true);
        form->addRow(StickProUi::label("Current brush","الفرشة الحالية"),presetLabel);
        form->addRow(StickProUi::label("Brush sound","صوت الفرشة"),brushEnabled);
        form->addRow(StickProUi::label("Brush volume","مستوى الفرشة"),brushVolume);
        form->addRow(StickProUi::label("Sound style","نوع الصوت"),brushStyle);
        form->addRow(brushPreview);
        QObject::connect(brushPreview,&QPushButton::clicked,&dialog,[&]{play(brushEvent(brushStyle->currentIndex()),true,volume->value(),brushVolume->value());});
        layout->addLayout(form);
        if(!available())layout->addWidget(new QLabel(StickProUi::label("Audio is unavailable in this build.","الصوت غير متاح في هذا البناء."),&dialog));
        auto *hint=new QLabel(StickProUi::label("Local profile. Earn 10 XP per successful save, at most once per minute per session.","ملف محلي. 10 نقاط عند نجاح الحفظ، مرة واحدة في الدقيقة على الأكثر أثناء الجلسة."),&dialog);
        hint->setWordWrap(true);layout->addWidget(hint);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);outer->addWidget(buttons);
        QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
            draft.name=name->text().trimmed();
            if(draft.name.isEmpty())draft.name=QStringLiteral("Shadow Artist");
            draft.xp=profile.xp; // a nested event loop cannot roll back progress
            draft.soundEnabled=sound->isChecked();draft.modeSound=mode->isChecked();
            draft.documentSound=document->isChecked();draft.saveSound=save->isChecked();
            draft.volume=volume->value();
            draft.drawingSound=drawing->isChecked();draft.eraserSound=eraser->isChecked();
            draft.eraserVolume=eraserVolume->value();
            if(canEditBrush){
                const QString key=StickProArtist::brushKey(preset);
                if(!draft.brushes.contains(key) && draft.brushes.size()>=StickProArtist::MaxBrushOptions){
                    QMessageBox::warning(&dialog,StickProUi::label("Brush limit","حد الفرش"),StickProUi::label("The sound preset limit has been reached.","تم الوصول للحد الأقصى لإعدادات أصوات الفرش."));
                    return;
                }
                draft.brushes.insert(key,{brushEnabled->isChecked(),brushVolume->value(),brushStyle->currentIndex()});
            }
            if(!StickProArtist::save(path,draft)){
                QMessageBox::warning(&dialog,StickProUi::label("Save failed","تعذر الحفظ"),StickProUi::label("Your previous profile was kept.","تم الاحتفاظ بالملف الشخصي السابق."));
                return;
            }
            profile=draft;dialog.accept();
        });
        const auto *screen=parent?parent->screen():QGuiApplication::primaryScreen();
        const QSize usable=screen?screen->availableGeometry().size():QSize(800,600);
        dialog.resize(qMin(520,qMax(280,usable.width()-40)),qMin(720,qMax(240,usable.height()-80)));
        dialog.exec();
    }
private:
    QString path;
    StickProArtist::Profile profile;
    QElapsedTimer clock;
    qint64 lastReward=-1;
    qint64 lastDrawing=-1;
    bool dialogOpen=false;
#ifdef STICKPRO_HAS_MULTIMEDIA
    QTemporaryDir soundsDir;
    QSoundEffect *effects[int(Event::Count)]={};
#elif defined(STICKPRO_HAS_WINMM)
    StickProNativeSound::Player nativeSound;
    QByteArray nativeWavs[int(Event::Count)];
#endif
};
inline Controller *controller()
{
    // One controller shared by all application windows.
    static QPointer<Controller> instance;
    if(!instance)instance=new Controller(qApp);
    return instance.data();
}
inline void install(QMainWindow *window,const QList<QAction *> &actions,const std::function<QString()> &currentBrush={})
{
    if(!window)return;
    auto *bar=window->findChild<QToolBar *>(QStringLiteral("stickProModeToolbar"));
    if(!bar || bar->property("stickProArtistInstalled").toBool())return;
    bar->setProperty("stickProArtistInstalled",true);
    auto *button=new QPushButton(StickProUi::label("Artist","الفنان"),bar);
    button->setObjectName(QStringLiteral("stickProArtist"));
    button->setStyleSheet(StickProUi::buttonStyle());button->setMinimumHeight(38);
    bar->addSeparator();bar->addWidget(button);
    QObject::connect(button,&QPushButton::clicked,window,[window,currentBrush]{controller()->showDialog(window,currentBrush?currentBrush():QString());});
    for(const char *id:{"stickProDraw","stickProAnimate"}){
        if(auto *mode=bar->findChild<QPushButton *>(QString::fromLatin1(id)))
            QObject::connect(mode,&QPushButton::clicked,window,[]{controller()->play(Event::Mode);});
    }
    for(auto *action:actions)if(action)
        QObject::connect(action,&QAction::triggered,window,[]{controller()->play(Event::Document);});
}
}

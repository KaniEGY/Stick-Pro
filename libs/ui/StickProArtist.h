/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QCryptographicHash>
#include <QSaveFile>
#include <QString>
#include <QtGlobal>

namespace StickProArtist {
constexpr int MaxXp=1000000000;
constexpr qint64 MaxProfileBytes=1024*1024;
constexpr int MaxBrushOptions=1024;
struct BrushSound {
    bool enabled=true;
    int volume=60;
    int style=0; // pencil, marker, soft
};
inline QString brushKey(const QString &name) {
    if(name.isEmpty())return {};
    return QString::fromLatin1(QCryptographicHash::hash(name.toUtf8(),QCryptographicHash::Sha256).toHex());
}
struct Profile {
    QString name=QStringLiteral("Shadow Artist");
    QByteArray avatarPng;
    int xp=0;
    bool soundEnabled=false;
    bool modeSound=true;
    bool documentSound=true;
    bool saveSound=true;
    int volume=45;
    bool drawingSound=true;
    bool eraserSound=true;
    int eraserVolume=60;
    QMap<QString,BrushSound> brushes;
};
inline BrushSound brushSound(const Profile &p,const QString &name) {
    return p.brushes.value(brushKey(name));
}
inline int requiredXp(int level)
{
    if (level<=0) return 100;
    qint64 xp=150;
    for(int n=1;n<level && xp<MaxXp;++n)
        xp=qMin<qint64>(MaxXp,(xp*115+99)/100);
    return int(xp);
}
struct Progress {int level; int current; int required;};
inline Progress progress(int value)
{
    int remaining=qBound(0,value,MaxXp),level=0;
    while (remaining>=requiredXp(level)) {
        remaining-=requiredXp(level);
        ++level;
    }
    return {level,remaining,requiredXp(level)};
}
inline QString rank(int level)
{
    if(level<=5)return QStringLiteral("F");
    if(level<=10)return QStringLiteral("E");
    if(level<=15)return QStringLiteral("D");
    if(level<=20)return QStringLiteral("C");
    if(level<=25)return QStringLiteral("B");
    if(level<=30)return QStringLiteral("A");
    if(level<=35)return QStringLiteral("A+");
    return QStringLiteral("S");
}
inline QByteArray normalizedAvatar(QIODevice *device)
{
    QImageReader reader(device);
    reader.setDecideFormatFromContent(true);
    const QByteArray format=reader.format().toLower();
    if(format!="png" && format!="jpeg" && format!="jpg") return {};
    const QSize size=reader.size();
    if(!size.isValid() || size.width()>4096 || size.height()>4096
       || qint64(size.width())*size.height()>8000000) return {};
    reader.setAutoTransform(true);
    const QImage image=reader.read();
    if(image.isNull())return {};
    const QImage scaled=image.scaled(128,128,Qt::KeepAspectRatio,Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_ARGB32);
    QByteArray data;
    QBuffer buffer(&data);
    if(!buffer.open(QIODevice::WriteOnly) || !scaled.save(&buffer,"PNG"))return {};
    return data.size()<=128*1024?data:QByteArray();
}
inline QByteArray loadAvatar(const QString &path)
{
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly) || file.size()>16*1024*1024 || file.size()<=0)return {};
    return normalizedAvatar(&file);
}
inline bool save(const QString &path,const Profile &p)
{
    if(!QDir().mkpath(QFileInfo(path).absolutePath()))return false;
    QJsonObject obj;
    obj.insert(QStringLiteral("schema"),1);
    obj.insert(QStringLiteral("name"),p.name.trimmed().left(80));
    obj.insert(QStringLiteral("avatar"),QString::fromLatin1(p.avatarPng.toBase64()));
    obj.insert(QStringLiteral("xp"),qBound(0,p.xp,MaxXp));
    obj.insert(QStringLiteral("soundEnabled"),p.soundEnabled);
    obj.insert(QStringLiteral("modeSound"),p.modeSound);
    obj.insert(QStringLiteral("documentSound"),p.documentSound);
    obj.insert(QStringLiteral("saveSound"),p.saveSound);
    obj.insert(QStringLiteral("volume"),qBound(0,p.volume,100));
    obj.insert(QStringLiteral("drawingSound"),p.drawingSound);
    obj.insert(QStringLiteral("eraserSound"),p.eraserSound);
    obj.insert(QStringLiteral("eraserVolume"),qBound(0,p.eraserVolume,100));
    QJsonObject brushes;
    for(auto it=p.brushes.cbegin();it!=p.brushes.cend() && brushes.size()<MaxBrushOptions;++it) {
        if(it.key().size()!=64)continue;
        QJsonObject b;
        b.insert(QStringLiteral("enabled"),it.value().enabled);
        b.insert(QStringLiteral("volume"),qBound(0,it.value().volume,100));
        b.insert(QStringLiteral("style"),qBound(0,it.value().style,2));
        brushes.insert(it.key(),b);
    }
    obj.insert(QStringLiteral("brushes"),brushes);
    const QByteArray bytes=QJsonDocument(obj).toJson(QJsonDocument::Compact);
    if(bytes.size()>MaxProfileBytes)return false;
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if(!file.open(QIODevice::WriteOnly))return false;
    if(file.write(bytes)!=bytes.size()){file.cancelWriting();return false;}
    return file.commit();
}
inline Profile load(const QString &path)
{
    Profile p;
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly) || file.size()>MaxProfileBytes)return p;
    QJsonParseError error;
    const auto document=QJsonDocument::fromJson(file.readAll(),&error);
    if(error.error!=QJsonParseError::NoError || !document.isObject())return p;
    const auto obj=document.object();
    if(obj.value(QStringLiteral("schema")).toInt()!=1)return p;
    const QString name=obj.value(QStringLiteral("name")).toString().trimmed().left(80);
    if(!name.isEmpty())p.name=name;
    p.xp=qBound(0,obj.value(QStringLiteral("xp")).toInt(),MaxXp);
    const QByteArray data=QByteArray::fromBase64(obj.value(QStringLiteral("avatar")).toString().toLatin1());
    if(!data.isEmpty() && data.size()<=128*1024) {
        QBuffer buffer;buffer.setData(data);
        if(buffer.open(QIODevice::ReadOnly))p.avatarPng=normalizedAvatar(&buffer);
    }
    p.soundEnabled=obj.value(QStringLiteral("soundEnabled")).toBool(false);
    p.modeSound=obj.value(QStringLiteral("modeSound")).toBool(true);
    p.documentSound=obj.value(QStringLiteral("documentSound")).toBool(true);
    p.saveSound=obj.value(QStringLiteral("saveSound")).toBool(true);
    p.volume=qBound(0,obj.value(QStringLiteral("volume")).toInt(45),100);
    p.drawingSound=obj.value(QStringLiteral("drawingSound")).toBool(true);
    p.eraserSound=obj.value(QStringLiteral("eraserSound")).toBool(true);
    p.eraserVolume=qBound(0,obj.value(QStringLiteral("eraserVolume")).toInt(60),100);
    const auto brushes=obj.value(QStringLiteral("brushes")).toObject();
    for(auto it=brushes.constBegin();it!=brushes.constEnd() && p.brushes.size()<MaxBrushOptions;++it) {
        if(it.key().size()!=64 || !it.value().isObject())continue;
        const auto b=it.value().toObject();
        BrushSound option;
        option.enabled=b.value(QStringLiteral("enabled")).toBool(true);
        option.volume=qBound(0,b.value(QStringLiteral("volume")).toInt(60),100);
        option.style=qBound(0,b.value(QStringLiteral("style")).toInt(),2);
        p.brushes.insert(it.key(),option);
    }
    return p;
}
}

/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include "StickProUi.h"
#include <QDesktopServices>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTimer>
#include <QVersionNumber>
#include <QUrl>
#include <memory>

namespace StickProUpdate {
inline QString version(){return QStringLiteral("0.1.0");}
inline QUrl releases(){return QUrl(QStringLiteral("https://github.com/KaniEGY/Stick-Pro/releases"));}
inline QVersionNumber stableVersion(const QString &tag)
{
    static const QRegularExpression pattern(QStringLiteral("^v?(0|[1-9][0-9]{0,5})\\.(0|[1-9][0-9]{0,5})\\.(0|[1-9][0-9]{0,5})$"));
    const auto match=pattern.match(tag);
    if(!match.hasMatch())return {};
    return QVersionNumber(match.captured(1).toInt(),match.captured(2).toInt(),match.captured(3).toInt());
}
enum class Result { Invalid, Current, Newer };
inline Result evaluate(const QByteArray &data)
{
    if(data.size()>262144)return Result::Invalid;
    QJsonParseError error;
    const auto json=QJsonDocument::fromJson(data,&error);
    if(error.error!=QJsonParseError::NoError || !json.isObject())return Result::Invalid;
    const auto obj=json.object();
    if(!obj.value(QStringLiteral("draft")).isBool() || !obj.value(QStringLiteral("prerelease")).isBool() ||
        obj.value(QStringLiteral("draft")).toBool() || obj.value(QStringLiteral("prerelease")).toBool())return Result::Invalid;
    const auto latest=stableVersion(obj.value(QStringLiteral("tag_name")).toString());
    if(latest.isNull())return Result::Invalid;
    return QVersionNumber::compare(latest,stableVersion(version()))>0?Result::Newer:Result::Current;
}
inline void install(QMainWindow *window)
{
    if(!window)return;
    auto *bar=window->findChild<QToolBar *>(QStringLiteral("stickProModeToolbar"));
    if(!bar || bar->findChild<QPushButton *>(QStringLiteral("stickProUpdates")))return;
    auto *button=new QPushButton(StickProUi::label("Updates","التحديثات"),bar);
    button->setObjectName(QStringLiteral("stickProUpdates"));
    button->setStyleSheet(StickProUi::buttonStyle());
    button->setToolTip(QStringLiteral("Stick Pro ")+version());
    bar->addWidget(button);
    auto *manager=new QNetworkAccessManager(button);
    QObject::connect(button,&QPushButton::clicked,button,[window,button,manager]{
        button->setEnabled(false);
        QNetworkRequest request(QUrl(QStringLiteral("https://api.github.com/repos/KaniEGY/Stick-Pro/releases/latest")));
        request.setRawHeader("Accept","application/vnd.github+json");
        request.setRawHeader("User-Agent","Stick-Pro-update-check");
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        auto *reply=manager->get(request);
        reply->setReadBufferSize(65536);
        auto data=std::make_shared<QByteArray>();
        QObject::connect(reply,&QNetworkReply::readyRead,reply,[reply,data]{
            data->append(reply->readAll());
            if(data->size()>262144)reply->abort();
        });
        QTimer::singleShot(12000,reply,[reply]{if(reply->isRunning())reply->abort();});
        QObject::connect(reply,&QNetworkReply::finished,button,[window,button,reply,data]{
            data->append(reply->readAll());
            const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const auto result=reply->error()==QNetworkReply::NoError && status==200?evaluate(*data):Result::Invalid;
            reply->deleteLater();
            button->setEnabled(true);
            const QString title=StickProUi::label("Stick Pro updates","تحديثات Stick Pro");
            if(result==Result::Current){
                QMessageBox::information(window,title,StickProUi::label("No newer stable release found.","لا يوجد إصدار مستقر أحدث."));
                return;
            }
            const QString message=result==Result::Newer?
                StickProUi::label("A newer stable version is available. Open the official project releases?","في إصدار مستقر أحدث. تفتح صفحة إصدارات المشروع؟"):
                status==404?StickProUi::label("No public stable release found. Open the releases page?","لم يتم العثور على إصدار مستقر منشور. تفتح صفحة الإصدارات؟"):
                StickProUi::label("Could not verify the update. Open the official releases page?","تعذر التحقق من التحديث. تفتح صفحة الإصدارات الرسمية؟");
            if(QMessageBox::question(window,title,message)==QMessageBox::Yes)QDesktopServices::openUrl(releases());
        });
    });
}
}

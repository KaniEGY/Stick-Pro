/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include "StickProUi.h"
#include "StickProVersion.h"
#include <QJsonArray>
#include <QCryptographicHash>
#include <QFileDialog>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QProgressDialog>
#include <QProcess>
#include <QPointer>
#include <QCoreApplication>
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
inline QString version(){return QStringLiteral(STICKPRO_VERSION);}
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

// Only a single, version-matched Windows release asset from this repository
// is accepted. GitHub's published SHA-256 digest is mandatory.
struct Asset { QString version; QUrl url; QByteArray sha256; qint64 size=0; };
inline QString packageName(const QString &v) {
    return QStringLiteral("StickPro-v%1-Windows-x64.zip").arg(v);
}
inline bool allowedDownloadHost(const QUrl &url) {
    if(!url.isValid() || url.scheme()!=QStringLiteral("https") || !url.userInfo().isEmpty() ||
       url.port(443)!=443 || url.hasFragment())return false;
    const auto host=url.host();
    return host==QStringLiteral("github.com") || host==QStringLiteral("release-assets.githubusercontent.com") ||
           host==QStringLiteral("objects.githubusercontent.com") || host==QStringLiteral("github-releases.githubusercontent.com");
}
inline Asset selectAsset(const QByteArray &data) {
    if(evaluate(data)!=Result::Newer)return {};
    const auto obj=QJsonDocument::fromJson(data).object();
    const QString tag=obj.value(QStringLiteral("tag_name")).toString();
    const QString ver=stableVersion(tag).toString();
    if(tag!=QStringLiteral("v")+ver)return {};
    const QString name=packageName(ver);
    const QString expected=QStringLiteral("https://github.com/KaniEGY/Stick-Pro/releases/download/%1/%2").arg(tag,name);
    Asset result;
    for(const auto value:obj.value(QStringLiteral("assets")).toArray()){
        const auto a=value.toObject();
        if(a.value(QStringLiteral("name")).toString()!=name)continue;
        if(result.size!=0)return {}; // ambiguous duplicate
        const auto url=a.value(QStringLiteral("browser_download_url")).toString();
        const auto digest=a.value(QStringLiteral("digest")).toString();
        const double size=a.value(QStringLiteral("size")).toDouble(-1);
        static const QRegularExpression hash(QStringLiteral("^sha256:[0-9a-fA-F]{64}$"));
        if(url!=expected || !hash.match(digest).hasMatch() || size<1024 || size>1610612736.0 ||
            size!=double(qint64(size)))return {};
        result={ver,QUrl(url),QByteArray::fromHex(digest.mid(7).toLatin1()),qint64(size)};
    }
    return result;
}
inline bool verified(const Asset &asset,qint64 size,const QByteArray &digest) {
    return asset.size>0 && size==asset.size && asset.sha256.size()==32 && digest==asset.sha256;
}
#ifdef Q_OS_WIN
struct Transfer {
    QTemporaryDir temp;
    QFile file;
    QCryptographicHash hash{QCryptographicHash::Sha256};
    qint64 received=0;
    bool failed=false;
};
inline void download(QMainWindow *window,QPushButton *button,QNetworkAccessManager *manager,const Asset &asset) {
    const QString title=StickProUi::label("Stick Pro updates","تحديثات Stick Pro");
    const QString helper=QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("../stick-pro-update.ps1"));
    const QString powershell=QDir(qEnvironmentVariable("SystemRoot")).filePath(QStringLiteral("System32/WindowsPowerShell/v1.0/powershell.exe"));
    if(!QFileInfo(helper).isFile() || !QFileInfo(powershell).isFile()){
        QMessageBox::warning(window,title,StickProUi::label("Update helper missing. Use the official releases page.","ملف التحديث غير موجود. استخدم صفحة الإصدارات الرسمية."));
        button->setEnabled(true);return;
    }
    const auto confirm=QMessageBox::question(window,title,
        StickProUi::label("Download version %1 (%2 MB)? The new version will be installed separately; the current version and projects will not be overwritten.",
                          "تحميل الإصدار %1 (%2 ميجابايت)؟ هيتثبت في مجلد مستقل من غير استبدال النسخة الحالية أو مشاريعك.")
            .arg(asset.version).arg(asset.size/1048576.0,0,'f',1));
    if(confirm!=QMessageBox::Yes){button->setEnabled(true);return;}
    const QString parent=QFileDialog::getExistingDirectory(window,StickProUi::label("Choose a folder for the new version","اختار مكان الإصدار الجديد"),QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("../..")));
    if(parent.isEmpty()){button->setEnabled(true);return;}
    const QString target=QDir(parent).filePath(QStringLiteral("StickPro-v")+asset.version);
    if(QFileInfo::exists(target)){QMessageBox::warning(window,title,StickProUi::label("That version folder already exists. Choose another location.","مجلد الإصدار موجود بالفعل. اختار مكان تاني."));button->setEnabled(true);return;}
    auto state=std::make_shared<Transfer>();
    state->file.setFileName(state->temp.filePath(QStringLiteral("update.zip")));
    if(!state->temp.isValid() || !state->file.open(QIODevice::WriteOnly)){
        QMessageBox::warning(window,title,StickProUi::label("Cannot create temporary download.","تعذر إنشاء ملف التحميل."));button->setEnabled(true);return;
    }
    auto *progress=new QProgressDialog(StickProUi::label("Downloading verified update…","جاري تحميل التحديث…"),StickProUi::label("Cancel","إلغاء"),0,1000,window);
    progress->setWindowModality(Qt::WindowModal);progress->setAutoClose(false);progress->setAutoReset(false);progress->setMinimumDuration(0);progress->setValue(0);
    QNetworkRequest request(asset.url);
    request.setRawHeader("User-Agent","Stick-Pro-updater");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::UserVerifiedRedirectPolicy);
    request.setMaximumRedirectsAllowed(5);
    auto *reply=manager->get(request);
    reply->setReadBufferSize(262144);
    auto *idle=new QTimer(reply);idle->setSingleShot(true);idle->setInterval(45000);idle->start();
    QObject::connect(idle,&QTimer::timeout,reply,[reply,state]{state->failed=true;reply->abort();});
    QObject::connect(reply,&QNetworkReply::redirected,reply,[reply,state,idle](const QUrl &url){
        if(!allowedDownloadHost(url)){state->failed=true;reply->abort();return;}
        idle->start();reply->redirectAllowed();
    });
    QObject::connect(progress,&QProgressDialog::canceled,reply,[reply,state]{state->failed=true;reply->abort();});
    auto consume=[reply,state,asset,idle]{
        const QByteArray bytes=reply->readAll();
        if(bytes.isEmpty() || state->failed)return;
        idle->start();
        if(state->received+bytes.size()>asset.size || state->file.write(bytes)!=bytes.size()){
            state->failed=true;if(reply->isRunning())reply->abort();return;
        }
        state->hash.addData(bytes);state->received+=bytes.size();
    };
    QObject::connect(reply,&QNetworkReply::readyRead,reply,consume);
    QObject::connect(reply,&QNetworkReply::downloadProgress,progress,[progress,asset](qint64 got,qint64){
        progress->setValue(int(qBound<qint64>(0,got*1000/asset.size,1000)));
    });
    QObject::connect(reply,&QNetworkReply::finished,button,[=]{
        consume();idle->stop();
        const bool ok=!state->failed && reply->error()==QNetworkReply::NoError &&
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()==200 &&
            verified(asset,state->received,state->hash.result()) && state->file.flush();
        state->file.close();
        reply->deleteLater();progress->close();progress->deleteLater();
        if(!ok){button->setEnabled(true);QMessageBox::warning(window,title,StickProUi::label("Download cancelled, incomplete or failed verification. Nothing was installed.","التحميل اتلغى أو فشل التحقق. لم يتم تثبيت أي حاجة."));return;}
        if(QMessageBox::question(window,title,StickProUi::label("Download verified. Install the new version now?","تم التحقق من التحميل. تثبيت الإصدار الجديد دلوقتي؟"))!=QMessageBox::Yes){button->setEnabled(true);return;}
        auto *process=new QProcess(button);
        auto *busy=new QProgressDialog(StickProUi::label("Installing the new version in a separate folder…","جاري تثبيت الإصدار الجديد في مجلد مستقل…"),QString(),0,0,window);
        busy->setCancelButton(nullptr);busy->setWindowModality(Qt::WindowModal);busy->setMinimumDuration(0);busy->setAutoClose(false);busy->show();
        // Keep the verified archive and its temp directory alive until the child exits.
        auto done=[=](bool success){
            Q_UNUSED(state);
            busy->close();busy->deleteLater();button->setEnabled(true);
            process->deleteLater();
            if(success){
                QMessageBox::information(window,title,StickProUi::label("Installed successfully. Save your projects, close this version, and open StickPro.exe in the new folder.","تم التثبيت. احفظ مشاريعك واقفل النسخة الحالية، وافتح StickPro.exe من المجلد الجديد."));
                QDesktopServices::openUrl(QUrl::fromLocalFile(QDir(target).filePath(QStringLiteral("bin"))));
            }else QMessageBox::warning(window,title,StickProUi::label("Installation failed. Your old version was kept.","التثبيت فشل. النسخة القديمة زي ما هي."));
        };
        QObject::connect(process,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),button,[=](int code,QProcess::ExitStatus status){done(code==0 && status==QProcess::NormalExit && QFileInfo(QDir(target).filePath(QStringLiteral("bin/StickPro.exe"))).isFile());});
        QObject::connect(process,&QProcess::errorOccurred,button,[=](QProcess::ProcessError error){if(error==QProcess::FailedToStart)done(false);});
        process->setProgram(powershell);
        process->setArguments({QStringLiteral("-NoProfile"),QStringLiteral("-NonInteractive"),QStringLiteral("-ExecutionPolicy"),QStringLiteral("Bypass"),QStringLiteral("-File"),helper,
                               QStringLiteral("-Archive"),state->file.fileName(),QStringLiteral("-DestinationParent"),parent,
                               QStringLiteral("-Version"),asset.version,QStringLiteral("-Sha256"),QString::fromLatin1(asset.sha256.toHex())});
        process->start(); // state stays alive in the process signal closures
    });
}
#endif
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
        QObject::connect(reply,&QNetworkReply::finished,button,[window,button,manager,reply,data]{
            data->append(reply->readAll());
            const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const auto result=reply->error()==QNetworkReply::NoError && status==200?evaluate(*data):Result::Invalid;
            reply->deleteLater();
            const QString title=StickProUi::label("Stick Pro updates","تحديثات Stick Pro");
            if(result==Result::Current){
                button->setEnabled(true);
                QMessageBox::information(window,title,StickProUi::label("No newer stable release found.","لا يوجد إصدار مستقر أحدث."));
                return;
            }
#ifdef Q_OS_WIN
            const auto asset=selectAsset(*data);
            if(result==Result::Newer && asset.size>0){download(window,button,manager,asset);return;}
#endif
            button->setEnabled(true);
            const QString message=result==Result::Newer?
                StickProUi::label("New release found, but no compatible verified package. Open official releases?","في إصدار أحدث، لكن مفيش حزمة متوافقة يمكن التحقق منها. تفتح صفحة الإصدارات؟"):
                status==404?StickProUi::label("No public stable release found.","لسه مفيش إصدار مستقر منشور."):
                StickProUi::label("Could not verify updates. Check your connection and try again.","تعذر التحقق من التحديثات. راجع الاتصال وجرب تاني.");
            if(result==Result::Newer){if(QMessageBox::question(window,title,message)==QMessageBox::Yes)QDesktopServices::openUrl(releases());}
            else QMessageBox::information(window,title,message);
        });
    });
}
}

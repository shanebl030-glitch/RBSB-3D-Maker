#include "production_recovery.h"
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>

ProtectionFormat productionProtection(){
    ProtectionFormat f;
    f.recoveryFolder="production-recovery";f.backupFolder="production-backups";f.extension="rbsbshow";f.kind="production";
    f.maxBytes=ProductionMaxBytes;
    f.validate=[](const QByteArray &data,QString &error){Production p;return decodeProduction(data,p,error);};
    return f;
}
bool ProductionRecovery::start(const Production &production,const QByteArray &saved,const QString &source,const QString &name,
                               QObject *context,std::function<void(Outcome,const QString &)> done){
    if(running)return false;
    finish();running=true;
    const auto job=generation;
    const QPointer<QObject> target(context);
    worker=std::thread([this,job,target,production,saved,source,name,done=std::move(done)]{
        QString error;Outcome outcome=Outcome::Failed;
        const auto data=encodeProduction(production);
        if(cancelled)return;
        if(data.isEmpty())error="This production is too large or invalid for a recovery copy.";
        else if(data==saved)outcome=Outcome::Clean;
        else if(files.snapshotBytes(data,source,name,error))outcome=Outcome::Written;
        // The owner joins this thread before it is destroyed, and the check
        // of the job number drops results that clear() has made obsolete.
        if(cancelled||!target)return;
        QMetaObject::invokeMethod(target,[this,job,outcome,error,done]{
            if(job!=generation)return;
            finish();done(outcome,error);
        },Qt::QueuedConnection);
    });
    return true;
}
bool ProductionRecovery::snapshot(const Production &production,const QString &source,const QString &name,QString &error){
    finish();
    const auto data=encodeProduction(production);
    if(data.isEmpty()){error="This production is too large or invalid for a recovery copy.";return false;}
    return files.snapshotBytes(data,source,name,error);
}
bool ProductionRecovery::clear(QString &error){finish();return files.clear(error);}
bool ProductionRecovery::save(const QString &path,const Production &production,QString &error){
    finish();
    const auto data=encodeProduction(production);
    return files.saveBytesWithBackup(path,data,[&](QString &why){return writeProductionData(path,data,why);},error);
}
bool ProductionRecovery::read(const RecoveryEntry &entry,Production &production,std::unique_ptr<QLockFile> &claim,QString &error)const{
    QByteArray data;
    if(files.readBytes(entry,data,claim,error)&&decodeProduction(data,production,error))return true;
    claim.reset();return false;
}
int ProductionRecovery::selfTest(){
    auto fail=[](const QString &why){qCritical()<<"Production recovery QA failed:"<<why;return 1;};
    QTemporaryDir temp;if(!temp.isValid())return fail("temporary directory");
    const auto root=temp.filePath("protection"),path=temp.filePath("show.rbsbshow");
    const auto make=[](const QString &text){NativeProject art;setProductionText(art,text);return newProduction(art);};
    const auto same=[](const Production &a,const Production &b){return encodeProduction(a)==encodeProduction(b);};
    QObject context;QString error;std::unique_ptr<QLockFile> claim;Production got;
    // Runs one background copy and returns its outcome.
    const auto background=[&](ProductionRecovery &r,const Production &p,const QByteArray &saved,QString &why){
        int result=-1;QEventLoop loop;QTimer::singleShot(60000,&loop,&QEventLoop::quit);
        if(!r.start(p,saved,path,"show",&context,[&](Outcome o,const QString &e){result=int(o);why=e;loop.quit();}))return -2;
        loop.exec();return result;
    };
    ProductionRecovery other(root);RecoveryStore artwork(root);
    const auto first=make("First show"),edited=make("Edited show");
    if(!other.save(path,first,error))return fail("first save: "+error);
    {
        ProductionRecovery live(root);
        if(background(live,first,encodeProduction(first),error)!=int(Outcome::Clean)||!live.store().snapshotPath().isEmpty())return fail("unchanged production was copied");
        if(background(live,edited,encodeProduction(first),error)!=int(Outcome::Written))return fail("background copy: "+error);
        if(!other.store().entries(false).isEmpty())return fail("live session offered for recovery");
        auto invalid=edited;invalid.fps=0;const auto kept=live.store().snapshotPath();
        if(background(live,invalid,{},error)!=int(Outcome::Failed)||error.isEmpty()||!QFileInfo::exists(kept))return fail("invalid copy replaced the good one");
        if(!loadProduction(path,got,error)||!same(got,first))return fail("recovery changed the saved file");
    }
    // The session ended without clear(), as in a crash.
    const auto crashed=other.store().entries(false);
    if(crashed.size()!=1||!crashed.front().production||crashed.front().source!=path||!other.read(crashed.front(),got,claim,error)||!same(got,edited))return fail("read after crash: "+error);
    if(!artwork.entries(true).isEmpty())return fail("artwork store lists productions");
    if(artwork.read(crashed.front(),*std::make_unique<NativeProject>(),claim,error))return fail("artwork store accepted a production");
    claim.reset();
    if(!other.read(crashed.front(),got,claim,error)||!other.remove(crashed.front(),claim,error)||!other.store().entries(false).isEmpty())return fail("discard: "+error);
    // An obsolete background copy must not reappear after clear().
    for(int i=0;i<20;++i){
        ProductionRecovery quick(root);bool late=false;
        if(!quick.start(edited,{},path,"show",&context,[&](Outcome,const QString &){late=true;}))return fail("start");
        QThread::msleep(i%5);
        if(!quick.clear(error))return fail(error);
        QCoreApplication::processEvents();
        if(late||quick.busy()||!other.store().entries(false).isEmpty())return fail("copy survived a clean close");
    }
    // The last three saved versions are kept, newest first.
    for(int i=0;i<5;++i){QThread::msleep(3);if(!other.save(path,make(QString("Version %1").arg(i)),error))return fail(error);}
    const auto backups=other.store().entries(true);
    if(backups.size()!=3)return fail("three versions kept");
    for(int i=0;i<3;++i)if(!backups[i].backup||!other.read(backups[i],got,claim,error)||!same(got,make(QString("Version %1").arg(3-i))))return fail("backup order or content: "+error);
    if(!other.save(path,make("Version 4"),error)||other.store().entries(true).size()!=3)return fail("unchanged save added a version");
    // Without a backup the saved file must stay as it was.
    const auto blockedRoot=temp.filePath("blocked");{QFile f(blockedRoot);if(!f.open(QIODevice::WriteOnly))return fail("fixture");}
    ProductionRecovery blocked(blockedRoot);
    if(blocked.save(path,edited,error)||error.isEmpty()||!loadProduction(path,got,error)||!same(got,make("Version 4")))return fail("overwrote a file that could not be backed up");
    if(!blocked.save(temp.filePath("new.rbsbshow"),edited,error))return fail("new file blocked by missing backup folder");
    // Damage is detected, and other copies stay usable.
    {QFile f(backups[0].file);if(!f.open(QIODevice::Append)||f.write("x")!=1)return fail("fixture");}
    if(other.read(backups[0],got,claim,error)||!other.read(backups[1],got,claim,error))return fail("damaged copy handling");
    {QFile f(path);if(!f.open(QIODevice::WriteOnly)||f.write("not a production")<0)return fail("fixture");}
    if(other.save(path,edited,error)||QFileInfo(path).size()!=16)return fail("replaced an unreadable file without a backup");
    qInfo()<<"Production recovery QA passed: background copies, crash, clean close, separate folders, three versions, blocked backup, damage.";
    return 0;
}

#include "production_recovery.h"
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QSemaphore>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <vector>

std::function<void(const char *)> productionSaveStage;
ProtectionFormat productionProtection(){
    ProtectionFormat f;
    f.recoveryFolder="production-recovery";f.backupFolder="production-backups";f.extension="rbsbshow";f.kind="production";
    f.maxBytes=ProductionMaxBytes;f.stage=productionSaveStage;
    f.validate=[](const QByteArray &data,QString &error){Production p;return decodeProduction(data,p,error);};
    return f;
}
bool ProductionRecovery::start(const Production &production,const QByteArray &saved,const QString &source,const QString &name,
                               QObject *context,std::function<void(Outcome,const QString &)> done){
    if(running)return false;
    finish();running=true;
    const auto job=generation;
    const QPointer<QObject> target(context);
    // Results always arrive through the event loop, on the caller's thread.
    const auto deliver=[this,job,target,done=std::move(done)](Outcome outcome,const QString &error){
        if(!target)return;
        QMetaObject::invokeMethod(target,[this,job,outcome,error,done]{
            if(job!=generation)return;
            finish();
            // A session opened for an unchanged production holds no copy.
            if(QString ignored;outcome==Outcome::Clean&&!QFileInfo::exists(files.snapshotPath()))files.clear(ignored);
            done(outcome,error);
        },Qt::QueuedConnection);
    };
    // Open the session here: the worker must not change what the recovery
    // list, reading or discarding use on this thread.
    if(QString error;!files.beginSession(error)){deliver(Outcome::Failed,error);return true;}
    worker=std::thread([this,deliver,production,saved,source,name]{
        QString error;Outcome outcome=Outcome::Failed;
        if(!saved.isEmpty()&&productionState(production)==saved){if(!cancelled)deliver(Outcome::Clean,{});return;}
        const auto data=encodeProduction(production);
        if(cancelled)return;
        if(data.isEmpty())error="This production is too large or invalid for a recovery copy.";
        else if(files.writeSession(data,source,name,error))outcome=Outcome::Written;
        // The owner joins this thread before it is destroyed, and the check
        // of the job number drops results that clear() has made obsolete.
        if(!cancelled)deliver(outcome,error);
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
bool ProductionRecovery::startSave(const QString &path,const Production &production,QObject *context,std::function<void(const QString &)> done){
    if(writing)return false;
    const auto job=++generation; // the result of a copy still being made is no longer needed
    running=writing=true;
    const QPointer<QObject> target(context);
    worker=std::thread([this,job,target,path,production,done=std::move(done),copy=std::move(worker)]()mutable{
        if(copy.joinable())copy.join();
        QString error;
        if(!write(path,production,error)&&error.isEmpty())error="The production could not be saved.";
        // The owner joins this thread before it is destroyed.
        if(target)QMetaObject::invokeMethod(target,[this,job,error,done=std::move(done)]{
            if(job!=generation)return;
            finish();done(error);
        },Qt::QueuedConnection);
    });
    return true;
}
bool ProductionRecovery::save(const QString &path,const Production &production,QString &error){finish();return write(path,production,error);}
bool ProductionRecovery::write(const QString &path,const Production &production,QString &error)const{
    error.clear();files.stage("start");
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
        if(background(live,first,productionState(first),error)!=int(Outcome::Clean)||!live.store().snapshotPath().isEmpty())return fail("unchanged production was copied");
        if(background(live,edited,productionState(first),error)!=int(Outcome::Written))return fail("background copy: "+error);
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
    // Use the recovery list while the first automatic copy is held part-way.
    {
        const auto show=[&](const QString &name){ProductionRecovery gone(root);return gone.snapshot(make(name),path,name,error);};
        if(!show("Keep")||!show("Discard"))return fail("fixture: "+error);
        QSemaphore entered,release;auto held=productionProtection();
        held.validate=[&,check=held.validate,ui=QThread::currentThread()](const QByteArray &data,QString &why){
            if(QThread::currentThread()!=ui){entered.release();release.acquire();}
            return check(data,why);
        };
        ProductionRecovery live(root,held);int outcome=-1;
        if(!live.start(edited,{},path,"live",&context,[&](Outcome o,const QString &){outcome=int(o);})||!entered.tryAcquire(1,30000)){release.release();return fail("held copy did not start");}
        // Everything the list reads must be settled before the worker runs.
        const auto session=live.store().snapshotPath();QString problem;
        const auto listed=live.store().entries(true);
        if(session.isEmpty())problem="session set by the worker while the list can read it";
        for(const auto &entry:listed){
            if(!live.read(entry,got,claim,error)||!same(got,make(entry.name)))problem="read during a copy: "+error;
            if(entry.name=="Discard"&&!live.remove(entry,claim,error))problem="discard during a copy: "+error;
            claim.reset();
        }
        if(listed.size()!=2)problem=QString("%1 copies listed during a copy").arg(listed.size());
        release.release();
        QElapsedTimer limit;limit.start();while(outcome<0&&limit.elapsed()<30000)QCoreApplication::processEvents(QEventLoop::AllEvents,5);
        if(problem.isEmpty()&&(outcome!=int(Outcome::Written)||live.store().snapshotPath()!=session||!QFileInfo::exists(session)))problem="held copy result";
        if(!problem.isEmpty())return fail(problem);
        if(!live.clear(error)||QFileInfo::exists(session))return fail("close after a held copy: "+error);
        const auto left=other.store().entries(false);
        if(left.size()!=1||left.front().name!="Keep"||!other.read(left.front(),got,claim,error)||!other.remove(left.front(),claim,error))return fail("older copy not kept");
    }
    // Several first saves to one new name: every version must survive.
    for(int round=0;round<10;++round){
        const auto shared=temp.filePath(QString("shared%1.rbsbshow").arg(round));std::vector<std::thread> savers;std::atomic<int> failures{0};
        for(int i=0;i<3;++i)savers.emplace_back([&,i]{
            ProductionRecovery saver(root);const auto mine=make(QString("Saver %1").arg(i));QString why;QElapsedTimer t;t.start();
            while(!saver.save(shared,mine,why)){if(!why.contains("another instance")||t.elapsed()>20000){++failures;return;}QThread::msleep(1);}
        });
        for(auto &s:savers)s.join();
        QStringList texts;if(failures||!loadProduction(shared,got,error))return fail("simultaneous first saves");
        texts<<got.scenes[0].layers[0].art.text;
        for(const auto &entry:other.store().entries(true))if(entry.source==shared&&other.read(entry,got,claim,error))texts<<got.scenes[0].layers[0].art.text;
        texts.sort();if(texts!=QStringList{"Saver 0","Saver 1","Saver 2"})return fail("a simultaneous first save was lost: "+texts.join(", "));
        QFile::remove(shared);
    }
    QDir(root+"/production-backups").removeRecursively();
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
    // Without a lock exactly one of several first saves may report success.
    for(int round=0;round<20;++round){
        const auto shared=temp.filePath(QString("unlocked%1.rbsbshow").arg(round));std::vector<std::thread> savers;std::atomic<int> won{0},winner{-1},ready{0};
        for(int i=0;i<4;++i)savers.emplace_back([&,i]{
            ProductionRecovery saver(blockedRoot);const auto mine=make(QString("Saver %1").arg(i));QString why;
            ++ready;while(ready<4)std::this_thread::yield();
            if(saver.save(shared,mine,why)){++won;winner=i;}
        });
        for(auto &s:savers)s.join();
        if(won!=1||!loadProduction(shared,got,error)||!same(got,make(QString("Saver %1").arg(winner.load()))))return fail(QString("%1 of 4 unlocked first saves reported success").arg(won.load()));
    }
    // Damage is detected, and other copies stay usable.
    {QFile f(backups[0].file);if(!f.open(QIODevice::Append)||f.write("x")!=1)return fail("fixture");}
    if(other.read(backups[0],got,claim,error)||!other.read(backups[1],got,claim,error))return fail("damaged copy handling");
    {QFile f(path);if(!f.open(QIODevice::WriteOnly)||f.write("not a production")<0)return fail("fixture");}
    if(other.save(path,edited,error)||QFileInfo(path).size()!=16)return fail("replaced an unreadable file without a backup");
    qInfo()<<"Production recovery QA passed: background copies, crash, clean close, separate folders, three versions, blocked backup, damage.";
    return 0;
}
int ProductionRecovery::firstSaveTest(const QString &root,const QString &path,const QString &label,const QString &go){
    NativeProject art;setProductionText(art,label);const auto mine=newProduction(art);ProductionRecovery saver(root);QString error;
    QElapsedTimer limit;limit.start();
    while(!QFileInfo::exists(go)){if(limit.elapsed()>30000)return 1;std::this_thread::yield();}
    if(!saver.save(path,mine,error)){qInfo().noquote()<<label<<"refused:"<<error;return error.isEmpty()?1:3;}
    qInfo().noquote()<<label<<"saved";return 0;
}

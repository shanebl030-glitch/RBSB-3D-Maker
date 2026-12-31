#include "production_recovery_checks.h"
#include "production_recovery.h"
#include <QtWidgets>
#include <algorithm>

namespace {
void wait(int ms){QElapsedTimer t;t.start();while(t.elapsed()<ms)QApplication::processEvents(QEventLoop::AllEvents,5);}
bool until(const std::function<bool()> &ready,int ms=30000){QElapsedTimer t;t.start();while(!ready()){if(t.elapsed()>ms)return false;QApplication::processEvents(QEventLoop::AllEvents,5);}return true;}

using Step=std::function<bool(QDialog *)>;
QString problem; // first failure, with its cause
bool check(bool ok,const QString &text){if(!ok&&problem.isEmpty())problem=text;return ok;}
// Runs `action` and answers the windows it opens, in order. The window that
// is already open is ignored, so sessions and their dialogs can be nested.
bool answers(const std::function<void()> &action,const QVector<Step> &steps){
    const QPointer<QWidget> base=QApplication::activeModalWidget();
    int next=0;QPointer<QDialog> last;bool busy=false;QElapsedTimer age;age.start();QTimer timer;
    QObject::connect(&timer,&QTimer::timeout,&timer,[&]{
        auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if(busy||!d||d==base||!d->isVisible())return;
        auto *box=qobject_cast<QMessageBox*>(d);
        if(!problem.isEmpty()){ // already failed: close everything and report
            // Queued: a timer cannot fire again inside its own handler, so a
            // question opened here directly would never be answered.
            if(box&&box->button(QMessageBox::Discard))QMetaObject::invokeMethod(box->button(QMessageBox::Discard),"click",Qt::QueuedConnection);
            else QMetaObject::invokeMethod(d,"reject",Qt::QueuedConnection);
            return;
        }
        const auto title=d->windowTitle()+(box?": "+box->text():QString());
        if(d==last){if(age.elapsed()>60000){check(false,"window did not close: "+title);d->reject();}return;}
        last=d;
        if(next>=steps.size()){check(false,"unexpected window: "+title);d->reject();return;}
        busy=true;const int at=next++;
        if(!steps[at](d))check(false,QString("step %1 failed in %2").arg(at+1).arg(title));
        busy=false;age.restart();
    });
    timer.start(15);action();timer.stop();
    return check(next==steps.size(),QString("only %1 of %2 windows appeared").arg(next).arg(steps.size()))&&problem.isEmpty();
}
bool press(QWidget *w,const char *name){auto *b=w->findChild<QPushButton*>(name);if(!b||!b->isEnabled())return false;b->click();return true;}
Step file(const QString &name){return [name](QDialog *d){
    auto *f=qobject_cast<QFileDialog*>(d);auto *e=f?f->findChild<QLineEdit*>("fileNameEdit"):nullptr;if(!e)return false;
    e->setText(name);return QMetaObject::invokeMethod(f,"accept",Qt::QueuedConnection);
};}
Step answer(QMessageBox::StandardButton which){return [which](QDialog *d){auto *b=qobject_cast<QMessageBox*>(d);if(!b||!b->button(which))return false;b->button(which)->click();return true;};}
Step choose(const QString &label,const char *button){return [label,button](QDialog *d){
    auto *list=d->findChild<QListWidget*>("recoveryEntries");if(!list)return false;
    for(int i=0;i<list->count();++i)if(list->item(i)->text().contains(label)){list->setCurrentRow(i);return press(d,button);}
    return false;
};}
void setX(QDialog *studio,int value){studio->findChild<QSpinBox*>("objectTransform0")->setValue(value);}
int savedX(const QString &path){Production p;QString error;return loadProduction(path,p,error)&&!p.scenes[0].layers.isEmpty()?p.scenes[0].layers[0].transform.x:-9999;}
QString state(QDialog *studio){return studio->findChild<QLabel*>("productionRecoveryStatus")->text();}
bool copied(const QString &s){return QRegularExpression("^Recovery: \\d\\d:\\d\\d:\\d\\d$").match(s).hasMatch();}
QTimer *copyTimer(QDialog *studio){return studio->findChild<QTimer*>("productionRecoveryTimer");}
int liveCopies(const QString &root){return int(QDir(root+"/production-recovery").entryList({"*.recovery"},QDir::Files).size());}
}

void close(QDialog *studio,QMessageBox::StandardButton unsavedAnswer=QMessageBox::NoButton){
    if(unsavedAnswer==QMessageBox::NoButton)answers([&]{studio->close();},{});
    else answers([&]{studio->close();},{answer(unsavedAnswer)});
}
bool waitForCopy(QDialog *studio){
    copyTimer(studio)->setInterval(40);
    return check(until([&]{return copied(state(studio));}),"no automatic copy: "+state(studio));
}
bool report(const char *name){
    if(problem.isEmpty())return true;
    qCritical()<<name<<"failed:"<<problem;return false;
}
// Longest time the interface did not respond from `begin` until `busy` is
// false. Timing starts first, so work done inside `begin` counts as well.
qint64 longestPause(const std::function<void()> &begin,const std::function<bool()> &busy){
    QElapsedTimer gap;gap.start();qint64 worst=0;QTimer beat;
    QObject::connect(&beat,&QTimer::timeout,&beat,[&]{worst=std::max(worst,gap.restart());});beat.start(5);
    begin();
    QElapsedTimer limit;limit.start();
    while(busy()&&limit.elapsed()<60000)QApplication::processEvents(QEventLoop::WaitForMoreEvents);
    return std::max(worst,gap.elapsed());
}

bool checkProductionRecovery(const ProductionRecoveryHooks &hooks,const QString &folder){
    problem.clear();if(!QDir().mkpath(folder))return false;
    qApp->setAttribute(Qt::AA_DontUseNativeDialogs,true);
    const auto at=[&](const QString &n){return QDir(folder).absoluteFilePath(n);};
    for(const char *n:{"show.rbsbshow","elsewhere.rbsbshow","recovered.rbsbshow","show (recovered).rbsbshow"})QFile::remove(at(n));
    const auto show=at("show.rbsbshow");
    const auto backups=hooks.root+"/production-backups";
    // A normal session: automatic copy, undo, saves, versions, failed backup.
    answers(hooks.openStudio,{[&](QDialog *d){
        auto *timer=copyTimer(d);
        if(!check(timer&&timer->isActive()&&timer->interval()==30000,"30 second timer"))return false;
        timer->setInterval(40);wait(250);
        if(!check(liveCopies(hooks.root)==0&&state(d)=="Recovery: ready","copied an unchanged production"))return false;
        setX(d,11);
        if(!waitForCopy(d)||!check(liveCopies(hooks.root)==1&&d->windowTitle().endsWith("*"),"one automatic copy"))return false;
        if(!check(d->grab().save(at("studio.png")),"capture"))return false;
        // This session's own live copy is not offered to itself.
        answers([&]{press(d,"productionRecovery");},{answer(QMessageBox::Ok)});
        for(auto *b:d->findChildren<QPushButton*>())if(b->text()=="Undo")b->click();
        if(!check(until([&]{return liveCopies(hooks.root)==0;})&&!d->windowTitle().endsWith("*"),"undo to the saved state keeps a copy"))return false;
        setX(d,12);if(!waitForCopy(d))return false;
        answers([&]{press(d,"productionSave");},{file(show)});
        if(!check(savedX(show)==12&&liveCopies(hooks.root)==0&&state(d)=="Recovery: ready"&&!QDirIterator(backups,{"*.backup"},QDir::Files,QDirIterator::Subdirectories).hasNext(),"first save"))return false;
        for(int x=13;x<18;++x){setX(d,x);press(d,"productionSave");wait(5);}
        if(!check(savedX(show)==17,"repeated saves"))return false;
        // No room for a backup: the file stays, and Save As is offered.
        timer->setInterval(30000);QDir().rename(backups,backups+"-aside");
        {QFile f(backups);if(!f.open(QIODevice::WriteOnly))return false;}
        setX(d,40);
        answers([&]{press(d,"productionSave");},{answer(QMessageBox::Cancel)});
        if(!check(savedX(show)==17&&d->windowTitle().endsWith("*"),"cancelled save changed the file"))return false;
        answers([&]{press(d,"productionSave");},{[](QDialog *b){return press(b,"productionSaveElsewhere");},file(at("elsewhere.rbsbshow"))});
        if(!check(savedX(show)==17&&savedX(at("elsewhere.rbsbshow"))==40&&!d->windowTitle().endsWith("*"),"Save As after a failed backup"))return false;
        QFile::remove(backups);QDir().rename(backups+"-aside",backups);
        // Go back to an earlier version from inside the Studio.
        setX(d,41);
        answers([&]{press(d,"productionRecovery");},{[&](QDialog *list){
            auto *w=list->findChild<QListWidget*>("recoveryEntries");
            return check(w->count()==3&&w->item(0)->text().startsWith("Production · Saved version · show"),"three saved versions listed")&&
                check(!list->findChild<QPushButton*>("recoveryDiscard")->isEnabled(),"a saved version can be discarded")&&
                list->grab().save(at("versions.png"))&&press(list,"recoveryRestore");
        },answer(QMessageBox::Discard)});
        if(!check(d->windowTitle()=="Production Studio — show (recovered) *"&&d->findChild<QSpinBox*>("objectTransform0")->value()==16&&savedX(show)==17&&liveCopies(hooks.root)==1,"restored version"))return false;
        close(d,QMessageBox::Discard);
        return check(liveCopies(hooks.root)==0&&!d->isVisible(),"discard on close left a copy");
    }});
    if(!report("Production recovery session"))return false;
    // A crashed production beside crashed artwork: the main window offers both.
    QString error;NativeProject art;setProductionText(art,"Crash");auto lost=newProduction(art);lost.scenes[0].layers[0].transform.x=77;
    NativeProject design;setProductionText(design,"Lost artwork");
    {RecoveryStore a(hooks.root);ProductionRecovery p(hooks.root);
        if(!a.snapshot(design,{},"poster",error)||!p.snapshot(lost,show,"show",error))return false;}
    answers([&]{hooks.showRecovery(true);},{[&](QDialog *d){
        auto *w=d->findChild<QListWidget*>("recoveryEntries");
        return check(w->count()==2,"startup list")&&d->grab().save(at("startup.png"))&&choose("Artwork · Unsaved recovery · poster","recoveryRestore")(d);
    },[&](QDialog *d){
        auto *w=d->findChild<QListWidget*>("recoveryEntries");
        return check(w->count()==1,"production still offered")&&choose("Production · Unsaved recovery · show","recoveryRestore")(d);
    },[&](QDialog *d){
        if(!check(d->objectName()=="productionStudio"&&d->windowTitle()=="Production Studio — show (recovered) *"&&liveCopies(hooks.root)==1,"production reopened"))return false;
        // Accept the suggested name: it must not be the original file.
        answers([&]{press(d,"productionSave");},{[](QDialog *f){return QMetaObject::invokeMethod(f,"accept",Qt::QueuedConnection);}});
        if(!check(savedX(show)==17&&savedX(at("show (recovered).rbsbshow"))==77&&liveCopies(hooks.root)==0,"save recovered work beside the original"))return false;
        close(d);return true;
    }});
    if(!report("Startup recovery"))return false;
    // Discard needs confirmation and removes only that copy.
    {ProductionRecovery p(hooks.root);if(!p.snapshot(lost,{},"unwanted",error))return false;}
    answers([&]{hooks.showRecovery(true);},{choose("unwanted","recoveryDiscard"),answer(QMessageBox::No),choose("unwanted","recoveryDiscard"),answer(QMessageBox::Yes)});
    check(liveCopies(hooks.root)==0&&RecoveryStore(hooks.root,productionProtection()).entries(true).size()==3,"discard");
    if(!report("Discard"))return false;
    qInfo()<<"Production recovery UI passed: automatic copy, undo, save, failed backup with Save As, three versions, restore, startup offer for both types, discard.";
    return true;
}
bool runProductionCrashFixture(const ProductionRecoveryHooks &hooks,const QString &ready){
    problem.clear();
    answers(hooks.openStudio,{[&](QDialog *d){
        press(d,"addText");setX(d,123);if(!waitForCopy(d))return false;
        // A second edit after the first copy must also be protected.
        setX(d,137);wait(1500);
        QFile f(ready);return f.open(QIODevice::WriteOnly)&&f.write("ready")==5;
    }});
    return report("Production crash fixture");
}
bool checkProductionAfterCrash(const ProductionRecoveryHooks &hooks,const QString &folder){
    problem.clear();QDir().mkpath(folder);qApp->setAttribute(Qt::AA_DontUseNativeDialogs,true);
    const auto target=QDir(folder).absoluteFilePath("recovered-production.rbsbshow");QFile::remove(target);
    const int before=liveCopies(hooks.root);
    answers([&]{hooks.showRecovery(true);},{choose("Production · Unsaved recovery · Untitled","recoveryRestore"),[&](QDialog *d){
        answers([&]{press(d,"productionSave");},{file(target)});close(d);return true;
    }});
    Production p;QString error;
    check(loadProduction(target,p,error)&&p.scenes[0].layers.size()==2&&p.scenes[0].layers[1].transform.x==137,"recovered content "+error);
    check(liveCopies(hooks.root)==before-1,"old copy left behind, or another session's copy removed");
    if(!report("Production after crash"))return false;
    qInfo()<<"Production crash recovery passed: both edits returned, saved, no copy left.";return true;
}
bool checkProductionDiskFull(const ProductionRecoveryHooks &hooks,const QString &project){
    problem.clear();qApp->setAttribute(Qt::AA_DontUseNativeDialogs,true);
    answers(hooks.openStudio,{[&](QDialog *d){
        answers([&]{press(d,"productionOpen");},{file(project)});
        const int before=savedX(project);setX(d,before+1);copyTimer(d)->setInterval(40);
        if(!check(until([&]{return state(d)=="Recovery: failed";}),"full disk not reported: "+state(d)))return false;
        answers([&]{press(d,"productionSave");},{[](QDialog *b){return check(qobject_cast<QMessageBox*>(b)&&static_cast<QMessageBox*>(b)->text().contains("disk may be full"),"cause not explained")&&answer(QMessageBox::Cancel)(b);}});
        if(!check(savedX(project)==before&&d->windowTitle().endsWith("*"),"file changed without a backup"))return false;
        close(d,QMessageBox::Discard);return check(savedX(project)==before,"file changed on close");
    }});
    if(!report("Production full disk"))return false;
    qInfo()<<"Production full disk check passed: failure shown, saved file unchanged.";return true;
}
bool checkLargeProductionRecovery(const ProductionRecoveryHooks &hooks,const QString &folder){
    problem.clear();QDir().mkpath(folder);qApp->setAttribute(Qt::AA_DontUseNativeDialogs,true);
    // Noise does not compress, so this comes close to the 96 MiB limit.
    NativeProject art;setProductionText(art,"RBSB");QString error;
    auto big=newProduction(art);quint32 seed=1;
    auto &layers=big.scenes[0].layers;const auto base=layers[0];layers.clear();
    for(int l=0;l<6;++l){
        auto layer=base;layer.name=QString("Layer %1").arg(l+1);
        for(auto &texture:layer.art.look.textures){
            QImage noise(960,940,QImage::Format_RGB32);
            for(int y=0;y<noise.height();++y)for(int x=0;x<noise.width();++x){seed=seed*1664525u+1013904223u;noise.setPixel(x,y,0xff000000u|(seed>>8));}
            if(!makeSurfaceTexture(noise,"noise",texture,error)){qCritical()<<"Large production:"<<error;return false;}
            texture.enabled=true;
        }
        layers.append(layer);
    }
    const auto path=QDir(folder).absoluteFilePath("large.rbsbshow");QFile::remove(path);
    if(!saveProduction(path,big,error)){qCritical()<<"Large production:"<<error;return false;}
    const double mib=double(QFileInfo(path).size())/1048576;
    answers(hooks.openStudio,{[&](QDialog *d){
        copyTimer(d)->stop();
        answers([&]{press(d,"productionOpen");},{file(path)});
        // Use the recovery list while the first automatic copy is still being
        // made: discard one older copy, then recover another.
        {ProductionRecovery a(hooks.root),b(hooks.root);const auto small=newProduction(art);
            if(!a.snapshot(small,{},"older one",error)||!b.snapshot(small,{},"older two",error))return check(false,"fixture "+error);}
        const auto begin=[&]{QObject::connect(copyTimer(d),&QTimer::timeout,d,[d]{copyTimer(d)->stop();},Qt::SingleShotConnection);copyTimer(d)->start(1);wait(20);};
        setX(d,3);begin();
        answers([&]{press(d,"productionRecovery");},{choose("older one","recoveryDiscard"),answer(QMessageBox::Yes),[&](QDialog *list){
            return check(state(d)=="Recovery: ready"&&list->findChild<QListWidget*>("recoveryEntries")->count()==1,"list during the first copy")&&press(list,"recoveryLater");}});
        if(!check(until([&]{return copied(state(d));})&&liveCopies(hooks.root)==2,"first copy after using the list"))return false;
        answers([&]{press(d,"productionSave");},{});
        setX(d,4);begin();
        answers([&]{press(d,"productionRecovery");},{choose("older two","recoveryRestore"),answer(QMessageBox::Discard)});
        wait(6000); // longer than the abandoned copy would have taken
        if(!check(d->windowTitle()=="Production Studio — older two (recovered) *"&&d->findChild<QSpinBox*>("objectTransform0")->value()==0&&liveCopies(hooks.root)==1&&savedX(path)==3,"recover during a copy"))return false;
        answers([&]{press(d,"productionOpen");},{answer(QMessageBox::Discard),file(path)});
        if(!check(liveCopies(hooks.root)==0,"copies after opening"))return false;
        QElapsedTimer t;t.start();setX(d,5);const auto edit=t.elapsed();wait(1500);
        const auto idle=longestPause([]{},[&,w=QElapsedTimer()]()mutable{if(!w.isValid())w.start();return w.elapsed()<1500;});
        t.restart();
        // One interval of 50 ms; the next would be 30 seconds later.
        QObject::connect(copyTimer(d),&QTimer::timeout,d,[d]{copyTimer(d)->setInterval(30000);},Qt::SingleShotConnection);
        const auto during=longestPause([&]{copyTimer(d)->start(50);},[&]{return !copied(state(d))&&state(d)!="Recovery: failed";});const auto copy=t.elapsed();
        if(!check(copied(state(d)),"large copy: "+state(d)))return false;
        t.restart();press(d,"productionSave");const auto save=t.elapsed();
        qInfo().noquote()<<QString("Large production %1 MiB: edit %2 ms; background copy %3 ms, longest interface pause %4 ms (idle %5 ms); save with backup %6 ms")
            .arg(mib,0,'f',1).arg(edit).arg(copy).arg(during).arg(idle).arg(save);
        if(!check(savedX(path)==5&&d->windowTitle()=="Production Studio — large.rbsbshow","large save"))return false;
        if(!check(during<idle+250,"interface paused while copying"))return false;
        close(d);return true;
    }});
    if(!qEnvironmentVariableIsSet("KEEPBIG"))QFile::remove(path);return report("Large production");
}

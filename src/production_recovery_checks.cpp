#include "production_recovery_checks.h"
#include "production_check_tools.h"

using namespace StudioChecks;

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
        for(int x=13;x<18;++x){setX(d,x);press(d,"productionSave");if(!settled(d))return false;wait(5);}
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
        t.restart();press(d,"productionSave");if(!settled(d))return false;const auto save=t.elapsed();
        qInfo().noquote()<<QString("Large production %1 MiB: edit %2 ms; background copy %3 ms, longest interface pause %4 ms (idle %5 ms); save with backup %6 ms")
            .arg(mib,0,'f',1).arg(edit).arg(copy).arg(during).arg(idle).arg(save);
        if(!check(savedX(path)==5&&d->windowTitle()=="Production Studio — large.rbsbshow","large save"))return false;
        if(!check(during<idle+250,"interface paused while copying"))return false;
        close(d);return true;
    }});
    if(!qEnvironmentVariableIsSet("KEEPBIG"))QFile::remove(path);return report("Large production");
}

// Times of the work done for an edit, a selection, undo and redo, without the
// drawing that follows, and the longest pause while saving. The limits are
// those agreed for 0.9.0-dev16.
bool checkProductionSpeed(const ProductionRecoveryHooks &hooks,const QString &folder){
    problem.clear();QDir().mkpath(folder);qApp->setAttribute(Qt::AA_DontUseNativeDialogs,true);
    // Shared build servers are slower and uneven, so they may allow more.
    const double allowance=std::max(1.,qEnvironmentVariable("RBSB_SPEED_ALLOWANCE","1").toDouble());
    const double ActionLimit=30*allowance,PauseLimit=250*allowance;
    NativeProject art;quint32 seed=1;QString error;QStringList lines;QJsonArray results;
    const auto build=[&](int scenes,int layers,int textured,const QString &text){
        setProductionText(art,text);Production p=newProduction(art);const auto first=p.scenes[0].layers[0];p.scenes.clear();
        for(int s=0;s<scenes;++s){
            auto scene=newProductionScene(art,QString("Scene %1").arg(s+1));scene.durationMs=1000;
            for(int k=0;k<layers;++k){
                auto l=first;l.name=QString("Layer %1").arg(k+1);setProductionText(l.art,QString("%1 %2").arg(text).arg(s*layers+k));
                l.transform.y=-60+k*20;l.transform.width=l.transform.height=40;
                // Noise does not compress, so these are the largest images.
                if(textured-->0)for(auto &texture:l.art.look.textures){
                    QImage noise(960,940,QImage::Format_RGB32);
                    for(int y=0;y<noise.height();++y)for(int x=0;x<noise.width();++x){seed=seed*1664525u+1013904223u;noise.setPixel(x,y,0xff000000u|(seed>>8));}
                    if(!makeSurfaceTexture(noise,"noise",texture,error))check(false,error);
                    texture.enabled=true;
                }
                scene.layers.append(l);
            }
            p.scenes.append(scene);
        }
        return p;
    };
    struct Case{const char *name;int scenes,layers,textured;const char *text;};
    for(const auto &c:{Case{"1 scene, 1 layer",1,1,0,"RBSB 3D"},Case{"4 scenes, 16 layers, 2 with images",4,4,2,"Brothers"},
                       Case{"8 scenes, 96 layers, no images",8,12,0,"Production"},Case{"2 scenes, 6 layers, all with images",2,3,6,"RBSB"}}){
        const auto path=QDir(folder).absoluteFilePath("speed.rbsbshow");QFile::remove(path);
        if(!saveProduction(path,build(c.scenes,c.layers,c.textured,c.text),error)){qCritical()<<"Speed fixture:"<<error;return false;}
        const double mib=double(QFileInfo(path).size())/1048576;
        answers(hooks.openStudio,{[&](QDialog *d){
            answers([&]{press(d,"productionOpen");},{file(path)});copyTimer(d)->stop();wait(300);
            auto *x=d->findChild<QSpinBox*>("objectTransform0"),*y=d->findChild<QSpinBox*>("objectTransform1");
            auto *layers=d->findChild<QListWidget*>("productionLayers");QPushButton *undo=nullptr,*redo=nullptr;
            for(auto *b:d->findChildren<QPushButton*>()){if(b->text()=="Undo")undo=b;if(b->text()=="Redo")redo=b;}
            if(!check(x&&y&&layers&&undo&&redo,"controls"))return false;
            // Measure with a full Undo history, the slowest case.
            for(int i=0;i<110;++i){(i%2?y:x)->setValue(-i);if(i%20==19)wait(20);}
            struct Times{double median=0,p95=0,worst=0;};
            const auto measure=[&](const std::function<void(int)> &act){
                QVector<double> v;
                for(int i=0;i<40;++i){QElapsedTimer t;t.start();act(i);v.append(double(t.nsecsElapsed())/1e6);if(i%8==7)wait(40);}
                std::sort(v.begin(),v.end());return Times{v[20],v[37],v[39]};
            };
            QVector<QPair<QString,Times>> actions;
            actions.append({"edit",measure([&](int i){(i%2?y:x)->setValue(i+1);})});
            if(layers->count()>1)actions.append({"select",measure([&](int i){layers->setCurrentRow(i%2);})});
            layers->setCurrentRow(0);
            actions.append({"undo and redo",measure([&](int i){(i%2?redo:undo)->click();})});
            wait(400);QElapsedTimer t;t.start();
            const auto pause=longestPause([&]{press(d,"productionSave");},[&]{return saving(d);});const auto took=t.elapsed();
            if(!check(!d->windowTitle().endsWith("*")&&savedX(path)==x->value(),"saved content"))return false;
            QJsonObject result{{"production",c.name},{"MiB",mib},{"saveMs",took},{"longestPauseMs",pause}};
            auto line=QString("%1 (%2 MiB):").arg(c.name).arg(mib,0,'f',1);
            for(const auto &[name,v]:actions){
                line+=QString(" %1 %2/%3/%4 ms;").arg(name).arg(v.median,0,'f',1).arg(v.p95,0,'f',1).arg(v.worst,0,'f',1);
                result[name]=QJsonObject{{"medianMs",v.median},{"p95Ms",v.p95},{"worstMs",v.worst}};
            }
            lines+=line+QString(" save %1 ms, longest pause %2 ms").arg(took).arg(pause);results.append(result);
            qInfo().noquote()<<"Production speed"<<lines.last();
            for(const auto &[name,v]:actions)check(v.p95<ActionLimit,QString("%1, %2: 95th percentile %3 ms").arg(c.name,name).arg(v.p95,0,'f',1));
            check(double(pause)<PauseLimit,QString("%1: the window paused for %2 ms while saving").arg(c.name).arg(pause));
            close(d);return problem.isEmpty();
        }});
        QFile::remove(path);
        QFile f(QDir(folder).filePath("production-speed.json"));if(f.open(QIODevice::WriteOnly))f.write(QJsonDocument(results).toJson());
        if(!report("Production speed"))return false;
    }
    qInfo()<<"Production speed passed: median/95th percentile/worst of 40; limits"<<ActionLimit<<"ms (95th percentile) and"<<PauseLimit<<"ms.";
    return true;
}

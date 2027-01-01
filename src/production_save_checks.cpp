#include "production_recovery_checks.h"
#include "production_check_tools.h"
#include <QSemaphore>

using namespace StudioChecks;

namespace {
// Stops the saving thread at a named step until it is let go, so that each
// overlap is produced every time instead of by luck.
class Hold {
    QMutex lock;QString step;QSemaphore arrived,go;int count=0;
public:
    Hold(){productionSaveStage=[this](const char *name){
        {QMutexLocker guard(&lock);if(step!=QLatin1String(name))return;step.clear();++count;}
        arrived.release();go.acquire();
    };}
    ~Hold(){productionSaveStage={};go.release(100);}
    void at(const char *name){QMutexLocker guard(&lock);step=QLatin1String(name);}
    bool reached(){return check(until([&]{return arrived.tryAcquire();}),"the save did not reach the held step");}
    void release(){go.release();}
};
QByteArray bytes(const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();}
int x(QDialog *d){return d->findChild<QSpinBox*>("objectTransform0")->value();}
bool starred(QDialog *d){return d->windowTitle().endsWith("*");}
void button(QDialog *d,const QString &text){for(auto *b:d->findChildren<QPushButton*>())if(b->text()==text&&b->isEnabled()){b->click();return;}check(false,"no button "+text);}
// The X position in this session's automatic copy, or -9999.
int copyX(const QString &root){
    const QDir dir(root+"/production-recovery");int found=-9999;
    for(const auto &name:dir.entryList({"*.recovery"},QDir::Files)){
        auto data=bytes(dir.filePath(name));data=data.mid(data.indexOf('\n')+1);
        Production p;QString error;if(decodeProduction(data,p,error))found=p.scenes[0].layers[0].transform.x;
    }
    return found;
}
int backupCount(const QString &root){int n=0;QDirIterator it(root+"/production-backups",{"*.backup"},QDir::Files,QDirIterator::Subdirectories);while(it.hasNext()){it.next();++n;}return n;}
}

bool checkProductionSaving(const ProductionRecoveryHooks &hooks,const QString &folder){
    problem.clear();if(!QDir().mkpath(folder))return false;
    qApp->setAttribute(Qt::AA_DontUseNativeDialogs,true);
    const auto at=[&](const QString &n){return QDir(folder).absoluteFilePath(n);};
    const auto show=at("saving.rbsbshow"),other=at("saving-other.rbsbshow"),next=at("saving-next.rbsbshow");
    for(const auto &f:{show,other,next})QFile::remove(f);
    NativeProject art;setProductionText(art,"RBSB");auto base=newProduction(art);QString error;
    base.scenes[0].layers[0].transform.x=1;if(!saveProduction(show,base,error))return false;
    base.scenes[0].layers[0].transform.x=100;if(!saveProduction(next,base,error))return false;
    Hold hold; // before the Studio opens, which copies it
    const auto open=[&](QDialog *d,const QString &path,std::initializer_list<Step> before={}){
        QVector<Step> steps(before);steps.append(file(path));
        return answers([&]{press(d,"productionOpen");},steps);
    };
    // Presses Save and stops the worker at `step`.
    const auto holdSave=[&](QDialog *d,const char *step){hold.at(step);press(d,"productionSave");return check(saving(d),"no Saving message")&&hold.reached();};
    const auto letGo=[&](QDialog *d){hold.release();return settled(d);};
    const auto done=[](const char *what){if(problem.isEmpty())qInfo()<<"Production saving passed:"<<what;return problem.isEmpty();};
    answers(hooks.openStudio,{[&](QDialog *d){
        copyTimer(d)->stop();if(!open(d,show))return false;
        // Edits, undo and redo during a save.
        for(const char *step:{"start","backup","commit","committed"}){
            setX(d,10);if(starred(d)){press(d,"productionSave");if(!settled(d))return false;}
            setX(d,20);if(!holdSave(d,step))return false;
            const int onDisk=QString(step)=="committed"?20:10;
            setX(d,30);wait(60);
            if(!check(starred(d)&&savedX(show)==onDisk&&x(d)==30,QString("edit while held at %1: disk %2").arg(step).arg(savedX(show))))return false;
            if(!letGo(d)||!check(savedX(show)==20&&starred(d)&&x(d)==30,QString("after %1: disk %2, %3").arg(step).arg(savedX(show)).arg(d->windowTitle())))return false;
            if(!check(until([&]{return copyX(hooks.root)==30;}),"later edit has no recovery copy"))return false;
            button(d,"Undo");if(!check(x(d)==20&&!starred(d),"undo to the saved content"))return false;
            button(d,"Redo");if(!check(x(d)==30&&starred(d),"redo after saving"))return false;
            button(d,"Undo");button(d,"Undo");if(!check(x(d)==10&&starred(d),"undo past the save"))return false;
            button(d,"Redo");if(!check(x(d)==20&&!starred(d),"redo to the saved content"))return false;
        }
        setX(d,25);if(!holdSave(d,"commit"))return false;
        button(d,"Undo");if(!check(x(d)==20,"undo during a save"))return false;
        if(!letGo(d)||!check(savedX(show)==25&&starred(d),"undo during a save counted as saved"))return false;
        button(d,"Redo");if(!check(x(d)==25&&!starred(d),"redo to what was saved"))return false;
        // Selecting a layer changes nothing.
        d->findChild<QListWidget*>("productionLayers")->setCurrentRow(-1);d->findChild<QListWidget*>("productionLayers")->setCurrentRow(0);
        if(!check(!starred(d),"selection counted as a change")||!done("edit, undo, redo and selection around a save at every step"))return false;

        // Save pressed again during a save.
        setX(d,40);if(!holdSave(d,"commit"))return false;
        press(d,"productionSave"); // nothing new
        setX(d,41);press(d,"productionSave");setX(d,42);press(d,"productionSave");setX(d,43);
        if(!letGo(d)||!check(savedX(show)==42&&starred(d)&&x(d)==43,QString("queued saves: disk %1").arg(savedX(show))))return false;
        if(!check(backupCount(hooks.root)==3,QString("%1 backups").arg(backupCount(hooks.root))))return false;
        QSet<int> kept;{ProductionRecovery look(hooks.root);for(const auto &e:look.store().entries(true)){Production p;std::unique_ptr<QLockFile> claim;if(e.backup&&look.read(e,p,claim,error))kept.insert(p.scenes[0].layers[0].transform.x);}}
        if(!check(kept.contains(40)&&kept.contains(25)&&!kept.contains(41),"backups after queued saves")||!done("save pressed again during a save"))return false;

        // Save As during a save, and a save during that.
        setX(d,50);if(!holdSave(d,"commit"))return false;
        setX(d,51);if(!answers([&]{press(d,"productionSaveAs");QTimer::singleShot(0,d,[&]{hold.release();});},{file(other)})||!settled(d))return false;
        if(!check(savedX(show)==50&&savedX(other)==51&&d->windowTitle()=="Production Studio — saving-other.rbsbshow","Save As during a save: "+d->windowTitle()))return false;
        QFile::remove(other);if(!open(d,show)||!done("Save As during a save"))return false;

        // The 30 second copy during a save, and a save during that copy.
        setX(d,60);if(!holdSave(d,"commit"))return false;
        setX(d,61);copyTimer(d)->start(10);wait(200);copyTimer(d)->stop();
        if(!check(liveCopies(hooks.root)==0&&saving(d),"copy made during a save"))return false;
        if(!letGo(d)||!check(until([&]{return copyX(hooks.root)==61;}),"no copy after the save"))return false;
        setX(d,62);hold.at("copy");copyTimer(d)->start(10);const bool held=hold.reached();copyTimer(d)->stop();if(!held)return false;
        QElapsedTimer t;t.start();press(d,"productionSave");
        if(!check(t.elapsed()<200&&saving(d),"Save waited for the copy"))return false;
        if(!letGo(d)||!check(savedX(show)==62&&!starred(d)&&liveCopies(hooks.root)==0,"save during a copy")||!done("recovery copies and saves take turns"))return false;

        // New, Open, recovery, export and closing wait, with a live window.
        const auto whileHeld=[&](const std::function<void()> &action,const QVector<Step> &steps){
            int beats=0;bool notice=false;QTimer beat;QObject::connect(&beat,&QTimer::timeout,&beat,[&]{
                auto *w=QApplication::activeModalWidget();if(!w||w->objectName()!="productionSaving")return;
                if(!notice){w->grab().save(at("finishing-save.png"));w->close();QMetaObject::invokeMethod(w,"reject");}
                notice=true;if(++beats==15)hold.release();
            });beat.start(20);
            const bool ok=answers(action,steps);if(beats<15)hold.release(); // never leave the worker held
            return check(notice&&beats>=15,"no Finishing save notice")&&ok;
        };
        setX(d,70);if(!holdSave(d,"commit"))return false;setX(d,71);
        if(!whileHeld([&]{press(d,"productionNew");},{answer(QMessageBox::Cancel)})||!check(savedX(show)==70&&x(d)==71&&starred(d),"New, then Cancel"))return false;
        if(!holdSave(d,"commit"))return false;
        if(!whileHeld([&]{press(d,"productionNew");},{})||!check(savedX(show)==71&&d->windowTitle()=="Production Studio — Untitled","New during a save"))return false;
        if(!open(d,show))return false;
        setX(d,72);if(!holdSave(d,"commit"))return false;setX(d,73);
        if(!whileHeld([&]{press(d,"productionOpen");},{answer(QMessageBox::Discard),file(next)})||!check(savedX(show)==72&&x(d)==100&&savedX(next)==100&&!starred(d),"Open during a save"))return false;
        if(!open(d,show))return false;
        setX(d,74);if(!holdSave(d,"commit"))return false;setX(d,75);
        if(!whileHeld([&]{press(d,"productionRecovery");},{choose("Saved version","recoveryRestore"),answer(QMessageBox::Save)})||
           !check(savedX(show)==75&&d->windowTitle()=="Production Studio — saving (recovered) *","recovery during a save: "+d->windowTitle()))return false;
        if(!open(d,show,{answer(QMessageBox::Discard)}))return false;
        setX(d,76);if(!holdSave(d,"commit"))return false;
        if(!whileHeld([&]{press(d,"exportProduction");},{[](QDialog *e){if(e->objectName()!="animationExportDialog")return false;e->reject();return true;}})||!check(savedX(show)==76,"export during a save"))return false;
        if(!done("New, Open, recovery and export wait for a save"))return false;

        // A failure keeps the file, the edits and a copy of the newest work.
        const auto folderOf=hooks.root+"/production-backups";const auto before=bytes(show);
        setX(d,80);if(!holdSave(d,"start"))return false;
        QDir().rename(folderOf,folderOf+"-aside");{QFile f(folderOf);if(!f.open(QIODevice::WriteOnly))return false;}
        setX(d,81);press(d,"productionSave");setX(d,82);
        if(!answers([&]{hold.release();},{answer(QMessageBox::Cancel)})||!check(bytes(show)==before&&starred(d)&&x(d)==82,"failed save"))return false;
        if(!check(until([&]{return copyX(hooks.root)==82;}),"no recovery copy after a failed save"))return false;
        // The message waits until another dialog has closed.
        setX(d,83);if(!holdSave(d,"start"))return false;
        if(!answers([&]{press(d,"layerMotion");},{[&](QDialog *m){
            hold.release();until([&]{return !saving(d);});wait(500);
            if(!check(QApplication::activeModalWidget()==m,"the failure covered another dialog"))return false;
            m->reject();return true;
        },answer(QMessageBox::Cancel)}))return false;
        // Closing during a save that fails keeps the production open.
        if(!holdSave(d,"start")||!whileHeld([&]{d->close();},{answer(QMessageBox::Cancel)})||!check(d->isVisible()&&bytes(show)==before&&x(d)==83,"closing after a failed save"))return false;
        QFile::remove(folderOf);QDir().rename(folderOf+"-aside",folderOf);
        press(d,"productionSave");if(!settled(d)||!check(savedX(show)==83&&!starred(d)&&liveCopies(hooks.root)==0,"saving again after a failure")||!done("failed saves keep the file, edits and a copy"))return false;

        // A new file created by someone else while ours is being written.
        setX(d,90);hold.at("commit");
        if(!answers([&]{press(d,"productionSaveAs");if(hold.reached()){QFile f(other);if(f.open(QIODevice::WriteOnly))f.write("someone else");}hold.release();},{file(other),answer(QMessageBox::Cancel)})||
           !check(bytes(other)=="someone else"&&savedX(show)==83&&starred(d),"a competing new file was replaced")||!done("a competing first save is not replaced"))return false;
        QFile::remove(other);

        // One continuous change is one step, and a save starts a new one.
        setX(d,0);wait(1100);for(int i=1;i<=30;++i)setX(d,i);
        button(d,"Undo");if(!check(x(d)==0,"a held arrow is not one step"))return false;
        for(int i=1;i<=5;++i)setX(d,i);press(d,"productionSave");setX(d,6);if(!settled(d))return false;
        button(d,"Undo");if(!check(x(d)==5&&!starred(d),"a step crossed a save"))return false;
        setX(d,7);d->findChild<QSpinBox*>("objectTransform1")->setValue(9);setX(d,8);
        button(d,"Undo");if(!check(x(d)==7,"steps of different controls were joined"))return false;
        for(int i=0;i<130;++i){setX(d,200+i);d->findChild<QSpinBox*>("objectTransform1")->setValue(i-60);}
        int steps=0;for(auto *b:d->findChildren<QPushButton*>())if(b->text()=="Undo")while(b->isEnabled()){b->click();++steps;}
        if(!check(steps==100,QString("%1 undo steps").arg(steps))||!check(x(d)==279,QString("oldest step: %1").arg(x(d))))return false;
        for(auto *b:d->findChildren<QPushButton*>())if(b->text()=="Redo")while(b->isEnabled())b->click();
        if(!check(x(d)==329,"redo all")||!done("grouped steps and 100 undo steps"))return false;

        // The report plays for 10 seconds; Pause stops it without one.
        press(d,"productionPlaybackReport");wait(300);press(d,"productionPlay");wait(200);
        if(!check(!QApplication::activeModalWidget()||QApplication::activeModalWidget()==d,"report after Pause"))return false;
        if(!answers([&]{press(d,"productionPlaybackReport");wait(10500);},{[&](QDialog *r){
            const auto text=r->findChild<QPlainTextEdit*>("playbackReportText")->toPlainText();
            r->grab().save(at("playback-report.png"));press(r,"playbackReportCopy");
            const bool ok=check(QRegularExpression("Measured: ([6-9]|1\\d)\\.\\d seconds").match(text).hasMatch()&&text.contains("Graphics: ")&&!text.contains("not reported")&&text.contains("Created By Shane BlackbuRn")&&
                text.contains("Different frames shown: ")&&QGuiApplication::clipboard()->text()==text,"playback report: "+text);r->reject();return ok;
        }}))return false;
        if(!check(!starred(d)||x(d)==329,"the report changed the production")||!done("playback report"))return false;

        // Closing during a save, with a later edit that is then discarded.
        setX(d,95);if(!holdSave(d,"commit"))return false;setX(d,96);
        if(!whileHeld([&]{d->close();},{answer(QMessageBox::Discard)}))return false;
        return check(!d->isVisible()&&savedX(show)==95&&liveCopies(hooks.root)==0,"closing during a save")&&done("closing waits for a save");
    }});
    return report("Production saving");
}
// Stops a save for good at `stage`, with a later edit protected, so that the
// process can be killed there.
bool runInterruptedSave(const ProductionRecoveryHooks &hooks,const QString &folder){
    problem.clear();const auto path=QDir(folder).absoluteFilePath("interrupted.rbsbshow");
    const auto stage=qEnvironmentVariable("RBSB_HOLD_SAVE").toLatin1();Hold hold;
    answers(hooks.openStudio,{[&](QDialog *d){
        if(!answers([&]{press(d,"productionOpen");},{file(path)}))return false;
        setX(d,20);if(!waitForCopy(d))return false;
        copyTimer(d)->stop();wait(100);
        hold.at(stage.constData());press(d,"productionSave");if(!hold.reached())return false;
        setX(d,30);QFile f(QDir(folder).filePath("ready"));
        if(!f.open(QIODevice::WriteOnly)||f.write("ready")!=5)return false;
        f.close();wait(600000);return false;
    }});
    return report("Interrupted save fixture");
}
bool checkAfterInterruptedSave(const ProductionRecoveryHooks &hooks,const QString &folder){
    problem.clear();const auto path=QDir(folder).absoluteFilePath("interrupted.rbsbshow");const auto before=bytes(path);
    answers([&]{hooks.showRecovery(true);},{choose("Production · Unsaved recovery · interrupted","recoveryRestore"),[&](QDialog *d){
        const bool ok=check(x(d)==20&&d->windowTitle()=="Production Studio — interrupted (recovered) *","recovered content");close(d,QMessageBox::Discard);return ok;
    }});
    check(bytes(path)==before,"the saved file changed during recovery");
    if(!report("After an interrupted save"))return false;
    qInfo()<<"Production recovery after an interrupted save passed.";return true;
}

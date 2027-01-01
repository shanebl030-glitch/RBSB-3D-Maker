#pragma once
#include "production_recovery.h"
#include <QtWidgets>
#include <algorithm>

// Shared by the Production Studio checks, which drive the real windows,
// buttons and dialogs as a user would.
namespace StudioChecks {
inline void wait(int ms){QElapsedTimer t;t.start();while(t.elapsed()<ms)QApplication::processEvents(QEventLoop::AllEvents,5);}
inline bool until(const std::function<bool()> &ready,int ms=30000){QElapsedTimer t;t.start();while(!ready()){if(t.elapsed()>ms)return false;QApplication::processEvents(QEventLoop::AllEvents,5);}return true;}

inline QString state(QDialog *studio){return studio->findChild<QLabel*>("productionRecoveryStatus")->text();}
inline bool saving(QDialog *studio){return state(studio)=="Saving…";}
using Step=std::function<bool(QDialog *)>;
inline QString problem; // first failure, with its cause
inline bool check(bool ok,const QString &text){if(!ok&&problem.isEmpty())problem=text;return ok;}
// Runs `action` and answers the windows it opens, in order. The window that
// is already open is ignored, so sessions and their dialogs can be nested.
inline bool answers(const std::function<void()> &action,const QVector<Step> &steps){
    const QPointer<QWidget> base=QApplication::activeModalWidget();
    int next=0;QPointer<QDialog> last;bool busy=false;QElapsedTimer age;age.start();QTimer timer;
    QObject::connect(&timer,&QTimer::timeout,&timer,[&]{
        auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        // "Finishing save…" closes by itself and takes no answer.
        if(busy||!d||d==base||!d->isVisible()||d->objectName()=="productionSaving")return;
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
    timer.start(15);action();
    // A background save can report its failure after the action returned.
    until([&]{auto *d=qobject_cast<QDialog*>(base.data());return (next>=steps.size()||!problem.isEmpty())&&(!d||d->objectName()!="productionStudio"||!d->isVisible()||!saving(d));},120000);
    timer.stop();
    return check(next==steps.size(),QString("only %1 of %2 windows appeared").arg(next).arg(steps.size()))&&problem.isEmpty();
}
inline bool press(QWidget *w,const char *name){
    if(auto *a=w->findChild<QAction*>(name)){if(!a->isEnabled())return false;a->trigger();return true;} // in a menu
    auto *b=w->findChild<QPushButton*>(name);if(!b||!b->isEnabled())return false;b->click();return true;
}
inline Step file(const QString &name){return [name](QDialog *d){
    auto *f=qobject_cast<QFileDialog*>(d);auto *e=f?f->findChild<QLineEdit*>("fileNameEdit"):nullptr;if(!e)return false;
    e->setText(name);return QMetaObject::invokeMethod(f,"accept",Qt::QueuedConnection);
};}
inline Step answer(QMessageBox::StandardButton which){return [which](QDialog *d){auto *b=qobject_cast<QMessageBox*>(d);if(!b||!b->button(which))return false;b->button(which)->click();return true;};}
inline Step choose(const QString &label,const char *button){return [label,button](QDialog *d){
    auto *list=d->findChild<QListWidget*>("recoveryEntries");if(!list)return false;
    for(int i=0;i<list->count();++i)if(list->item(i)->text().contains(label)){list->setCurrentRow(i);return press(d,button);}
    return false;
};}
inline void setX(QDialog *studio,int value){studio->findChild<QSpinBox*>("objectTransform0")->setValue(value);}
inline int savedX(const QString &path){Production p;QString error;return loadProduction(path,p,error)&&!p.scenes[0].layers.isEmpty()?p.scenes[0].layers[0].transform.x:-9999;}
inline bool copied(const QString &s){return QRegularExpression("^Recovery: \\d\\d:\\d\\d:\\d\\d$").match(s).hasMatch();}
inline QTimer *copyTimer(QDialog *studio){return studio->findChild<QTimer*>("productionRecoveryTimer");}
inline bool settled(QDialog *studio){return check(until([&]{return !saving(studio);},120000),"the save did not finish");}
inline int liveCopies(const QString &root){return int(QDir(root+"/production-recovery").entryList({"*.recovery"},QDir::Files).size());}

inline void close(QDialog *studio,QMessageBox::StandardButton unsavedAnswer=QMessageBox::NoButton){
    if(unsavedAnswer==QMessageBox::NoButton)answers([&]{studio->close();},{});
    else answers([&]{studio->close();},{answer(unsavedAnswer)});
}
inline bool waitForCopy(QDialog *studio){
    copyTimer(studio)->setInterval(40);
    return check(until([&]{return copied(state(studio));}),"no automatic copy: "+state(studio));
}
inline bool report(const char *name){
    if(problem.isEmpty())return true;
    qCritical()<<name<<"failed:"<<problem;return false;
}
// Longest time the interface did not respond from `begin` until `busy` is
// false. Timing starts first, so work done inside `begin` counts as well.
inline qint64 longestPause(const std::function<void()> &begin,const std::function<bool()> &busy){
    QElapsedTimer gap;gap.start();qint64 worst=0;QTimer beat;
    QObject::connect(&beat,&QTimer::timeout,&beat,[&]{worst=std::max(worst,gap.restart());});beat.start(5);
    begin();
    QElapsedTimer limit;limit.start();
    while(busy()&&limit.elapsed()<60000)QApplication::processEvents(QEventLoop::WaitForMoreEvents);
    return std::max(worst,gap.elapsed());
}
}

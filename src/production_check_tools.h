#pragma once
#include "production_recovery.h"
#include <QtWidgets>
#include <algorithm>

// Qt's own test library uses this to deliver keyboard shortcuts.
extern Q_GUI_EXPORT bool qt_sendShortcutOverrideEvent(QObject *o,ulong timestamp,int k,Qt::KeyboardModifiers mods,const QString &text,bool autorep,ushort count);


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
        // "Finishing save…" and progress close by themselves and take no answer.
        if(busy||!d||d==base||!d->isVisible()||d->objectName()=="productionSaving"||qobject_cast<QProgressDialog*>(d))return;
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
inline void key(QWidget *w,int k,Qt::KeyboardModifiers mods=Qt::NoModifier,const QString &text={}){
    // Shortcuts need an active window. A bare test screen has no window manager
    // to give one, and a closing dialog can take the activation away again.
    check(until([&]{
        if(!w->isActiveWindow())QApplication::setActiveWindow(w->window());
        w->setFocus(Qt::OtherFocusReason);QApplication::processEvents();return QApplication::focusWidget()==w;
    },5000),"no keyboard focus for "+w->objectName());
    if(qt_sendShortcutOverrideEvent(w,0,k,mods,text,false,1))return;
    auto *to=QApplication::focusWidget()?QApplication::focusWidget():w;
    QKeyEvent down(QEvent::KeyPress,k,mods,text),up(QEvent::KeyRelease,k,mods,text);
    QApplication::sendEvent(to,&down);QApplication::sendEvent(to,&up);
}
inline void mouse(QWidget *w,QEvent::Type type,QPoint at,Qt::MouseButton button,Qt::MouseButtons buttons){
    QMouseEvent e(type,at,w->mapToGlobal(at),button,buttons,Qt::NoModifier);QApplication::sendEvent(w,&e);
}
inline void clickAt(QWidget *w,QPoint at){mouse(w,QEvent::MouseButtonPress,at,Qt::LeftButton,Qt::LeftButton);mouse(w,QEvent::MouseButtonRelease,at,Qt::LeftButton,Qt::NoButton);}
// Drags row `from` to just before (or after) row `to`, in steps like a hand.
inline void drag(QListWidget *list,int from,int to,bool after,bool escape=false){
    const auto start=list->visualItemRect(list->item(from)).center(),box=list->visualItemRect(list->item(to)).center();
    const auto r=list->visualItemRect(list->item(to));const bool across=list->flow()==QListView::LeftToRight;
    const QPoint end=across?QPoint(after?r.right()-3:r.left()+3,box.y()):QPoint(box.x(),after?r.bottom()-3:r.top()+3);
    auto *v=list->viewport();mouse(v,QEvent::MouseButtonPress,start,Qt::LeftButton,Qt::LeftButton);
    for(int i=1;i<=10;++i)mouse(v,QEvent::MouseMove,start+(end-start)*i/10,Qt::NoButton,Qt::LeftButton);
    if(escape){
        // Losing the focus for a moment must not hand Escape to the window,
        // which would offer to close.
        QFocusEvent away(QEvent::FocusOut,Qt::ActiveWindowFocusReason);QApplication::sendEvent(list,&away);key(list,Qt::Key_Escape);
    }
    mouse(v,QEvent::MouseButtonRelease,end,Qt::LeftButton,Qt::NoButton);QApplication::processEvents();
}
inline QStringList names(QListWidget *l){QStringList n;for(int i=0;i<l->count();++i)n+=l->item(i)->data(Qt::UserRole).toString();return n;}
inline QList<qint64> pictures(QListWidget *l){QList<qint64> n;for(int i=0;i<l->count();++i)n+=qvariant_cast<QPixmap>(l->item(i)->data(Qt::DecorationRole)).cacheKey();return n;}
// Text that does not fit its control, and controls that overlap.
inline QString layoutFault(QWidget *root){
    QVector<QWidget*> shown;
    for(auto *w:root->findChildren<QWidget*>()){
        if(!w->isVisibleTo(root)||w->visibleRegion().isEmpty())continue;
        const auto text=[&]{if(auto *b=qobject_cast<QAbstractButton*>(w))return b->text();if(auto *l=qobject_cast<QLabel*>(w))return l->text();if(auto *s=qobject_cast<QSpinBox*>(w))return s->text();if(auto *c=qobject_cast<QComboBox*>(w))return c->currentText();return QString();}();
        if(text.isEmpty()||w->objectName()=="productionPreview"||w->objectName()=="qt_spinbox_lineedit")continue;
        shown+=w;
        if(w->visibleRegion().boundingRect().width()<w->width()-1)return QString("\"%1\" is cut off at the side").arg(text);
        if(w->height()<w->minimumSizeHint().height()-1)return QString("\"%1\" is %2 high, needs %3").arg(text).arg(w->height()).arg(w->minimumSizeHint().height());
        int needs=w->fontMetrics().horizontalAdvance(text),room=w->width();
        if(auto *s=qobject_cast<QSpinBox*>(w)){
            for(int v:{s->minimum(),s->maximum()})needs=std::max(needs,s->fontMetrics().horizontalAdvance(s->prefix()+QString::number(v)+s->suffix()));
            room=s->findChild<QLineEdit*>()->contentsRect().width()-3;
        }else if(!qobject_cast<QToolButton*>(w))needs=w->minimumSizeHint().width();
        if(needs>room)return QString("\"%1\" needs %2 pixels, has %3").arg(text).arg(needs).arg(room);
    }
    for(int i=0;i<shown.size();++i)for(int j=0;j<i;++j){
        auto *a=shown[i],*b=shown[j];if(a->isAncestorOf(b)||b->isAncestorOf(a))continue;
        const QRect x(a->mapTo(root,QPoint()),a->size()),y(b->mapTo(root,QPoint()),b->size());
        if((a->visibleRegion().translated(x.topLeft())&b->visibleRegion().translated(y.topLeft())).boundingRect().width()>1)return QString("controls overlap: %1 and %2").arg(a->objectName()+a->metaObject()->className(),b->objectName()+b->metaObject()->className());
    }
    return {};
}
}

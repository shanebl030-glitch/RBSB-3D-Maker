#include "lesson_guide.h"
#include "practice.h"
#include <QtWidgets>

class LessonChecks {
    LessonGuide &g;QDir folder;QString problem;
    bool check(bool ok,const QString &what){if(!ok&&problem.isEmpty())problem=QString("%1/%2: %3").arg(g.lesson.id,g.now().id,what);return ok;}
    void wait(int ms){QElapsedTimer t;t.start();while(t.elapsed()<ms)QApplication::processEvents(QEventLoop::AllEvents,5);}
    bool until(const std::function<bool()> &ready,int ms){QElapsedTimer t;t.start();while(!ready()){if(t.elapsed()>ms)return false;QApplication::processEvents(QEventLoop::AllEvents,5);}return true;}
    static QByteArray content(const Lesson &l,const LessonState &s){return l.studio?productionState(s.production):nativeProjectState(s.art);}
    QByteArray shown()const{return content(g.lesson,g.surface.state());}
    bool clear(const QString &when){ // the card shows all of itself, and nothing of the control is under it
        const auto card=g.card->geometry(),window=g.surface.window->rect();
        if(!g.place.isEmpty()&&!check(!card.intersects(g.place),QString("the card covers the control, %1: card %2,%3 %4x%5, control %6,%7 %8x%9").arg(when).arg(card.x()).arg(card.y()).arg(card.width()).arg(card.height()).arg(g.place.x()).arg(g.place.y()).arg(g.place.width()).arg(g.place.height())))return false;
        if(!check(window.contains(card),QString("the card does not fit, %1: %2x%3 in %4x%5").arg(when).arg(card.width()).arg(card.height()).arg(window.width()).arg(window.height())))return false;
        for(auto *l:g.card->findChildren<QLabel*>())if(l->isVisible()&&!l->text().isEmpty()&&!check(l->height()>=(l->wordWrap()?l->heightForWidth(l->width()):l->sizeHint().height())-1,"words cut off in the card, "+when+": "+l->text()))return false;
        for(auto *b:g.card->findChildren<QPushButton*>())if(b->isVisible()&&!b->menu()&&!check(b->width()>=b->fontMetrics().horizontalAdvance(QString(b->text()).remove('&'))+8,"a button is too narrow in the card, "+when+": "+b->text()))return false;
        return true;
    }
public:
    LessonChecks(LessonGuide &guide,const QString &f):g(guide),folder(f){}
    bool steps(){
        const auto &l=g.lesson;const int count=int(l.steps.size());int undone=0;
        for(int i=0;i<count&&problem.isEmpty();++i){
            const auto at=content(l,lessonStart(l,i,g.plain));
            g.enter(i,true);wait(120);
            const bool free=g.now().rule=="always";
            if(!check(shown()==at,"the example is not what this step begins with")||!check(g.done==free&&g.card->next->isEnabled()==free,"Next is on before anything was done")||
               !check(g.target&&g.outline->isVisible()&&g.place.width()>5,"no control is marked")||!clear("at the start"))break;
            check(g.card->back->isEnabled()==(i>0),"Back");check(g.card->next->text().remove('&')==(i+1==count?"Finish":"Next"),"the name of the button");
            check(!g.recorded,"completed before the last step is done");
            if(i>0){g.card->back->click();wait(60);check(g.step==i-1&&shown()==content(l,lessonStart(l,i-1,g.plain)),"Back does not show how the step before began");g.enter(i,true);wait(60);}
            if(!free){
                g.card->doIt->click();check(g.working&&!g.card->next->isEnabled(),"it does not say first what it is doing");
                if(!check(until([&]{return !g.working&&g.done;},60000),"Do it for me does not finish the step")||!check(g.assisted&&g.card->next->isEnabled(),"Next stays off after Do it for me"))break;
                g.surface.act("stop");wait(60);
                const auto after=content(l,lessonStart(l,i+1,g.plain));check(shown()==after,"Do it for me does not end where the next step begins");
                // Undo and Redo themselves are taken back by the other one.
                const bool redo=g.now().rule=="undoneNow";const QString away=redo?"redo":"undo",again=redo?"undo":"redo";
                if(after!=at){
                    // Next in the same moment as Undo, before the guide has looked again.
                    ++undone;g.surface.act(away);check(shown()==at,"Undo does not go back to how the step began");
                    g.card->next->click();check(g.step==i&&!g.finished,"Next accepts a result that was just undone");
                    check(until([&]{return !g.done&&!g.card->next->isEnabled();},5000),"Next stays on after Undo");
                    g.surface.act(again);check(shown()==after,"Redo does not bring it back");check(until([&]{return g.done&&g.card->next->isEnabled();},5000),"Next stays off after Redo");
                }
            }
            clear("when done");
            // Leave and Continue: what is reported is where it goes on.
            if(i+1<count){g.card->next->click();wait(60);check(g.step==i+1&&!g.done==(g.now().rule!="always"),"Next");}
        }
        if(problem.isEmpty()){
            check(g.recorded,"completion is told when the last result is right");
            g.card->next->click();wait(100);check(g.card->title->text().contains("Tutorial completed")&&g.card->explore->isVisible(),"no confirmation");check(g.finished&&!g.outline->isVisible()&&g.card->close->isVisible(),"no end");clear("at the end");if(!folder.path().isEmpty())g.surface.window->grab().save(folder.filePath(l.id+"-finish.png"));
            check(g.card->next->isVisible()==(l.id!=lessons().last().id),"Next lesson");
            for(auto *a:g.card->menu->actions())if(a->objectName()=="lessonRestart")a->trigger();wait(60);check(g.step==0&&!g.assisted&&shown()==content(l,lessonStart(l,0,g.plain)),"Restart");
        }
        if(problem.isEmpty())qInfo().noquote()<<"Lesson steps passed:"<<l.id<<count<<"steps;"<<undone<<"undone and redone, Back, Do it for me, Restart and the end.";
        return problem.isEmpty();
    }
    bool places(){
        const auto &l=g.lesson;auto *w=g.surface.window;int looked=0;QVector<QSize> sizes{w->minimumSize(),{1280,820},{1600,960}};
        const auto screen=w->screen()->availableGeometry().size();
        for(const auto &size:sizes){
            if(size!=sizes.first()&&(size.width()>screen.width()||size.height()>screen.height()))continue;
            w->resize(size);wait(250);const auto name=QString("%1x%2").arg(size.width()).arg(size.height());
            for(int i=0;i<l.steps.size()&&problem.isEmpty();++i){
                g.enter(i,true);wait(80);const auto &step=g.now();
                if(!check(g.target,"no control is marked at "+name)||!clear("at "+name))break;
                if(!folder.path().isEmpty()&&size!=sizes.last())w->grab().save(folder.filePath(QString("%1-%2-%3.png").arg(l.id,step.id,name)));
                // Every control that the step can point at, with the longest text.
                g.tick.stop();QString longest=step.done+" Choose Next when you are ready.";for(const auto &h:step.hints)if(h.text.size()>longest.size())longest=h.text;
                QSet<QString> seen,wanted;
                for(int pass=0;pass<2;++pass)for(const auto &t:step.targets){
                    const auto id=t.contains('?')?t.section('?',1):t;const auto at=g.surface.find(id);
                    // All but the ways to open a page or a section must be there.
                    if(!id.startsWith("tool")&&!id.startsWith("page:")&&!id.startsWith("section"))wanted.insert(id);
                    if(t.contains('?')&&(id.startsWith("layer:")||id.startsWith("key:")||id.startsWith("lastkey:")||id.startsWith("ruler:")||id.startsWith("scene:")))check(at.first,"no such control: "+id);
                    if(!at.first||!at.first->isVisible())continue;
                    for(QWidget *p=at.first->parentWidget();p&&p!=w;p=p->parentWidget())if(auto *a=qobject_cast<QScrollArea*>(p))if(a->widget()&&a->widget()->isAncestorOf(at.first))a->ensureWidgetVisible(at.first,10,10);
                    const auto r=g.inWindow(at.first,at.second);if(r.width()<6||r.height()<6)continue;
                    g.place=r;g.card->status->setText(longest);g.placed=false;g.position(true);++looked;if(!clear("at "+name+", "+id))break;
                    seen.insert(id);
                    // Opens the page that holds the real control.
                    if(!pass)if(auto *b=qobject_cast<QAbstractButton*>(at.first))if(id.startsWith("tool")||id.startsWith("page:")||((id.startsWith("section")||id=="keyframesToggle")&&!b->isChecked())){b->click();wait(60);}
                }
                for(const auto &id:wanted)check(seen.contains(id),"the control "+id+" cannot be reached at "+name);
                g.tick.start(100);
            }
        }
        if(problem.isEmpty())qInfo().noquote()<<"Lesson places passed:"<<l.id<<looked<<"controls, scale"<<w->devicePixelRatioF();
        return problem.isEmpty();
    }
    bool run(const QString &part){
        if(!folder.path().isEmpty())QDir().mkpath(folder.path());
        const bool ok=part=="steps"?steps():part=="places"&&places();
        if(!ok)qCritical().noquote()<<"Lesson check failed:"<<(problem.isEmpty()?"unknown part "+part:problem);
        return ok;
    }
};
bool checkLesson(LessonGuide &guide,const QString &part,const QString &folder){return LessonChecks(guide,folder).run(part);}

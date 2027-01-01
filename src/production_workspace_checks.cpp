#include "production_recovery_checks.h"
#include "production_check_tools.h"

using namespace StudioChecks;
// Qt's own test library uses this to deliver keyboard shortcuts.
extern Q_GUI_EXPORT bool qt_sendShortcutOverrideEvent(QObject *o,ulong timestamp,int k,Qt::KeyboardModifiers mods,const QString &text,bool autorep,ushort count);

namespace {
void key(QWidget *w,int k,Qt::KeyboardModifiers mods=Qt::NoModifier,const QString &text={}){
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
void mouse(QWidget *w,QEvent::Type type,QPoint at,Qt::MouseButton button,Qt::MouseButtons buttons){
    QMouseEvent e(type,at,w->mapToGlobal(at),button,buttons,Qt::NoModifier);QApplication::sendEvent(w,&e);
}
void clickAt(QWidget *w,QPoint at){mouse(w,QEvent::MouseButtonPress,at,Qt::LeftButton,Qt::LeftButton);mouse(w,QEvent::MouseButtonRelease,at,Qt::LeftButton,Qt::NoButton);}
// Drags row `from` to just before (or after) row `to`, in steps like a hand.
void drag(QListWidget *list,int from,int to,bool after,bool escape=false){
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
QStringList names(QListWidget *l){QStringList n;for(int i=0;i<l->count();++i)n+=l->item(i)->data(Qt::UserRole).toString();return n;}
QList<qint64> pictures(QListWidget *l){QList<qint64> n;for(int i=0;i<l->count();++i)n+=qvariant_cast<QPixmap>(l->item(i)->data(Qt::DecorationRole)).cacheKey();return n;}
// Text that does not fit its control, and controls that overlap.
QString layoutFault(QWidget *root){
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

bool checkStudioWorkspace(const ProductionRecoveryHooks &hooks,const QString &folder){
    problem.clear();if(!QDir().mkpath(folder))return false;
    qApp->setAttribute(Qt::AA_DontUseNativeDialogs,true);
    const auto at=[&](const QString &n){return QDir(folder).absoluteFilePath(n);};
    const auto done=[](const char *what){if(problem.isEmpty())qInfo()<<"Studio workspace passed:"<<what;return problem.isEmpty();};
    // Scenes of 2, 2 and 1 seconds at 10 frames per second. One and two overlap
    // by half a second, so they start at frames 0, 15 and 35.
    const auto file3=at("workspace.rbsbshow"),file8=at("workspace-8.rbsbshow");QString error;
    NativeProject art;setProductionText(art,"RBSB");auto p=newProduction(art);p.fps=10;const auto layer=p.scenes[0].layers[0];
    const auto scene=[&](const QString &name,int ms,int layers){
        auto s=newProductionScene(art,name);s.durationMs=ms;
        for(int i=0;i<layers;++i){auto l=layer;l.name=QString("%1 layer %2").arg(name).arg(i+1);setProductionText(l.art,l.name);l.transform.y=60-i*40;l.transform.width=l.transform.height=50;s.layers.append(l);}
        return s;
    };
    p.scenes={scene("One",2000,3),scene("Two",2000,2),scene("Three",1000,1)};
    p.scenes[0].transition=SceneTransition::Crossfade;p.scenes[0].transitionMs=500;
    if(!saveProduction(file3,p,error)){qCritical()<<error;return false;}
    p.scenes.clear();for(int i=0;i<8;++i){p.scenes+=scene(QString("A long scene name %1").arg(i+1),1000+i*500,i==0?12:2);p.scenes.last().transition=SceneTransition::FadeThroughBlack;p.scenes.last().transitionMs=500;}
    if(!saveProduction(file8,p,error)){qCritical()<<error;return false;}
    answers(hooks.openStudio,{[&](QDialog *d){
        copyTimer(d)->stop();
        auto *scenes=d->findChild<QListWidget*>("productionScenes"),*layers=d->findChild<QListWidget*>("productionLayers");
        auto *scrub=d->findChild<QSlider*>("productionScrub");auto *undo=d->findChild<QPushButton*>("productionUndo"),*redo=d->findChild<QPushButton*>("productionRedo");
        auto *name=d->findChild<QLineEdit*>("layerName"),*sceneName=d->findChild<QLineEdit*>("sceneName");auto *fps=d->findChild<QSpinBox*>("productionFps"),*length=d->findChild<QSpinBox*>("sceneDuration");
        if(!check(scenes&&layers&&scrub&&undo&&redo&&name&&sceneName&&fps&&length,"controls of the workspace"))return false;
        const auto open=[&](const QString &f){QVector<Step> s;if(d->windowTitle().endsWith("*"))s+=answer(QMessageBox::Discard);s+=file(f);return answers([&]{press(d,"productionOpen");},s);};
        const auto steps=[&]{int n=0;while(undo->isEnabled()){undo->click();++n;}for(int i=0;i<n;++i)redo->click();return n;};
        // Every function is a visible button or is in the menu of one.
        for(const char *n:{"productionSave","productionUndo","productionRedo","exportProduction","productionRestart","productionPlay","addScene"}){
            auto *b=d->findChild<QPushButton*>(n);if(!check(b&&b->isVisible(),QString("no visible button ")+n))return false;
        }
        const QVector<QPair<const char*,QStringList>> menus{
            {"productionFileMenu",{"productionNew","productionOpen","productionSaveMenu","productionSaveAs","productionRecovery"}},
            {"productionAddMenu",{"addText","addSvg","addArtwork","addDesignerArtwork"}},
            {"productionLayerMenu",{"renameLayer","copyLayer","deleteLayer","layerUp","layerDown","layerVisible","layerLocked","saveLayerArtwork"}},
            {"productionSceneMenu",{"renameScene","copyScene","deleteScene","sceneUp","sceneDown"}},
            {"productionMoreMenu",{"productionPlaybackReport"}}};
        for(const auto &[button,actions]:menus){
            auto *b=d->findChild<QPushButton*>(button);if(!check(b&&b->isVisible()&&b->menu(),QString("no menu ")+button))return false;
            for(const auto &a:actions)if(!check(b->menu()->actions().contains(d->findChild<QAction*>(a)),"not in its menu: "+a))return false;
        }
        for(const char *n:{"Layer","Scene","Camera","Effects","Production"}){
            auto *b=d->findChild<QToolButton*>(QString("section")+n);if(!check(b&&b->isVisible(),QString("no section ")+n))return false;
            auto *body=d->findChild<QWidget*>(QString("section%1Body").arg(n));const bool was=b->isChecked();
            b->click();if(!check(body&&body->isVisibleTo(d)!=was,QString("section does not fold: ")+n))return false;
            b->click();
        }
        for(const char *n:{"layerMotion","layerTimeline","layerText","layerFont","layerColour","sceneMotion","sceneTimeline"})if(!check(d->findChild<QPushButton*>(n),QString("no button ")+n))return false;
        if(!done("every function is reachable"))return false;

        // Layers with the mouse.
        if(!open(file3))return false;
        if(!check(scenes->count()==3&&layers->count()==3&&names(layers)==QStringList({"One layer 1","One layer 2","One layer 3"}),"opened lists: "+names(layers).join(", ")))return false;
        const auto icon=[&](int row,bool lock){const auto r=layers->visualItemRect(layers->item(row));return QPoint(lock?r.right()-12:r.left()+12,r.center().y());};
        auto *v=layers->viewport();auto *visible=d->findChild<QAction*>("layerVisible"),*locked=d->findChild<QAction*>("layerLocked");
        clickAt(v,icon(1,false));if(!check(layers->currentRow()==0&&visible->isChecked()&&steps()==1,"the eye of another row changed the selection"))return false;
        layers->setCurrentRow(1);if(!check(!visible->isChecked(),"the eye did not hide the layer"))return false;
        clickAt(v,icon(1,false));if(!check(visible->isChecked(),"the eye did not show the layer"))return false;
        clickAt(v,icon(1,true));if(!check(locked->isChecked()&&!name->isEnabled()&&!d->findChild<QAction*>("deleteLayer")->isEnabled(),"the padlock did not lock"))return false;
        drag(layers,1,0,false);if(!check(names(layers).value(1)=="One layer 2","a locked layer was moved"))return false;
        clickAt(v,icon(1,true));int before=steps();
        drag(layers,0,2,true);if(!check(names(layers)==QStringList({"One layer 2","One layer 3","One layer 1"})&&layers->currentRow()==2&&steps()==before+1,"drag a layer down: "+names(layers).join(", ")))return false;
        drag(layers,2,1,false);if(!check(names(layers)==QStringList({"One layer 2","One layer 1","One layer 3"})&&layers->currentRow()==1&&steps()==before+2,"drag a layer up: "+names(layers).join(", ")))return false;
        drag(layers,1,1,true);drag(layers,1,0,true);drag(layers,1,2,false);if(!check(steps()==before+2,"a drop in place added an Undo step"))return false;
        if(!answers([&]{drag(layers,1,0,false,true);},{}))return false;if(!check(names(layers).value(1)=="One layer 1"&&steps()==before+2,"Escape did not cancel a drag"))return false;
        undo->click();undo->click();if(!check(names(layers)==QStringList({"One layer 1","One layer 2","One layer 3"}),"undo of two drags"))return false;
        if(!done("eye, padlock and dragging layers"))return false;

        // The same with the keyboard, and only in the list that has the focus.
        if(!open(file3))return false;
        layers->setCurrentRow(0);key(layers,Qt::Key_Down,Qt::AltModifier);if(!check(names(layers).value(1)=="One layer 1"&&layers->currentRow()==1,"Alt+Down"))return false;
        key(layers,Qt::Key_Up,Qt::AltModifier);if(!check(names(layers).value(0)=="One layer 1","Alt+Up"))return false;
        key(layers,Qt::Key_D,Qt::ControlModifier);if(!check(layers->count()==4&&names(layers).value(1)=="One layer 1 copy","Ctrl+D on a layer"))return false;
        key(layers,Qt::Key_Delete);if(!check(layers->count()==3,"Delete on a layer"))return false;
        d->findChild<QToolButton*>("sectionLayer")->setChecked(false);
        key(layers,Qt::Key_F2);if(!check(name->isVisible()&&d->focusWidget()==name&&name->selectedText()==name->text(),"F2 on a layer"))return false;
        before=steps();name->deselect();name->setCursorPosition(0);key(name,Qt::Key_Delete);if(!check(layers->count()==3&&steps()==before,"Delete while typing a name removed a layer"))return false;
        name->setText("Renamed");key(name,Qt::Key_Return);if(!check(names(layers).contains("Renamed")&&d->isVisible(),"rename"))return false;
        scenes->setCurrentRow(0);key(scenes,Qt::Key_Right,Qt::AltModifier);if(!check(names(scenes)==QStringList({"Two","One","Three"})&&scenes->currentRow()==1,"Alt+Right"))return false;
        key(scenes,Qt::Key_Left,Qt::AltModifier);if(!check(names(scenes)==QStringList({"One","Two","Three"}),"Alt+Left"))return false;
        key(scenes,Qt::Key_D,Qt::ControlModifier);if(!check(scenes->count()==4&&layers->count()==3,"Ctrl+D on a scene"))return false;
        key(scenes,Qt::Key_Delete);if(!check(scenes->count()==3,"Delete on a scene"))return false;
        key(scenes,Qt::Key_F2);if(!check(d->focusWidget()==sceneName,"F2 on a scene"))return false;
        if(!open(file3))return false;
        drag(scenes,0,1,true);if(!check(names(scenes)==QStringList({"Two","One","Three"})&&scenes->currentRow()==1&&steps()==1,"drag a scene: "+names(scenes).join(", ")))return false;
        undo->click();if(!check(names(scenes)==QStringList({"One","Two","Three"})&&scenes->currentRow()==0,"undo of a moved scene keeps it selected"))return false;
        if(!done("keyboard shortcuts and dragging scenes"))return false;

        // Edits stay at the current moment.
        if(!open(file3))return false;
        if(!check(scrub->maximum()==44&&scrub->value()==0,QString("length: %1").arg(scrub->maximum())))return false;
        scrub->setValue(10);setX(d,5);if(!check(scrub->value()==10&&scenes->currentRow()==0,"an edit moved the position"))return false;
        undo->click();if(!check(scrub->value()==10,"Undo moved the position"))return false;
        layers->setCurrentRow(2);if(!check(scrub->value()==10,"selecting a layer moved the position"))return false;
        scenes->setCurrentRow(1);if(!check(scrub->value()==20,QString("second scene starts at %1").arg(scrub->value())))return false;
        scenes->setCurrentRow(2);if(!check(scrub->value()==35,QString("third scene starts at %1").arg(scrub->value())))return false;
        scrub->setValue(14);if(!check(scenes->currentRow()==0&&layers->count()==3,"slider before the transition"))return false;
        scrub->setValue(15);if(!check(scenes->currentRow()==1&&layers->count()==2&&sceneName->text()=="Two","slider in the transition"))return false;
        scrub->setValue(25);length->setValue(4000);if(!check(scrub->value()==25&&scenes->currentRow()==1,"a longer scene moved the position"))return false;
        scrub->setValue(50);length->setValue(1000);if(!check(scenes->currentRow()==1&&scrub->value()==24,QString("a shorter scene: %1").arg(scrub->value())))return false;
        fps->setValue(20);if(!check(scenes->currentRow()==1&&std::abs(scrub->value()-48)<=1,QString("another frame rate: %1").arg(scrub->value())))return false;
        // Playing shows other scenes but keeps the properties.
        if(!open(file3))return false;
        setX(d,3);wait(1200);scrub->setValue(12);press(d,"productionPlay");wait(900); // the first wait ends the Undo step
        if(!check(scrub->value()>=15&&scenes->currentRow()==0&&sceneName->text()=="One","playback changed the properties"))return false;
        setX(d,9);if(!check(scenes->currentRow()==0&&scrub->value()==0&&d->findChild<QPushButton*>("productionPlay")->text()=="Play","an edit during playback"))return false;
        undo->click();if(!check(d->findChild<QSpinBox*>("objectTransform0")->value()==3,"an edit during playback changed another scene"))return false;
        scrub->setValue(12);press(d,"productionPlay");wait(900);press(d,"productionPlay");
        if(!check(scrub->value()>=15&&scenes->currentRow()==1&&sceneName->text()=="Two","pausing did not select the scene shown"))return false;
        if(!done("the position stays and the selection follows"))return false;

        // While playing, the strip highlights the scene shown, not the one
        // selected before. Commands must act on what is highlighted.
        const auto playInto=[&]{scrub->setValue(12);press(d,"productionPlay");wait(900);return scrub->value()>=15&&scrub->value()<35&&scenes->currentRow()==0;};
        if(!open(file3)||!check(playInto(),"play into the second scene"))return false;
        key(scenes,Qt::Key_Delete);if(!check(names(scenes)==QStringList({"One","Three"}),"Delete while playing removed "+names(scenes).join(", ")))return false;
        undo->click();if(!check(playInto(),"play into the second scene again"))return false;
        clickAt(scenes->viewport(),scenes->visualItemRect(scenes->item(0)).center());
        if(!check(d->findChild<QPushButton*>("productionPlay")->text()=="Play"&&scrub->value()==0,"clicking the first scene while playing"))return false;
        // Playback that ends during a drag shows other layers.
        auto *loop=[&]{for(auto *b:d->findChildren<QCheckBox*>())if(b->text()=="Loop")return b;return static_cast<QCheckBox*>(nullptr);}();loop->setChecked(false);
        scrub->setValue(13);layers->setCurrentRow(0);press(d,"productionPlay");
        {
            const auto from=layers->visualItemRect(layers->item(0)).center(),to=layers->visualItemRect(layers->item(1)).center()+QPoint(0,8);
            mouse(v,QEvent::MouseButtonPress,from,Qt::LeftButton,Qt::LeftButton);mouse(v,QEvent::MouseMove,to,Qt::NoButton,Qt::LeftButton);
            if(!check(until([&]{return d->findChild<QPushButton*>("productionPlay")->text()=="Play";},15000)&&scenes->currentRow()==2,"playback did not end"))return false;
            scrub->setValue(20);mouse(v,QEvent::MouseButtonRelease,to,Qt::LeftButton,Qt::NoButton);
            if(!check(names(layers)==QStringList({"Two layer 1","Two layer 2"}),"a drag moved a layer of another scene"))return false;
        }
        loop->setChecked(true);
        if(!done("commands during playback"))return false;

        // Pictures: drawn when idle, again only for a changed scene, and not
        // while playing or saving.
        if(!open(file3))return false;
        const auto drawn=[&]{const auto k=pictures(scenes);return !k.contains(0);};
        if(!check(until(drawn,10000),"scene pictures were not drawn"))return false;
        wait(900);auto first=pictures(scenes);
        scenes->setCurrentRow(1);setX(d,40);if(!check(until([&]{return pictures(scenes)[1]!=first[1];},5000),"the changed scene has an old picture"))return false;
        wait(600);auto second=pictures(scenes);if(!check(second[0]==first[0]&&second[2]==first[2],"unchanged scenes were drawn again"))return false;
        undo->click();if(!check(until([&]{return pictures(scenes)[1]==first[1];},5000),"Undo did not reuse the earlier picture"))return false;
        setX(d,50);press(d,"productionPlay");wait(1200);if(!check(pictures(scenes)==first,"a picture was drawn during playback"))return false;
        press(d,"productionPlay");if(!check(until([&]{return pictures(scenes)[1]!=first[1];},5000),"no picture after playback"))return false;
        if(!done("scene pictures"))return false;

        // Eight scenes, twelve layers, both sizes: nothing cut off.
        if(!open(file8))return false;
        wait(250); // the preview draws first; the pictures begin after 400 ms
        if(!check(pictures(scenes).contains(0),"pictures were drawn too early to measure"))return false;
        const auto pause=longestPause([]{},[&]{return !drawn();});
        qInfo()<<"Studio workspace: longest pause while drawing 8 scene pictures"<<pause<<"ms";
        check(pause<(qEnvironmentVariable("RBSB_SPEED_ALLOWANCE","1").toDouble()>1?200:100),QString("drawing scene pictures paused the window for %1 ms").arg(pause));
        const auto show=[&](bool opened){for(const char *n:{"Layer","Scene","Camera","Effects","Production"})d->findChild<QToolButton*>(QString("section")+n)->setChecked(opened);};
        for(const QSize size:{QSize(1280,820),QSize(1040,660)}){
            d->resize(size);
            for(bool opened:{true,false}){
                show(opened);wait(500);auto *scroll=d->findChild<QScrollArea*>("productionProperties");
                for(int y=0;;y+=200){
                    scroll->verticalScrollBar()->setValue(y);wait(20);const auto fault=layoutFault(d);
                    if(!check(fault.isEmpty(),QString("%1 x %2: %3").arg(size.width()).arg(size.height()).arg(fault)))break;
                    if(y>=scroll->verticalScrollBar()->maximum())break;
                }
                scroll->verticalScrollBar()->setValue(0);wait(50);
                d->grab().save(at(QString("workspace-%1-%2.png").arg(size.width()).arg(opened?"open":"folded")));
            }
            if(!check(d->size()==size,QString("the window grew to %1 x %2").arg(d->width()).arg(d->height())))return false;
            const auto *pv=d->findChild<QLabel*>("productionPreview");qInfo()<<"Studio workspace: preview area at"<<size<<pv->size();
        }
        if(!problem.isEmpty())return false;
        scenes->setCurrentRow(7);wait(100);if(!check(scenes->viewport()->rect().contains(scenes->visualItemRect(scenes->item(7)).center()),"the last scene is out of view"))return false;
        scenes->setCurrentRow(0);d->resize(1280,820);show(false);d->findChild<QToolButton*>("sectionCamera")->click();
        wait(300);if(!open(file3))return false;
        d->findChild<QToolButton*>("sectionLayer")->click();until(drawn,10000);wait(500);d->grab().save(at("workspace.png"));
        close(d);return done("layout at both sizes");
    }});
    if(problem.isEmpty())answers(hooks.openStudio,{[&](QDialog *d){
        const auto open=[&](const char *n){return d->findChild<QToolButton*>(QString("section")+n)->isChecked();};
        check(open("Layer")&&open("Camera")&&!open("Scene")&&!open("Effects")&&!open("Production"),"open sections were not remembered");close(d);return problem.isEmpty();
    }});
    QFile::remove(file3);QFile::remove(file8);
    if(!report("Studio workspace"))return false;
    qInfo()<<"Studio workspace passed: remembered sections.";return true;
}

bool checkStudioPlaybackCommands(const ProductionRecoveryHooks &hooks,const QString &folder){
    problem.clear();if(!QDir().mkpath(folder))return false;
    qApp->setAttribute(Qt::AA_DontUseNativeDialogs,true);
    const auto at=[&](const QString &n){return QDir(folder).absoluteFilePath(n);};
    // At 10 frames per second One, Two and Three start at frames 0, 5 and 15
    // of 20, so at double speed the end is less than a second away.
    const auto full=at("commands.rbsbshow"),empty=at("commands-empty.rbsbshow"),svg=at("shape.svg"),artwork=at("added.rbsb3d"),saved=at("saved.rbsb3d");QString error;
    NativeProject art;setProductionText(art,"RBSB");auto p=newProduction(art);p.fps=10;const auto layer=p.scenes[0].layers[0];p.scenes.clear();
    for(const auto &[name,ms]:{QPair<QString,int>("One",1000),{"Two",1000},{"Three",500}}){
        auto s=newProductionScene(art,name);s.durationMs=ms;
        for(int i=1;i<=2;++i){auto l=layer;l.name=QString("%1 layer %2").arg(name).arg(i);setProductionText(l.art,l.name);s.layers.append(l);}
        p.scenes.append(s);
    }
    p.scenes[0].transition=SceneTransition::Crossfade;p.scenes[0].transitionMs=500;
    auto hollow=p;hollow.scenes[2].layers.clear();auto added=art;setProductionText(added,"Added");
    {QFile f(svg);if(!f.open(QIODevice::WriteOnly)||f.write("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 9 9'><path d='M0 0L9 0L9 9Z'/></svg>")<0)return false;}
    if(!writeNativeProject(artwork,added,error)){qCritical()<<error;return false;}
    answers(hooks.openStudio,{[&](QDialog *d){
        copyTimer(d)->stop();
        auto *scenes=d->findChild<QListWidget*>("productionScenes"),*layers=d->findChild<QListWidget*>("productionLayers");auto *scrub=d->findChild<QSlider*>("productionScrub");
        auto *undo=d->findChild<QPushButton*>("productionUndo"),*play=d->findChild<QPushButton*>("productionPlay");auto *name=d->findChild<QLineEdit*>("layerName");
        QCheckBox *loop=nullptr;for(auto *b:d->findChildren<QCheckBox*>())if(b->text()=="Loop")loop=b;
        for(auto *b:d->findChildren<QSpinBox*>())if(b->accessibleName()=="Playback speed")b->setValue(200);
        const auto open=[&](const QString &f,const Production &content){
            if(!saveProduction(f,content,error))return check(false,error);
            QVector<Step> s;if(d->windowTitle().endsWith("*"))s+=answer(QMessageBox::Discard);s+=file(f);return answers([&]{press(d,"productionOpen");},s);
        };
        // Plays into the second scene while the second layer of the first is selected.
        const auto begin=[&]{
            if(play->text()=="Pause")play->click();
            loop->setChecked(false);scenes->setCurrentRow(0);layers->setCurrentRow(1);scrub->setValue(4);play->click();
            return check(until([&]{return scrub->value()>=5;},5000)&&play->text()=="Pause"&&scenes->currentRow()==0,"play into the second scene");
        };
        const auto paused=[&](const QString &what){return check(play->text()=="Play"&&scenes->currentRow()==0&&layers->currentRow()==1&&scrub->value()<5,what+": not paused at the layer it is for");};
        const auto content=[&](const QString &f){Production q;if(!press(d,"productionSave")||!settled(d)||!loadProduction(f,q,error))check(false,"save "+error);return q;};
        struct Command { const char *name;Step accept;std::function<void(Production &,const Production &)> expect; };
        const auto one=[](Production &q)->NativeProject &{return q.scenes[0].layers[1].art;};
        // The Timeline window previews by itself while this waits.
        const Step timeline=[](QDialog *q){
            auto *opacity=q->findChild<QSpinBox*>("timelineKeyOpacity");if(q->objectName()!="timelineEditorDialog"||!opacity)return false;
            opacity->setValue(40);return press(q,"timelineApply");
        };
        const QVector<Command> commands{
            {"layerText",[](QDialog *q){auto *in=qobject_cast<QInputDialog*>(q);if(!in||in->textValue()!="One layer 2")return false;in->setTextValue("CHANGED");in->accept();return true;},
                [&](Production &q,const Production &){check(one(q).text=="CHANGED","the text of the layer was not changed");}},
            {"layerFont",[](QDialog *q){auto *in=qobject_cast<QFontDialog*>(q);if(!in)return false;auto f=in->currentFont();f.setStyleName({});f.setBold(!in->currentFont().bold());in->setCurrentFont(f);in->accept();return true;},
                [&](Production &q,const Production &before){check(one(q).font.bold()!=before.scenes[0].layers[1].art.font.bold(),"the font of the layer was not changed");}},
            {"layerColour",[](QDialog *q){auto *in=qobject_cast<QColorDialog*>(q);if(!in)return false;in->setCurrentColor(QColor("#c81e46"));in->accept();return true;},
                [&](Production &q,const Production &){check(one(q).look.front==QColor("#c81e46"),"the colour of the layer was not changed");}},
            {"layerMotion",[](QDialog *q){auto *in=qobject_cast<QInputDialog*>(q);if(!in)return false;in->setTextValue("Classic turntable");in->accept();return true;},
                [&](Production &q,const Production &){check(one(q).animation.mode==MotionMode::RotateY,"the motion of the layer was not changed");}},
            {"layerTimeline",timeline,[&](Production &q,const Production &){check(one(q).animation.mode==MotionMode::Timeline&&one(q).animation.tracks[0].keys[0].pose.opacity==40,"the timeline of the layer was not changed");}},
            {"sceneTimeline",timeline,[&](Production &q,const Production &before){auto &a=q.scenes[0].environment.animation;check(a.mode==MotionMode::Timeline&&a.tracks[0].keys[0].pose.opacity==40,"the timeline of the scene was not changed");a=before.scenes[0].environment.animation;}},
            {"addSvg",file(svg),[&](Production &q,const Production &before){check(q.scenes[0].layers.size()==3&&q.scenes[0].layers[2].art.geometry.design.customShape.valid(),"the SVG is not in the scene it was added to");q.scenes[0].layers.resize(before.scenes[0].layers.size());}},
            {"addArtwork",file(artwork),[&](Production &q,const Production &before){check(q.scenes[0].layers.size()==3&&q.scenes[0].layers[2].art.text=="Added","the artwork is not in the scene it was added to");q.scenes[0].layers.resize(before.scenes[0].layers.size());}},
            {"saveLayerArtwork",file(saved),nullptr}};
        for(const bool last:{true,false}){
            const auto &f=last?full:empty;const auto kind=QString(last?"":" (empty last scene)");
            for(const auto &c:commands)for(const bool accept:{true,false}){
                const auto what=c.name+QString(accept?" accepted":" cancelled")+kind;
                if(!open(f,last?p:hollow)||!begin())return false;
                QFile::remove(saved);const auto before=content(f);if(!begin())return false; // saving pauses
                // The window stays open until well after the playback would have ended.
                if(!answers([&]{press(d,c.name);},{[&](QDialog *q){paused(what);wait(1100);if(accept)return c.accept(q);q->reject();return true;}})||!check(play->text()=="Play"&&scenes->currentRow()==0&&scrub->value()<5,what+": another scene afterwards"))return false;
                if(!accept||!c.expect){
                    if(!check(!d->windowTitle().endsWith("*")&&!undo->isEnabled(),what+": changed the production")||!check(QFile::exists(saved)==(accept&&!c.expect),what+": file"))return false;
                    NativeProject out;if(accept&&!check(readNativeProject(saved,out,error)&&out.text=="One layer 2",what+": saved \""+out.text+"\""))return false;
                    continue;
                }
                auto after=content(f);c.expect(after,before);
                // Apart from that layer everything is as before, and one Undo restores it.
                one(after)=before.scenes[0].layers[1].art;if(!check(productionState(after)==productionState(before),what+": something else changed"))return false;
                undo->click();if(!check(productionState(content(f))==productionState(before)&&!undo->isEnabled(),what+": Undo"))return false;
            }
            qInfo()<<"Studio commands passed: every window during playback"<<kind;
        }
        // If the production does change behind a window, nothing is guessed.
        for(const auto &c:commands)if(c.expect){
            if(!open(full,p))return false;
            layers->setCurrentRow(1);setX(d,30);const auto title=QString(c.name);
            if(!answers([&]{press(d,c.name);},{[&](QDialog *q){undo->click();return c.accept(q);},answer(QMessageBox::Ok)}))return false;
            if(!check(productionState(content(full))==productionState(p),title+" used a changed production"))return false;
        }
        qInfo()<<"Studio commands passed: a production changed behind a window";

        // Typing in a field, and menus, while playing.
        if(!open(full,p)||!begin())return false;
        key(layers,Qt::Key_F2);if(!paused("F2")||!check(d->focusWidget()==name&&name->text()=="One layer 2","F2 during playback"))return false;
        name->setText("Renamed");wait(1100);if(!check(name->text()=="Renamed","the name was replaced while typing"))return false;
        key(name,Qt::Key_Return);if(!check(names(layers)==QStringList({"One layer 1","Renamed"}),"rename during playback"))return false;
        for(const char *field:{"layerName","sceneName","objectTransform0","sceneTransition"}){
            if(!begin())return false;
            auto *w=d->findChild<QWidget*>(field);if(!w->isActiveWindow())QApplication::setActiveWindow(d);
            check(until([&]{w->setFocus(Qt::MouseFocusReason);QApplication::processEvents();return QApplication::focusWidget()==w;},5000),QString("no focus for ")+field);
            if(!paused(field))return false;
        }
        name->setFocus();name->setText("Typed");if(!begin()||!check(d->focusWidget()==play&&names(layers).value(1)=="Typed","Play did not finish the name being typed"))return false;
        for(const char *button:{"productionLayerMenu","productionAddMenu"}){
            if(!begin())return false;
            auto *m=d->findChild<QPushButton*>(button)->menu();m->popup(d->mapToGlobal(QPoint(60,60)));const bool ok=paused(button);m->close();if(!ok)return false;
        }
        qInfo()<<"Studio commands passed: fields and menus";

        // Keys that move a scene act on the highlighted one, wherever the
        // selected one is.
        if(!open(full,p)||!begin())return false;
        key(scenes,Qt::Key_Left,Qt::AltModifier);if(!check(names(scenes)==QStringList({"Two","One","Three"})&&scenes->currentRow()==0,"Alt+Left during playback: "+names(scenes).join(", ")))return false;
        if(!open(full,p))return false;
        loop->setChecked(true);scenes->setCurrentRow(2);play->click();if(!check(until([&]{return scrub->value()<5;},5000)&&scenes->currentRow()==2,"playback did not return to the first scene"))return false;
        key(scenes,Qt::Key_Right,Qt::AltModifier);if(!check(names(scenes)==QStringList({"Two","One","Three"})&&scenes->currentRow()==1,"Alt+Right during playback: "+names(scenes).join(", ")))return false;
        if(!open(full,p))return false;
        qInfo()<<"Studio commands passed: moving the highlighted scene";close(d);return problem.isEmpty();
    }});
    for(const auto &f:{full,empty,svg,artwork,saved})QFile::remove(f);
    return report("Studio commands");
}

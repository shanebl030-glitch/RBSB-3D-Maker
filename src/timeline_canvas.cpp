#include "timeline_canvas.h"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPolygon>
#include <QScrollArea>
#include <QScrollBar>

namespace { constexpr int RightPad=30,EyeWidth=28; }

CurveView::CurveView(QWidget *parent):QWidget(parent){setMinimumHeight(64);setMaximumHeight(100);}
void CurveView::paintEvent(QPaintEvent *){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(),QColor("#111c28"));
    const QRectF plot=QRectF(rect()).adjusted(8,8,-8,-8);
    auto point=[&](double x,double y){return QPointF(plot.left()+x*plot.width(),plot.bottom()-std::clamp(y,-.2,1.3)*plot.height()/1.3);};
    p.setPen(QColor("#38495b"));p.drawLine(point(0,0),point(1,0));p.drawLine(point(0,1),point(1,1));p.drawLine(point(0,0),point(0,1));p.drawLine(point(1,0),point(1,1));
    p.setPen(QPen(QColor("#53dae4"),2));QPainterPath path;path.moveTo(point(0,0));
    for(int i=1;i<=100;++i)path.lineTo(point(i/100.,trackEasing(easing,i/100.,a,b)));
    p.drawPath(path);
}

TrackCanvas::TrackCanvas(const AnimationSettings &s,bool inPanel):settings(s),panel(inPanel),header(inPanel?24:32),row(inPanel?26:32),nameWidth(inPanel?190:205){
    setObjectName(panel?"keyframesCanvas":"timelineCanvas");setMouseTracking(true);
    if(panel){setFocusPolicy(Qt::StrongFocus);setMinimumWidth(500);setAccessibleName("Keyframes");}
    else{setMinimumWidth(650);setToolTip("Click ruler to scrub; drag a diamond to move a keyframe. Select a row to edit its track.");}
}
int TrackCanvas::trackWidth()const{return std::max(1,width()-nameWidth-RightPad);}
int TrackCanvas::xpos(double time)const{return nameWidth+qRound(time*trackWidth()/1000./span());}
double TrackCanvas::timeAt(int x)const{return std::clamp((x-nameWidth)*1000./trackWidth(),0.,1000.)*span();}
void TrackCanvas::refresh(int track,int key,double position){
    const bool marker=panel&&track==selectedTrack&&key==selectedKey;const double before=playhead;
    selectedTrack=track;selectedKey=key;playhead=position;setMinimumHeight(header+row*int(settings.tracks.size())+3);
    if(!marker){update();return;}
    // While a production plays only the marker moves. After other changes the
    // panel asks for a full update itself.
    if(before!=position)for(const double at:{before,position})if(at>=0)update(QRect(xpos(at)-3,0,7,height()));
}
void TrackCanvas::setScene(const Scene &s){scene=s;update();}
void TrackCanvas::showTrack(int track){
    auto *area=parentWidget()?qobject_cast<QScrollArea*>(parentWidget()->parentWidget()):nullptr;if(!area)return;
    auto *bar=area->verticalScrollBar();const int view=area->viewport()->height();
    bar->setValue(qBound(top(track)+row-view,bar->value(),top(track)-header));
}
void TrackCanvas::paintRuler(QPainter &p)const{
    const int y=rulerTop();p.fillRect(0,y,width(),header,QColor("#263645"));
    if(!panel){
        p.setPen(QColor("#c2d0db"));p.drawText(QRect(10,0,nameWidth-20,header),Qt::AlignVCenter,"TRACK");
        for(int i=0;i<=10;++i){
            int x=xpos(i*100);p.setPen(QColor("#435365"));p.drawLine(x,header-5,x,height());
            if(i%2==0){p.setPen(QColor("#a8bac9"));p.drawText(QRect(x-30,0,60,header-2),Qt::AlignCenter,QString::number(settings.durationMs*i/10000.,'f',1)+"s");}
        }
        return;
    }
    // Seconds of the scene, as close together as they can be read.
    const double seconds=scene.length/1000;double step=.1;for(const double s:{.1,.2,.5,1.,2.,5.,10.}){step=s;if(s/seconds*trackWidth()>=58)break;}
    p.setPen(QColor("#c2d0db"));p.drawText(QRect(10,y,nameWidth-20,header),Qt::AlignVCenter,"Seconds");
    const auto place=[&](double s){return nameWidth+qRound(s/seconds*trackWidth());};
    for(int i=0;i*step<=seconds+1e-6;++i){
        const int x=place(i*step);p.setPen(QColor("#435365"));p.drawLine(x,y+header-5,x,y+header);
        p.setPen(QColor("#a8bac9"));p.drawText(QRect(x-30,y,60,header-4),Qt::AlignCenter,QString::number(i*step,'f',step<1?1:0));
    }
}
void TrackCanvas::paintEvent(QPaintEvent *e){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.fillRect(rect(),QColor("#101924"));
    if(!panel)paintRuler(p);
    const double repeats=panel&&settings.loop?span():1;
    for(int i=0;i<settings.tracks.size();++i){
        const auto &t=settings.tracks[i];const int y=top(i);
        if(!e->rect().intersects(QRect(0,y,width(),row)))continue; // scrolled out of view
        p.fillRect(0,y,nameWidth,row,i==selectedTrack?QColor("#244b59"):QColor(i%2?"#1a2633":"#202e3c"));
        if(i==selectedTrack)p.fillRect(nameWidth,y,trackWidth(),row,QColor(49,122,143,40));
        p.setPen(t.enabled?QColor("#e2ecf5"):QColor("#7a8792"));const int mid=y+row/2;int left=10;
        if(panel){
            left=EyeWidth;p.save();p.translate(eyeAt(i));p.setPen(QPen(p.pen().color(),1.5));p.setBrush(Qt::NoBrush);
            QPainterPath eye;eye.moveTo(-8,0);eye.quadTo(0,-9,8,0);eye.quadTo(0,9,-8,0);p.drawPath(eye);
            if(t.enabled)p.drawEllipse(QPointF(0,0),2.4,2.4);else p.drawLine(QPointF(-6,6),QPointF(6,-6));
            p.restore();
        }
        p.drawText(QRect(left,y,nameWidth-left-6,row),Qt::AlignVCenter,fontMetrics().elidedText(name?name(t):QString(),Qt::ElideRight,nameWidth-left-8));
        p.setPen(QColor("#324354"));p.drawLine(0,y+row-1,width(),y+row-1);
        if(t.keys.isEmpty())continue;
        // In the panel a repeated animation is shown again, but paler: these are
        // the same keys.
        for(int n=int(std::ceil(repeats-1e-6))-1;n>=0;--n){
            const double first=t.keys.first().pose.time+n*1000,last=std::min(t.keys.last().pose.time+n*1000.,panel?1000*span():1e9);
            if(n)p.setOpacity(.4);
            if(last>=first){p.setPen(QPen(t.enabled?QColor("#387c90"):QColor("#525e68"),3));p.drawLine(xpos(first),mid,xpos(last),mid);}
            for(int k=0;k<t.keys.size();++k){
                const double time=t.keys[k].pose.time+n*1000.;if(panel&&time>1000*span()+1e-6)break;
                int x=xpos(time);bool active=i==selectedTrack&&k==selectedKey;
                p.setBrush(active?QColor("#ffcb70"):t.enabled?QColor("#52d4e1"):QColor("#71818c"));p.setPen(QPen(active?Qt::white:QColor("#172632"),1));
                QPolygon diamond;diamond<<QPoint(x,mid-7)<<QPoint(x+7,mid)<<QPoint(x,mid+7)<<QPoint(x-7,mid);p.drawPolygon(diamond);
            }
            p.setOpacity(1);
        }
    }
    if(panel&&scene.length>0){
        const auto at=[&](double ms){return nameWidth+qRound(ms/scene.length*trackWidth());};const int bottom=height();
        const auto shade=[&](double from,double to,const QString &text){
            const QRect r(at(from),0,at(to)-at(from),bottom);if(r.width()<1)return;p.fillRect(r,QColor(160,175,190,38));
            if(p.fontMetrics().horizontalAdvance(text)+8>r.width())return;
            p.setPen(QColor("#9fb0c0"));p.drawText(QRect(r.left(),rulerTop()+parentWidget()->height()-18,r.width()-4,16),Qt::AlignRight|Qt::AlignVCenter,text);
        };
        if(scene.tail<scene.end-1e-6)shade(scene.tail,scene.end,scene.tailText);
        if(scene.end<scene.length-1e-6)shade(scene.end,scene.length,"after the end of the scene");
        const double own=timelineLength(settings);p.setPen(QPen(QColor("#8fa3b5"),1,Qt::DashLine));
        if(own<scene.length-1e-6)for(double ms=own;ms<scene.length-1e-6;ms+=own){p.drawLine(at(ms),header,at(ms),bottom);if(!settings.loop)break;}
    }
    if(panel)paintRuler(p);
    if(playhead>=0){p.setPen(QPen(QColor("#ffb75e"),2));p.drawLine(xpos(playhead),0,xpos(playhead),height());}
    if(panel&&hasFocus()){p.setPen(QPen(palette().color(QPalette::Highlight),1));p.setBrush(Qt::NoBrush);p.drawRect(QRect(0,rulerTop(),width()-1,std::min(height(),parentWidget()->height())-1));}
}
void TrackCanvas::mousePressEvent(QMouseEvent *e){
    if(e->button()!=Qt::LeftButton||dragging())return;
    const int x=qRound(e->position().x()),y=qRound(e->position().y());start={x,y};moved=false;
    if(begin)begin();
    if(y>=rulerTop()&&y<rulerTop()+header){if(x>=nameWidth&&scrub){scrubbing=panel;scrub(timeAt(x));}return;}
    const int line=(y-header)/row;if(line<0||line>=settings.tracks.size())return;
    if(panel&&x<EyeWidth){if(toggleTrack)toggleTrack(line);return;}
    int key=-1,best=Reach+1;double shown=0;bool repeat=false;
    const int times=panel&&settings.loop?int(std::ceil(span()-1e-6)):1;
    // The first key lies on the edge of the names, and half of it beyond.
    if(x>=nameWidth-Reach)for(int n=0;n<times;++n)for(int k=0;k<settings.tracks[line].keys.size();++k){
        const double time=settings.tracks[line].keys[k].pose.time+n*1000.;if(panel&&time>1000*span()+1e-6)break;
        const int dist=std::abs(x-xpos(time));if(dist<best){key=k;best=dist;shown=time;repeat=n>0;}
    }
    if(select)select(line,key);
    if(key>=0){if(!repeat){dragTrack=line;dragKey=key;}if(scrub)scrub(shown);}
    else if(x>=nameWidth&&scrub)scrub(timeAt(x));
}
void TrackCanvas::mouseMoveEvent(QMouseEvent *e){
    if(!(e->buttons()&Qt::LeftButton))return;
    const int x=qRound(e->position().x());
    if(scrubbing){if(scrub)scrub(timeAt(x));return;}
    if(!dragging())return;
    // A click that trembles is not a drag.
    if(panel&&!moved&&std::abs(x-start.x())<4)return;
    moved=true;if(moveKey)moveKey(dragTrack,dragKey,timeAt(x));
}
void TrackCanvas::mouseReleaseEvent(QMouseEvent *){
    const bool drop=dragging()&&moved;cancelDrag();if(drop&&dropped)dropped();
}
void TrackCanvas::keyPressEvent(QKeyEvent *e){
    if(panel&&dragging()){if(e->key()==Qt::Key_Escape){cancelDrag();if(cancelled)cancelled();}return;} // nothing else during a drag
    if(!command||!command(e))QWidget::keyPressEvent(e);
}

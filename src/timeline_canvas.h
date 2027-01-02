#pragma once
#include "animation.h"
#include <QWidget>
#include <functional>

// Shows how the values move from one key to the next.
class CurveView final:public QWidget {
public:
    TrackEase easing=TrackEase::Linear;int a=25,b=75;
    explicit CurveView(QWidget *parent=nullptr);
protected:
    void paintEvent(QPaintEvent *)override;
};
// The tracks and keys of one animation, used by the Timeline window and by the
// Keyframes panel. It never changes the animation: the callbacks are asked to.
class TrackCanvas final:public QWidget {
public:
    // How the panel places an animation in its scene, in milliseconds. Without
    // a length the canvas shows just the animation, as the Timeline window does.
    struct Scene { double length=0,end=0,tail=0;QString tailText; };
    std::function<void(int track,int key)> select;
    // Times are 0-1000 of the animation, and can be beyond it in the panel.
    std::function<void(double time)> scrub;
    std::function<void(int track,int key,double time)> moveKey;
    std::function<void()> begin,dropped,cancelled; // of a drag
    std::function<void(int track)> toggleTrack;
    std::function<bool(QKeyEvent *)> command;      // other keys
    std::function<QString(const TimelineTrack &)> name;
    explicit TrackCanvas(const AnimationSettings &settings,bool panel=false);
    void refresh(int track,int key,double position);
    void setScene(const Scene &scene);
    bool dragging()const{return dragKey>=0;}
    void cancelDrag(){dragTrack=dragKey=-1;moved=scrubbing=false;}
    void showTrack(int track); // scrolls to it
    int headerHeight()const{return header;}
    int rowHeight()const{return row;}
    static constexpr int Reach=10; // a click this near a key, to either side, is on it
    QPoint keyAt(int track,double time)const{return {xpos(time),top(track)+row/2};}
    QPoint eyeAt(int track)const{return {14,top(track)+row/2};}
    QPoint rulerAt(double time)const{return {xpos(time),rulerTop()+header/2};}
protected:
    void paintEvent(QPaintEvent *)override;
    void mousePressEvent(QMouseEvent *)override;
    void mouseMoveEvent(QMouseEvent *)override;
    void mouseReleaseEvent(QMouseEvent *)override;
    void keyPressEvent(QKeyEvent *)override;
    void focusInEvent(QFocusEvent *)override{update();}
    void focusOutEvent(QFocusEvent *)override{update();}
private:
    const AnimationSettings &settings;const bool panel;const int header,row,nameWidth;
    Scene scene;int selectedTrack=0,selectedKey=-1,dragTrack=-1,dragKey=-1;double playhead=0;bool moved=false,scrubbing=false;QPoint start;
    double span()const{return scene.length>0?scene.length/timelineLength(settings):1.;} // in lengths of the animation
    int trackWidth()const;
    int xpos(double time)const;
    double timeAt(int x)const;
    int rulerTop()const{return panel?std::max(0,-pos().y()):0;} // stays in view while scrolling
    int top(int track)const{return header+track*row;}
    void paintRuler(QPainter &p)const;
};

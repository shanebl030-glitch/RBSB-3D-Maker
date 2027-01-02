#pragma once
#include "timeline_canvas.h"
#include <QWidget>
#include <optional>

class QAction;class QComboBox;class QDoubleSpinBox;class QFormLayout;class QLabel;class QMenu;class QPushButton;class QScrollArea;class QSpinBox;class QStackedWidget;class QToolButton;

// The keyframes of the selected layer, or of the scene, in Production Studio.
// It holds only what is selected in it. The Studio owns the production, and
// changes it through `edit` so that Undo, saving and recovery work as for any
// other property.
class KeyframePanel final:public QWidget {
public:
    struct View {
        AnimationSettings animation;
        QString id;           // another id is another layer or scene
        QString content;      // another one can have other words and letters
        QString title,scene,next; // next: the scene that comes in at the end
        bool present=false,locked=false,ofScene=false;
        int fps=30;           // of the production
        double length=0,tail=0; // milliseconds: the scene, and where the next comes in
        std::function<TimelineTargets()> targets; // slow: only when needed
    };
    struct Host {
        // Pauses, and shows the selected scene, before anything is done here.
        std::function<void()> ready;
        // Changes the animation as one Undo step. `control` groups quick changes.
        std::function<void(const std::function<void(AnimationSettings&)>&,const void *control)> edit;
        // What a drag would do, shown but not yet done. Null ends it.
        std::function<void(const AnimationSettings*)> draft;
        std::function<void(double ms)> place; // shows this moment of the scene
        std::function<double()> moment;       // the one shown
        // Before a window opens; the result tells whether its answer still fits.
        std::function<std::function<bool()>()> guard;
        std::function<void()> timeline,changed; // the Timeline window; the choice or selection here
        std::function<void(const QString&)> warn;
    };
    KeyframePanel(const Host &host,QWidget *keyForm,QWidget *parent=nullptr);
    bool ofScene()const;      // the scene is chosen, not the layer
    bool opened()const;
    void show(const View &view); // ends any drag
    // `blend` is the other scene that the preview shows at this moment, if any.
    void showMoment(double ms,bool visible,const QString &blend);
    bool keySelected()const{return opened()&&currentKey();}
    QString keyTitle()const;
    void fit(int windowHeight);
    // For lessons, which point at keys and begin from an example.
    int selectedTrack()const{return track;}
    int selectedKey()const{return currentKey()?key:-1;}
    void showLesson(bool open,bool ofScene,int track,int key);
    QWidget *keys()const;
    QRect keyArea(int track,int key)const; // track -1: the last one
    QRect momentArea(double time)const;
private:
    Host host;View view;AnimationSettings shown;std::optional<AnimationSettings> draft;
    int track=0,key=-1;double dragFrom=0;bool syncing=false;QString blending;QColor colour=Qt::white;
    TimelineTargets names;QString namesFor;
    QToolButton *toggle;QComboBox *target;QWidget *line,*body;QStackedWidget *pages;QLabel *message;QPushButton *start,*addTrack,*addKey,*removeKey,*more;
    QAction *insertMotion,*removeTrack,*trackOn,*length,*repeat,*savePreset;
    TrackCanvas *canvas;QScrollArea *scroll;
    QWidget *form;QFormLayout *rows;CurveView *curve;QComboBox *ease;QPushButton *colourButton;QLabel *shownAt;
    QDoubleSpinBox *time;QSpinBox *x,*y,*zoom,*rx,*ry,*rz,*opacity,*intensity,*perspective,*curveA,*curveB;
    const TimelineTrack *currentTrack()const;
    const TimelineKey *currentKey()const;
    bool editable()const{return view.present&&!view.locked;}
    bool keyed()const{return shown.mode==MotionMode::Timeline;}
    double frameStep()const;  // one frame of the production, in key times
    double moment(double time)const{return time*timelineLength(shown)/1000;}
    QString nameOf(const TimelineTrack &t);
    void refresh();
    void refreshKey();
    void choose(int track,int key);
    void edit(const std::function<void(AnimationSettings&)> &change,const void *control=nullptr);
    void changeKey(const std::function<void(TimelineKey&)> &change,const void *control);
    void moveKeyTo(int time,const void *control);
    void nudge(int frames);
    void begin();
    // For a window about the selected key: whether that key is still selected.
    std::function<bool()> guardKey();
    void addKeyHere();
    void deleteKey();
    void newTrack();
    void startKeys();
    void setLength();
    void insert();
    void openPreset();
    bool keyCommand(QKeyEvent *e);
};

#pragma once
#include "lessons.h"
#include <QElapsedTimer>
#include <QFrame>
#include <QPointer>
#include <QTimer>
#include <functional>
class QLabel;class QProgressBar;class QPushButton;class QMenu;class QDialog;

// The window that a lesson is about, as the guide sees it. The designer and
// the Studio each make one, and only in the practice window.
struct LessonSurface {
    QWidget *window=nullptr;
    std::function<LessonState()> state;
    // Shows `now`, with `before` as the one Undo step.
    std::function<void(const LessonState &before,const LessonState &now)> load;
    std::function<void(const QString &action)> act; // play, stop, undo, redo
    // A control by its object name, or something inside one such as "key:1".
    std::function<std::pair<QWidget*,QRect>(const QString &name)> find;
    std::function<void(const QString &topic)> help;
    QStringList busy; // better not covered, most important first
};

// The card that says what to do, and the line around the real control. Both
// are ordinary parts of that window; the line lets the mouse through.
class LessonCard final:public QFrame {
public:
    explicit LessonCard(QWidget *parent);
    std::function<void()> moved;
    QLabel *lesson,*count,*title,*text,*keys,*why,*status,*note;QProgressBar *bar;
    QPushButton *back,*doIt,*stay,*more,*next,*explore,*close;QMenu *menu;
    void compact(bool on);
protected:
    void mousePressEvent(QMouseEvent *)override;
    void mouseMoveEvent(QMouseEvent *)override;
    void mouseReleaseEvent(QMouseEvent *)override;
private:
    QPoint from;bool dragging=false;
};
class LessonOutline final:public QWidget {
public:
    explicit LessonOutline(QWidget *parent);
protected:
    void paintEvent(QPaintEvent *)override;
};

class LessonGuide final:public QObject {
public:
    LessonGuide(const Lesson &lesson,LessonSurface surface,int step,bool assisted,bool automatic);
    ~LessonGuide()override;
    std::function<void()> leave;                   // closes the practice window
    std::function<void(const QString &lesson)> go; // another lesson instead
    std::function<void()> centre;                  // the same, and shows the Learning Centre
private:
    friend class LessonChecks;
    const Lesson lesson;LessonSurface surface;NativeProject plain;
    LessonState start;LessonMemory seen;
    int step=0;bool assisted=false,done=false,finished=false,recorded=false,working=false,placed=false,focused=false;
    // Going on by itself: only when an action in this visit finished the step
    // (earned), and after a while without any input.
    bool automatic=true,acted=false,earned=false,helped=false,held=false;QElapsedTimer quiet,shown;
    QString refusal,hint,shownTarget;
    QPointer<LessonCard> card;QPointer<LessonOutline> outline;QPointer<QWidget> note,target,before;
    QRect place;QTimer tick;QSize lastWindow,lastCard;QByteArray reported;
    const LessonStep &now()const{return lesson.steps[step];}
    void enter(int step,bool rebuild);
    bool usable(const LessonState &s)const;
    void next();
    bool last()const{return step+1==lesson.steps.size();}
    void complete();     // told once, as soon as the last result is right
    bool satisfied();    // the result is right at this moment
    bool goesOn()const;  // this step will end by itself
    bool occupied()const; // but not now: something is held, open or elsewhere
    void hold();
    void back();
    void doIt();
    void restart();
    void finish();
    void update();
    void say();
    struct Spot { QWidget *widget=nullptr;QRect place;QString name; };
    Spot pick(const QStringList &targets,bool scroll)const;
    void mark();
    void position(bool again);
    void intoDialog();
    void toCard();
    void toTarget();
    void report();
    QRect inWindow(QWidget *w,QRect r)const; // the part that is on screen
    bool eventFilter(QObject *,QEvent *)override;
};
// Goes through a lesson in the practice window: every step from every side,
// and what is covered in windows of several sizes. `part` is "steps" or "places".
bool checkLesson(LessonGuide &guide,const QString &part,const QString &folder);

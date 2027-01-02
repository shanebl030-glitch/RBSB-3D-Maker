#pragma once
#include "production.h"
#include <QMap>
#include <QStringList>
#include <QVector>
#include <optional>

// What a lesson looks at: the designer's artwork, or the Studio's production
// and what is selected in it. Rules compare it with how the step began, so it
// does not matter how the learner got there.
struct LessonState {
    NativeProject art;
    Production production;
    int scene=0,layer=0,track=0,key=-1;
    bool panel=false,ofScene=false,playing=false;
    double moment=0;             // in the selected scene, in milliseconds
    int shownScene=0;            // the one that the preview shows
    int plays=0,undos=0,redos=0; // how often, since the window opened
    int timelines=0,sceneTimelines=0; // Timeline windows of a layer and of a scene that were opened and closed
    int copies=0,exports=0,stopped=0; // recovery copies made, exports finished and not finished
    enum class File { None,Unsaved,Saved } file=File::None; // None: as it was opened
    bool undoable=false,redoable=false,blending=false; // blending: two scenes play at this moment
    // Only for examples of the designer: what Undo can go back to, and
    // whether this is where one Undo led.
    QVector<NativeProject> earlier;bool undone=false;
    bool sameArt(const LessonState &o)const;
};
// What happened since a step began and cannot be seen in the state itself.
struct LessonMemory { bool undone=false,redone=false,played=false,first=false,second=false;
    void watch(const LessonState &start,const LessonState &now); };

struct LessonHint { QString when,text; };
struct LessonStep {
    QString id,title,text,keys,why,waiting,done,rule,help;
    QStringList targets,keyTargets; // the first one that is on screen is marked; F7 may go to another
    QVector<LessonHint> hints;
    bool slow=false; // typing, numbers, sliders and playback: wait longer before going on
};
struct Lesson {
    QString id,title,area,summary,help;int minutes=0;bool studio=false;
    QString own; // where the same is found in a project of one's own
    QVector<LessonStep> steps;
};
const QVector<Lesson> &lessons(); // from docs/lessons.json
const Lesson *findLesson(const QString &id);

using LessonRule=bool(*)(const LessonState &start,const LessonState &now,const LessonMemory &seen);
const QMap<QString,LessonRule> &lessonRules(); // completion and hints
// The built-in example as it is when `step` begins, always the same.
LessonState lessonStart(const Lesson &lesson,int step,const NativeProject &plain);

// Kept in the settings of the user's own window. The practice window only
// reports; see Practice::Session.
struct LessonProgress {
    int step=-1;             // where to continue, or -1
    bool assisted=false;     // so far
    bool finished=false,withHelp=false;
    static LessonProgress of(const QString &lesson);
    static void recordStep(const QString &lesson,int step,bool assisted);
    static void recordFinished(const QString &lesson,bool assisted);
    static bool offered();
    static void setOffered();
    static bool automatic(); // goes on by itself after a finished step
    static void setAutomatic(bool on);
};
// The lessons of one area ("" for all) that hold every word that is looked for.
QVector<const Lesson*> findLessons(const QString &words,const QString &area={});
QStringList lessonAreas(); // in the order of the lessons
int lessonTest();

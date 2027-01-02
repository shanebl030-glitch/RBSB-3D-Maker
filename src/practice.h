#pragma once
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>
#include <functional>
#include <memory>
#include <optional>
class QWidget;

// Lessons run in a second copy of this program, the practice window. It never
// learns about the user's own work, and everything it writes goes into one
// folder of its own, which is deleted afterwards. The program itself refuses
// everything else. That is not a sandbox made by the operating system.
namespace Practice {
// ---- Inside the practice window --------------------------------------------
bool active();
QString root();
// Checks that `folder` was made for this process, and moves settings, data,
// cache, temporary files and the home folder into it. Call before Qt starts.
bool enter(const QString &folder,QString &error);
// True in the practice window, after telling the learner that `what` is off.
bool refused(const QString &what);
void onRefused(std::function<void(const QString &text)> tell);
// A file in the practice folder that does not exist yet, for Save and Export.
QString workFile(const QString &suggested);
// Always true outside the practice window. Inside it, a path must really lie
// in the practice folder: no "..", and no link on the way.
bool mayWrite(const QString &path,QString &error);
bool mayRead(const QString &path,QString &error); // also files in the program
QString title(const QString &normal); // "Practice — lesson" in practice
void setTitle(const QString &lesson);

// ---- In the user's own window ----------------------------------------------
// The folder of one practice window, kept in use until it is destroyed, and
// then deleted. Only one can exist for each user.
class Folder {
public:
    static std::unique_ptr<Folder> create(QString &error);
    ~Folder();
    QString path()const{return where;}
private:
    Folder()=default;
    QString where;int only=-1,used=-1;
};
// Deletes what a crash left behind. Folders that are in use, belong to someone
// else or are not practice folders stay. Returns how many it deleted.
int cleanUp();

// What the practice window tells. Anything else it prints is ignored.
struct Message {
    enum Kind { Ready, Step, Finished, Next, Failed, Automatic, Centre } kind;
    QString lesson,text;int step=0;bool assisted=false,on=false;
};
constexpr int MaxLine=4096;
std::optional<Message> readMessage(const QByteArray &line,const QString &running);
void send(const Message &message);
int selfTest();

// The practice window as the user's own window sees it.
class Session final:public QObject {
    Q_OBJECT
public:
    explicit Session(QObject *parent=nullptr);
    ~Session()override;
    bool start(const QString &lesson,int step,bool assisted,bool light);
    void stop();
    bool running()const{return process!=nullptr;}
    QString lesson()const{return current;}
    QString problem()const{return error;} // of the last one
    qint64 processId()const{return process?process->processId():0;}
    QString folder()const{return place?place->path():QString();}
signals:
    void returned(); // the learner asked for the Learning Centre
    void changed(); // started, ready, ended, or progress
private:
    void read();
    void end(const QString &why);
    std::unique_ptr<Folder> place;
    QProcess *process=nullptr;
    QTimer limit;QByteArray pending;QString current,error,next;bool ready=false,light=false,centre=false;
};
}

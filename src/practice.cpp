#include "practice.h"
#include "lessons.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace Practice {
namespace {
constexpr char Marker[]="practice.json",InUse[]="in-use";
constexpr char Format[]="RBSB practice folder";
QString own,lessonTitle;
int inUse=-1;
std::function<void(const QString&)> teller;

QString base(){
    const auto cache=QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation);
    return cache.isEmpty()?QString():QDir(cache).filePath("rbsb-3d-maker/practice");
}
bool mine(const QString &path,bool folder){
    struct stat s{};
    return ::lstat(QFile::encodeName(path).constData(),&s)==0&&s.st_uid==::geteuid()&&(folder?S_ISDIR(s.st_mode):S_ISREG(s.st_mode));
}
bool canonical(const QString &path){return !path.isEmpty()&&QDir::isAbsolutePath(path)&&QFileInfo(path).canonicalFilePath()==path;}
int openLock(const QString &path,bool inherit){
    return ::open(QFile::encodeName(path).constData(),O_RDWR|O_CREAT|O_NOFOLLOW|(inherit?0:O_CLOEXEC),0600);
}
// A folder that this program made for a practice window of this user. Returns
// the process that made it, or 0.
qint64 maker(const QString &folder){
    const QFileInfo info(folder);static const QRegularExpression name("^session-[A-Za-z0-9]{6}$");
    const auto marker=QDir(folder).filePath(Marker);
    if(!name.match(info.fileName()).hasMatch()||!canonical(folder)||!mine(folder,true)||!mine(marker,false)||!mine(QDir(folder).filePath(InUse),false))return 0;
    if(info.permissions()&(QFileDevice::WriteGroup|QFileDevice::WriteOther))return 0;
    QFile f(marker);if(!f.open(QIODevice::ReadOnly))return 0;
    const auto o=QJsonDocument::fromJson(f.read(4096)).object();
    if(o.value("format").toString()!=Format||o.value("folder").toString()!=info.fileName())return 0;
    return qMax<qint64>(0,qint64(o.value("process").toDouble()));
}
bool inside(const QString &path,QString &error){
    const auto no=[&]{error="This is switched off in the practice window. Your own files are not touched.";return false;};
    if(own.isEmpty()||path.isEmpty())return no();
    const auto full=QFileInfo(path).absoluteFilePath(); // not resolved yet
    if(path.split('/').contains(".."))return no();
    if(QDir::cleanPath(full)!=full||!full.startsWith(own+'/'))return no();
    // Every part that exists must be a plain file or folder of the practice.
    auto at=own;
    for(const auto &part:full.mid(own.size()+1).split('/')){
        at+='/'+part;struct stat s{};
        if(::lstat(QFile::encodeName(at).constData(),&s)!=0)break; // not there yet
        if(S_ISLNK(s.st_mode)||(S_ISREG(s.st_mode)&&s.st_nlink>1)||(!S_ISREG(s.st_mode)&&!S_ISDIR(s.st_mode)))return no();
    }
    return canonical(own)||no();
}
}

bool active(){return !own.isEmpty();}
QString root(){return own;}
bool enter(const QString &folder,QString &error){
    const auto fail=[&](const QString &why){error=why;return false;};
    const auto made=maker(folder);
    if(!made)return fail("This is not a practice folder.");
    // The folder is for a child of the process that made it, and for no other.
    if(made!=::getppid())return fail("This practice folder belongs to another window.");
    inUse=openLock(QDir(folder).filePath(InUse),true); // helpers keep it in use too
    if(inUse<0||::flock(inUse,LOCK_SH|LOCK_NB)!=0)return fail("This practice folder is not available.");
    // No practice window without the window that opened it, however it ends.
    ::prctl(PR_SET_PDEATHSIG,SIGKILL);
    if(made!=::getppid())return fail("The main window has closed.");
    ::setpgid(0,0); // helpers end together with it
    // The X11 key normally lies in the real home folder.
    if(qEnvironmentVariableIsEmpty("XAUTHORITY")){const auto key=QDir::home().filePath(".Xauthority");if(QFileInfo(key).isFile())qputenv("XAUTHORITY",QFile::encodeName(key));}
    const struct{const char *name,*part;} places[]={{"HOME","home"},{"XDG_CONFIG_HOME","config"},{"XDG_DATA_HOME","data"},{"XDG_STATE_HOME","state"},
        {"XDG_CACHE_HOME","cache"},{"MESA_SHADER_CACHE_DIR","cache"},{"__GL_SHADER_DISK_CACHE_PATH","cache"},{"BLENDER_USER_RESOURCES","blender"},
        {"TMPDIR","temporary"},{"TMP","temporary"},{"TEMP","temporary"}};
    for(const auto &p:places){
        const auto path=QDir(folder).filePath(p.part);
        if(!QDir().mkpath(path))return fail("The practice folder could not be prepared.");
        qputenv(p.name,QFile::encodeName(path));
    }
    const auto work=QDir(folder).filePath("work");
    if(!QDir().mkpath(work)||!QDir::setCurrent(work))return fail("The practice folder could not be prepared.");
    own=folder;return true;
}
bool refused(const QString &what){
    if(!active())return false;
    const auto text=what+" is switched off in the practice window. Your own work is safe in the main window.";
    qInfo().noquote()<<"Practice:"<<text;
    if(teller)teller(text);
    return true;
}
void onRefused(std::function<void(const QString &)> tell){teller=std::move(tell);}
QString workFile(const QString &suggested){
    const QFileInfo name(QFileInfo(suggested).fileName());const auto stem=name.completeBaseName().isEmpty()?QString("Practice"):name.completeBaseName();
    const auto end=name.suffix().isEmpty()?QString():"."+name.suffix();auto path=QDir(own+"/work").filePath(stem+end);
    for(int i=2;QFileInfo::exists(path)||QFileInfo(path).isSymLink();++i)path=QDir(own+"/work").filePath(QString("%1 %2%3").arg(stem).arg(i).arg(end));
    return path;
}
bool mayWrite(const QString &path,QString &error){return !active()||inside(path,error);}
bool mayRead(const QString &path,QString &error){return !active()||path.startsWith(":/")||inside(path,error);}
QString title(const QString &normal){return active()?"Practice — "+lessonTitle:normal;}
void setTitle(const QString &lesson){lessonTitle=lesson;}

std::unique_ptr<Folder> Folder::create(QString &error){
    const auto fail=[&](const QString &why)->std::unique_ptr<Folder>{error="The practice window could not start: "+why;return {};};
    const auto parent=base();
    if(parent.isEmpty()||!QDir().mkpath(parent)||!canonical(QFileInfo(parent).canonicalFilePath())||!mine(QFileInfo(parent).canonicalFilePath(),true))return fail("its folder could not be created.");
    const auto real=QFileInfo(parent).canonicalFilePath();
    if(!QFile::setPermissions(real,QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner))return fail("its folder could not be protected.");
    std::unique_ptr<Folder> f(new Folder);
    f->only=openLock(QDir(real).filePath("one-window"),false);
    if(f->only<0)return fail("its folder cannot be used.");
    if(::flock(f->only,LOCK_EX|LOCK_NB)!=0){error="A practice window is already open.";return {};}
    QTemporaryDir made(QDir(real).filePath("session-XXXXXX"));made.setAutoRemove(false);
    if(!made.isValid())return fail("its folder could not be created.");
    f->where=made.path();
    f->used=openLock(QDir(f->where).filePath(InUse),false);
    if(f->used<0||::flock(f->used,LOCK_SH|LOCK_NB)!=0)return fail("its folder cannot be used.");
    // Written last: a folder without it is never used and never deleted.
    QFile marker(QDir(f->where).filePath(Marker));
    const auto text=QJsonDocument(QJsonObject{{"format",Format},{"folder",QFileInfo(f->where).fileName()},{"process",double(::getpid())},
        {"made",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}}).toJson();
    if(!marker.open(QIODevice::WriteOnly)||marker.write(text)!=text.size())return fail("the disk may be full.");
    marker.close();
    return f;
}
namespace {
// Deletes a practice folder that no process uses. Links are removed, and what
// they point at is not.
bool removeUnused(const QString &folder){
    if(!maker(folder))return false;
    const int lock=openLock(QDir(folder).filePath(InUse),false);if(lock<0)return false;
    const bool unused=::flock(lock,LOCK_EX|LOCK_NB)==0;
    const bool gone=unused&&QDir(folder).removeRecursively();
    ::close(lock);return gone;
}
}
Folder::~Folder(){
    if(used>=0)::close(used);
    // A helper of the practice window, such as an encoder, can need a moment.
    if(!where.isEmpty())for(int i=0;i<20&&!removeUnused(where)&&QFileInfo::exists(where);++i)QThread::msleep(10);
    if(only>=0)::close(only);
}
int cleanUp(){
    const auto parent=QFileInfo(base()).canonicalFilePath();int removed=0;
    if(parent.isEmpty()||!mine(parent,true))return 0;
    const auto names=QDir(parent).entryList({"session-*"},QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks);
    for(const auto &name:names)if(removeUnused(QDir(parent).filePath(name)))++removed;
    return removed;
}

std::optional<Message> readMessage(const QByteArray &line,const QString &running){
    if(line.size()>MaxLine||!line.startsWith('{'))return {};
    const auto o=QJsonDocument::fromJson(line).object();const auto kind=o.value("practice").toString();
    const auto *lesson=findLesson(running);if(!lesson)return {};
    Message m;m.lesson=running;
    if(kind=="ready")m.kind=Message::Ready;
    else if(kind=="failed"){m.kind=Message::Failed;m.text=o.value("text").toString().left(300);}
    else if(kind=="next"){m.kind=Message::Next;m.lesson=o.value("lesson").toString();return findLesson(m.lesson)?std::optional<Message>(m):std::nullopt;}
    else if(kind=="centre")m.kind=Message::Centre;
    else if(kind=="automatic"){if(!o.value("on").isBool())return {};m.kind=Message::Automatic;m.on=o.value("on").toBool();}
    else if(kind=="step"||kind=="finished"){
        if(o.value("lesson").toString()!=running||!o.value("assisted").isBool())return {};
        m.assisted=o.value("assisted").toBool();m.kind=Message::Finished;
        if(kind=="step"){
            const auto at=o.value("step");const double n=at.toDouble(-1);
            if(!at.isDouble()||n<0||n>=double(lesson->steps.size())||n!=double(int(n)))return {};
            m.kind=Message::Step;m.step=int(n);
        }
    }else return {};
    return m;
}
void send(const Message &m){
    const char *names[]={"ready","step","finished","next","failed","automatic","centre"};
    QJsonObject o{{"practice",names[m.kind]}};
    if(m.kind==Message::Step||m.kind==Message::Finished){o["lesson"]=m.lesson;o["assisted"]=m.assisted;}
    if(m.kind==Message::Next)o["lesson"]=m.lesson;
    if(m.kind==Message::Step)o["step"]=m.step;
    if(m.kind==Message::Automatic)o["on"]=m.on;
    if(m.kind==Message::Failed)o["text"]=m.text.left(300);
    const auto bytes=QJsonDocument(o).toJson(QJsonDocument::Compact)+"\n";
    std::fwrite(bytes.constData(),1,size_t(bytes.size()),stdout);std::fflush(stdout);
}

Session::Session(QObject *parent):QObject(parent){
    limit.setSingleShot(true);connect(&limit,&QTimer::timeout,this,[this]{end("The practice window did not start in time. Your own work is not affected.");});
}
Session::~Session(){blockSignals(true);next.clear();end({});}
bool Session::start(const QString &lesson,int step,bool assisted,bool lightInterface){
    if(active()||running())return false;
    error.clear();next.clear();pending.clear();ready=centre=false;light=lightInterface;
    const auto *l=findLesson(lesson);if(!l||step<0||step>=l->steps.size()){error="This lesson is not available.";emit changed();return false;}
    place=Folder::create(error);if(!place){emit changed();return false;}
    current=lesson;process=new QProcess(this);
    // Nothing about the user's own work: only the folder, the lesson and the look.
    QStringList arguments{"--practice",place->path(),lesson,QString::number(step)};
    if(assisted)arguments+="assisted";
    if(light)arguments+="light";
    if(!LessonProgress::automatic())arguments+="manual";
    process->setProgram(QCoreApplication::applicationFilePath());process->setArguments(arguments);process->setWorkingDirectory(place->path());
    process->setStandardErrorFile(QProcess::nullDevice());
    connect(process,&QProcess::readyReadStandardOutput,this,[this]{read();});
    connect(process,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){if(e==QProcess::FailedToStart)end("The practice window could not start. Your own work is not affected.");});
    connect(process,&QProcess::finished,this,[this](int code,QProcess::ExitStatus status){
        read();if(!process)return;
        if(!error.isEmpty())end(error);
        else if(status!=QProcess::NormalExit||code!=0)end(ready?"The practice window stopped unexpectedly. Your own work is not affected.":"The practice window could not start. Your own work is not affected.");
        else end({});
    });
    limit.start(60000);process->start();emit changed();return process!=nullptr;
}
void Session::stop(){next.clear();centre=false;end({});}
void Session::read(){
    if(!process)return;
    pending+=process->readAllStandardOutput();qsizetype newline;
    while((newline=pending.indexOf('\n'))>=0){
        const auto line=pending.left(newline);pending.remove(0,newline+1);
        const auto m=readMessage(line,current);if(!m)continue;
        if(m->kind==Message::Ready){ready=true;limit.stop();}
        else if(m->kind==Message::Failed)error=m->text.isEmpty()?QString("The practice window could not start."):m->text;
        else if(m->kind==Message::Next)next=m->lesson;
        else if(m->kind==Message::Centre)centre=true;
        else if(m->kind==Message::Step)LessonProgress::recordStep(current,m->step,m->assisted);
        else if(m->kind==Message::Automatic)LessonProgress::setAutomatic(m->on);
        else LessonProgress::recordFinished(current,m->assisted);
        emit changed();if(!process)return;
    }
    if(pending.size()>MaxLine*16)end("The practice window sent unexpected data and was closed. Your own work is not affected.");
}
void Session::end(const QString &why){
    limit.stop();if(!process)return;
    auto *p=std::exchange(process,nullptr);p->disconnect(this);
    if(p->state()!=QProcess::NotRunning){
        // With its helpers: it is the leader of its own group once it runs.
        const auto id=pid_t(p->processId());if(id>0&&::getpgid(id)==id)::kill(-id,SIGKILL);
        p->kill();p->waitForFinished(3000);
    }
    p->deleteLater();place.reset();error=why;
    const auto following=std::exchange(next,{});
    if(why.isEmpty()&&!following.isEmpty()&&start(following,0,false,light))return;
    const bool back=std::exchange(centre,false)&&why.isEmpty();emit changed();if(back)emit returned();
}

int selfTest(){
    const auto fail=[](const QString &what){qCritical()<<"Practice test failed:"<<what;return 1;};
    QTemporaryDir temp;if(!temp.isValid())return fail("temporary folder");
    const auto home=QFileInfo(temp.path()).canonicalFilePath();
    const auto write=[](const QString &path,const QByteArray &text){QFile f(path);return QDir().mkpath(QFileInfo(path).path())&&f.open(QIODevice::WriteOnly)&&f.write(text)==text.size();};
    const auto read=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray("missing");};
    qputenv("XDG_CACHE_HOME",QFile::encodeName(home+"/cache"));
    QString error;
    // Outside the practice window nothing is refused or renamed.
    if(active()||refused("Open")||!mayWrite("/anywhere",error)||!mayRead("/anywhere",error)||title("Mine")!="Mine")return fail("normal window restricted");

    // One folder at a time, used until it is given up, then deleted.
    auto one=Folder::create(error);if(!one)return fail("create: "+error);
    const auto path=one->path(),parent=QFileInfo(path).path();
    if(Folder::create(error)||error!="A practice window is already open.")return fail("two practice windows");
    if(cleanUp()!=0||!QFileInfo::exists(path))return fail("folder in use deleted");
    if(!write(home+"/mine/keep.txt","mine")||!QFile::link(home+"/mine",path+"/outside"))return fail("fixture");
    one.reset();
    if(QFileInfo::exists(path)||read(home+"/mine/keep.txt")!="mine")return fail("folder not deleted, or what a link points at was");

    // Left by a crash: only real, unused practice folders go.
    const auto copyOf=[&](const QString &name){
        QFile::remove(parent+"/x");const auto f=parent+"/"+name;
        return write(f+"/practice.json",QJsonDocument(QJsonObject{{"format",Format},{"folder",name},{"process",1}}).toJson())&&write(f+"/in-use",{});
    };
    if(!copyOf("session-aaaaaa")||!copyOf("session-bbbbbb")||!copyOf("session-cccccc")||!write(parent+"/session-dddddd/keep.txt","x")||!copyOf("other-eeeeee")||!copyOf("session-ffffff"))return fail("fixture");
    if(!write(parent+"/session-cccccc/practice.json",QJsonDocument(QJsonObject{{"format",Format},{"folder","session-aaaaaa"},{"process",1}}).toJson()))return fail("fixture"); // someone else's marker
    QFile::link(home+"/mine",parent+"/session-gggggg");
    QDir().rename(parent+"/session-ffffff",home+"/moved");QFile::link(home+"/moved",parent+"/session-ffffff");
    const int held=openLock(parent+"/session-bbbbbb/in-use",false);::flock(held,LOCK_SH);
    if(cleanUp()!=1||QFileInfo::exists(parent+"/session-aaaaaa"))return fail("crash leftovers not deleted");
    for(const char *kept:{"session-bbbbbb","session-cccccc","session-dddddd/keep.txt","other-eeeeee"})if(!QFileInfo::exists(parent+"/"+kept))return fail(QString("deleted ")+kept);
    if(read(home+"/mine/keep.txt")!="mine"||!QFileInfo::exists(home+"/moved/practice.json"))return fail("link followed");
    ::close(held);if(cleanUp()!=1)return fail("folder no longer in use kept");

    // Messages: only known lessons and steps, and only of the running one.
    const auto id=lessons().first().id;const int steps=int(lessons().first().steps.size());
    const auto step=[&](const QByteArray &n){return readMessage("{\"practice\":\"step\",\"lesson\":\""+id.toUtf8()+"\",\"assisted\":false,\"step\":"+n+"}",id);};
    if(!step("0")||step(QByteArray::number(steps-1))->step!=steps-1)return fail("good message refused");
    for(const char *bad:{"-1","1.5","1e9","\"1\"","null"})if(step(bad))return fail(QString("step accepted: ")+bad);
    if(step(QByteArray::number(steps)))return fail("step after the last accepted");
    if(readMessage("{\"practice\":\"finished\",\"lesson\":\"other\",\"assisted\":false}",id)||readMessage("{\"practice\":\"finished\",\"lesson\":\""+id.toUtf8()+"\"}",id)||
       readMessage("{\"practice\":\"next\",\"lesson\":\"../../x\"}",id)||readMessage("{\"practice\":\"run\"}",id)||readMessage("hello",id)||readMessage("{\"practice\":\"ready\"}",{})||
       readMessage("{\"practice\":\"ready\",\"x\":\""+QByteArray(MaxLine,'x')+"\"}",id))return fail("bad message accepted");
    for(const char *on:{"true","false"})if(const auto m=readMessage(QByteArray("{\"practice\":\"automatic\",\"on\":")+on+"}",id);!m||m->kind!=Message::Automatic||m->on!=(on[0]=='t'))return fail("automatic refused");
    for(const char *bad:{"1","\"true\"","null"})if(readMessage(QByteArray("{\"practice\":\"automatic\",\"on\":")+bad+"}",id))return fail("bad automatic accepted");

    // The practice window itself, in a real child process.
    auto f=Folder::create(error);if(!f)return fail("create: "+error);
    const auto inner=f->path();
    if(enter(inner,error))return fail("entered a folder made by the same process");
    const auto pid=::fork();
    if(pid==0){
        const auto no=[](int n){::_exit(n);};
        if(!enter(inner,error)||!active()||root()!=inner)no(1);
        if(!QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation).startsWith(inner)||!QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation).startsWith(inner)||
           !QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation).startsWith(inner)||!QDir::tempPath().startsWith(inner)||!QDir::homePath().startsWith(inner)||!QDir::currentPath().startsWith(inner))no(2);
        if(!mayWrite(inner+"/work/a.png",error)||!mayWrite("a.png",error)||!mayRead(":/help/topics.json",error))no(3);
        write(inner+"/work/real.txt","x");QFile::link(home+"/mine",inner+"/work/link");QFile::link(home+"/mine/keep.txt",inner+"/work/file");
        if(::link(QFile::encodeName(home+"/mine/keep.txt").constData(),QFile::encodeName(inner+"/work/hard").constData())!=0)no(7);
        for(const auto &bad:{home+"/mine/keep.txt",inner+"/../x",inner+"/work/../../../x",QString("../../x"),inner+"/work/link/keep.txt",inner+"/work/link/new.txt",inner+"/work/file",inner+"/work/hard",inner+"x/a",inner,QString(),QString("/dev/null")})
            if(mayWrite(bad,error)||mayRead(bad,error)||error.isEmpty())no(4);
        if(!refused("Open")||title("Mine")=="Mine")no(5);
        if(workFile("real.txt")!=inner+"/work/real 2.txt"||workFile("/etc/passwd")!=inner+"/work/passwd"||!mayWrite(workFile("../../up.txt"),error))no(6);
        no(0);
    }
    int status=0;::waitpid(pid,&status,0);
    if(pid<0||!WIFEXITED(status)||WEXITSTATUS(status)!=0)return fail(QString("practice process, part %1").arg(WIFEXITED(status)?WEXITSTATUS(status):-1));
    f.reset();if(QFileInfo::exists(inner)||read(home+"/mine/keep.txt")!="mine")return fail("folder not deleted after use");
    qInfo()<<"Practice passed: one folder at a time, own places only, links and .. refused, crash leftovers deleted only when unused and ours, messages checked.";
    return 0;
}
}

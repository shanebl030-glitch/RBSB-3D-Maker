#include "single_instance.h"
#include <QCryptographicHash>
#include <QCoreApplication>
#include <QDebug>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSocketNotifier>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {
constexpr int MaxRequest=64*1024;
constexpr char Received='R',Done='D';

// Display names with and without a screen number are the same desktop.
QByteArray desktopKey(){
    auto display=qgetenv("DISPLAY");
    const int colon=display.lastIndexOf(':'),dot=display.lastIndexOf('.');
    if(colon>=0&&dot>colon)display.truncate(dot);
    const auto where=QStringList{QString::fromLocal8Bit(qgetenv("WAYLAND_DISPLAY")),QString::fromLocal8Bit(display),
        QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation),
        QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)}.join('\n');
    return QCryptographicHash::hash(where.toUtf8(),QCryptographicHash::Sha256).toHex().left(16);
}
bool address(const QString &path,sockaddr_un &a){
    const auto name=QFile::encodeName(path);a={};a.sun_family=AF_UNIX;
    if(name.size()>=int(sizeof a.sun_path))return false;
    std::memcpy(a.sun_path,name.constData(),size_t(name.size())+1);return true;
}
bool sameUser(int socket){
    ucred peer{};socklen_t size=sizeof peer;
    return ::getsockopt(socket,SOL_SOCKET,SO_PEERCRED,&peer,&size)==0&&peer.uid==::geteuid();
}
struct Descriptor{int fd;~Descriptor(){if(fd>=0)::close(fd);}};
}

struct SingleInstance::Client {
    int fd;
    QByteArray data;
    std::unique_ptr<QSocketNotifier> ready;
    std::unique_ptr<QTimer> limit;
    explicit Client(int f):fd(f){}
    ~Client(){ready.reset();::close(fd);}
    bool tell(char c)const{return ::send(fd,&c,1,MSG_NOSIGNAL|MSG_DONTWAIT)==1;}
    bool alive()const{char c;const auto n=::recv(fd,&c,1,MSG_PEEK|MSG_DONTWAIT);return n>0||(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR));}
};

SingleInstance::SingleInstance(QString directory){
    // The runtime folder belongs to this user alone and is checked by Qt.
    if(directory.isEmpty())directory=QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if(!directory.isEmpty())base=directory+"/rbsb-3d-maker-"+QString::fromLatin1(desktopKey());
}
SingleInstance::~SingleInstance(){stop();}
void SingleInstance::stop(){
    handler=nullptr;delete incoming;incoming=nullptr;
    // Remove the address while still holding the lock, never a successor's.
    if(server>=0){::unlink(QFile::encodeName(base+".socket").constData());::close(server);server=-1;}
    if(lockFile>=0){::close(lockFile);lockFile=-1;}
}
bool SingleInstance::applies(int argc,char **argv,QString &file){
    file.clear();
    for(int i=1;i<argc;++i){
        const auto a=QString::fromLocal8Bit(argv[i]);
        if(a=="--open-project"&&i+1<argc){file=QString::fromLocal8Bit(argv[++i]);continue;}
        if(a.startsWith("--"))return false;
        if(argc==2&&a.endsWith(".rbsb3d",Qt::CaseInsensitive))file=a;
    }
    if(!file.isEmpty())file=QFileInfo(file).absoluteFilePath();
    return true;
}
bool SingleInstance::open(){
    sockaddr_un a;if(!address(base+".socket",a))return false;
    server=::socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0);if(server<0)return false;
    ::unlink(a.sun_path); // left by a crash; we hold the lock
    const bool ok=::bind(server,reinterpret_cast<sockaddr*>(&a),sizeof a)==0&&::chmod(a.sun_path,0600)==0&&::listen(server,64)==0;
    if(!ok){::close(server);server=-1;}
    return ok;
}
SingleInstance::Claim SingleInstance::claim(const QString &file,int answerMs){
    sockaddr_un a;
    if(base.isEmpty()||!address(base+".socket",a))return Claim::Unavailable;
    // Helper processes must not inherit the lock: they could outlive a crash.
    lockFile=::open(QFile::encodeName(base+".lock").constData(),O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0600);
    if(lockFile<0)return Claim::Unavailable;
    auto request=QJsonDocument(QJsonObject{{"version",1},{"file",file},
        {"token",QString::fromUtf8(qgetenv("XDG_ACTIVATION_TOKEN"))},{"startup",QString::fromUtf8(qgetenv("DESKTOP_STARTUP_ID"))}}).toJson(QJsonDocument::Compact)+'\n';
    QElapsedTimer waited;waited.start();
    for(;;){
        if(::flock(lockFile,LOCK_EX|LOCK_NB)==0){
            if(open())return Claim::Owner;
            stop();return Claim::Unavailable;
        }
        if(errno!=EWOULDBLOCK&&errno!=EINTR){stop();return Claim::Unavailable;}
        Descriptor s{::socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0)};
        if(s.fd<0){stop();return Claim::Unavailable;}
        // The other copy may be between taking the lock and listening, or quitting.
        if(::connect(s.fd,reinterpret_cast<sockaddr*>(&a),sizeof a)==0&&sameUser(s.fd)&&
           ::send(s.fd,request.constData(),size_t(request.size()),MSG_NOSIGNAL)==request.size()){
            bool received=false;
            for(;;){
                const int left=int(answerMs-waited.elapsed());
                if(!received&&left<=0){stop();return Claim::NotResponding;}
                pollfd p{s.fd,POLLIN,0};const int n=::poll(&p,1,received?-1:left);
                if(n<0&&errno==EINTR)continue;
                if(n==0)continue;
                char c=0;const auto got=::recv(s.fd,&c,1,0);
                if(got<0&&errno==EINTR)continue;
                if(got<=0)break; // it ended first: try to take its place
                if(c==Received)received=true;
                if(c==Done){stop();return Claim::Delivered;}
            }
            if(received)waited.restart();
        }
        if(waited.elapsed()>=answerMs){stop();return Claim::NotResponding;}
        QThread::msleep(20);
    }
}
void SingleInstance::listen(std::function<void(LaunchRequest)> call){
    handler=std::move(call);if(server<0)return;
    incoming=new QSocketNotifier(server,QSocketNotifier::Read,this);
    connect(incoming,&QSocketNotifier::activated,this,[this]{accept();});
}
void SingleInstance::accept(){
    for(;;){
        const int fd=::accept4(server,nullptr,nullptr,SOCK_CLOEXEC|SOCK_NONBLOCK);if(fd<0)return;
        auto client=std::make_shared<Client>(fd);
        if(!sameUser(fd))continue;
        client->ready=std::make_unique<QSocketNotifier>(fd,QSocketNotifier::Read);
        client->limit=std::make_unique<QTimer>();client->limit->setSingleShot(true);
        // The notifier keeps the client alive until the request is complete.
        connect(client->ready.get(),&QSocketNotifier::activated,this,[this,client]{receive(client);});
        connect(client->limit.get(),&QTimer::timeout,this,[client]{client->ready.release()->deleteLater();client->limit.release()->deleteLater();});
        client->limit->start(5000);
    }
}
void SingleInstance::receive(const std::shared_ptr<Client> &held){
    const auto client=held; // the notifier that owns `held` is released below
    const auto stop=[&]{client->ready->setEnabled(false);client->ready.release()->deleteLater();client->limit->stop();client->limit.release()->deleteLater();};
    char part[4096];bool ended=false;
    for(;;){
        const auto n=::recv(client->fd,part,sizeof part,0);
        if(n>0){client->data.append(part,int(n));if(client->data.size()>MaxRequest){stop();return;}continue;}
        if(n<0&&errno==EINTR)continue;
        ended=n==0;break;
    }
    const int end=client->data.indexOf('\n');
    if(end<0){if(ended)stop();return;}
    stop();
    const auto o=QJsonDocument::fromJson(client->data.left(end)).object();
    // A launch that stopped waiting has shown its own message: ignore it.
    if(o.isEmpty()||ended||!client->tell(Received)||!handler)return;
    LaunchRequest request;request.file=o.value("file").toString();
    request.activationToken=o.value("token").toString().toUtf8();request.startupId=o.value("startup").toString().toUtf8();
    request.done=[client]{client->tell(Done);};request.waiting=[client]{return client->alive();};
    handler(std::move(request));
}
int SingleInstance::selfTest(){
    auto fail=[](const QString &why){qCritical()<<"Single window QA failed:"<<why;return 1;};
    QTemporaryDir temp;if(!temp.isValid())return fail("temporary folder");
    const auto pump=[](const std::function<bool()> &until,int ms=5000){
        QElapsedTimer t;t.start();while(!until()&&t.elapsed()<ms)QCoreApplication::processEvents(QEventLoop::AllEvents,5);return until();
    };
    // Ordinary launches only.
    const auto parse=[](std::vector<QByteArray> words,QString &file){
        words.insert(words.begin(),"rbsb-3d-maker");std::vector<char*> v;for(auto &w:words)v.push_back(w.data());return applies(int(v.size()),v.data(),file);
    };
    QString file;
    if(!parse({},file)||!file.isEmpty()||!parse({"/a b.RBSB3D"},file)||file!="/a b.RBSB3D"||!parse({"--open-project","/x"},file)||file!="/x"||
       !parse({"c.rbsb3d"},file)||file!=QFileInfo("c.rbsb3d").absoluteFilePath()||parse({"--graphics-probe"},file)||
       parse({"--advanced-benchmark-worker"},file)||parse({"--open-project","/x","--smoke","/y"},file)||parse({"--project-test"},file))return fail("launch arguments");
    const auto dir=temp.path();
    SingleInstance owner(dir);if(owner.claim({})!=Claim::Owner)return fail("first launch");
    const auto path=owner.base+".socket";
    if(QFileInfo(path).permissions()&(QFileDevice::ReadGroup|QFileDevice::WriteGroup|QFileDevice::ReadOther|QFileDevice::WriteOther))return fail("address open to others");
    std::vector<LaunchRequest> got;
    // Made before the owner listens: kept until it does.
    std::atomic<int> result{-1};
    std::thread early([&]{SingleInstance s(dir);result=int(s.claim("/early \n\"é.rbsb3d"));});
    QThread::msleep(100);owner.listen([&](LaunchRequest r){got.push_back(std::move(r));});
    bool ok=pump([&]{return got.size()==1;})&&got[0].file=="/early \n\"é.rbsb3d"&&got[0].waiting()&&result==-1;
    if(ok)got[0].done();
    early.join();if(!ok||result!=int(Claim::Delivered))return fail("early request");
    got.clear();
    // Unusable messages are dropped and do not disturb a real one.
    const auto dial=[&]{sockaddr_un a;address(path,a);const int s=::socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0);if(::connect(s,reinterpret_cast<sockaddr*>(&a),sizeof a)!=0){::close(s);return -1;}return s;};
    const auto say=[&](int s,const QByteArray &text){return ::send(s,text.constData(),size_t(text.size()),MSG_NOSIGNAL|MSG_DONTWAIT);};
    {
        Descriptor silent{dial()},broken{dial()},large{dial()},partial{dial()},left{dial()};
        if(silent.fd<0||left.fd<0)return fail("connection");
        say(broken.fd,"not a request\n");say(large.fd,QByteArray(MaxRequest+100,'x'));say(partial.fd,"{\"file\":");
        say(left.fd,"{\"file\":\"/abandoned\"}\n");::shutdown(left.fd,SHUT_RDWR);
        pump([]{return false;},300);
        if(!got.empty())return fail("unusable request accepted");
        say(partial.fd,"\"/whole\"}\n");if(!pump([&]{return got.size()==1;})||got[0].file!="/whole")return fail("request in two parts");
    }
    // That launch has gone away while waiting.
    if(got[0].waiting())return fail("abandoned launch still waiting");
    got.clear();
    // No answer: reported, and the late request is not carried out.
    {SingleInstance second(dir);if(second.claim("/late",200)!=Claim::NotResponding)return fail("frozen copy");}
    pump([]{return false;},200);if(!got.empty())return fail("late request carried out");
    // A helper process started by the owner must not keep the place.
    const pid_t helper=::fork();if(helper==0){::execlp("sleep","sleep","30",nullptr);::_exit(1);}
    QThread::msleep(200);
    // The owner quits while a launch waits: the launch takes over.
    result=-1;auto successor=std::make_unique<SingleInstance>(dir);
    std::thread waiting([&]{result=int(successor->claim("/next"));});
    ok=pump([&]{return got.size()==1;});got.clear();owner.stop();waiting.join();
    ::kill(helper,SIGKILL);::waitpid(helper,nullptr,0);
    if(!ok||result!=int(Claim::Owner))return fail("launch did not take over");
    successor->stop();
    // Left by a crash: an address nobody answers, and an unlocked lock file.
    {QFile f(path);if(!f.open(QIODevice::WriteOnly))return fail("fixture");}
    SingleInstance again(dir);if(again.claim({})!=Claim::Owner)return fail("start after a crash");
    // Places that cannot be used never stop the application from starting.
    if(SingleInstance(dir+"/missing").claim({})!=Claim::Unavailable||SingleInstance(dir+"/"+QString(200,'x')).claim({})!=Claim::Unavailable)return fail("unusable folder");
    qInfo()<<"Single window QA passed: one owner, queued and damaged requests, frozen copy, take-over, crash, helper processes.";return 0;
}

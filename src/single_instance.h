#pragma once
#include <QByteArray>
#include <QObject>
#include <QString>
#include <functional>
#include <memory>
#include <sys/types.h>

class QSocketNotifier;
class QWidget;

// What a second launch asks the open copy to do. An empty file only brings the
// window forward. The launch waits until done() is called; if the open copy
// quits or crashes before that, the waiting launch becomes the application.
struct LaunchRequest {
    QString file;
    QByteArray activationToken,startupId;
    std::function<void()> done;
    std::function<bool()> waiting; // false once the launch has gone away
};

// One open copy per user, desktop display and settings folder. The system
// releases the lock when a process ends in any way, so nothing goes stale.
class SingleInstance final : public QObject {
public:
    enum class Claim {Owner,Delivered,NotResponding,Unavailable};
    explicit SingleInstance(QString directory={});
    ~SingleInstance() override;
    // Call before QApplication exists. Unavailable means the check cannot be
    // made here, and the application should simply start.
    Claim claim(const QString &file,int answerMs=20000);
    // Free the place for the next launch.
    void stop();
    // Requests made earlier, while starting, are kept by the system.
    void listen(std::function<void(LaunchRequest)> handler);
    // True for an ordinary launch; checks and helper processes stay separate.
    static bool applies(int argc,char **argv,QString &file);
    static int selfTest();
private:
    struct Client;
    QString base;
    int lockFile=-1,server=-1;
    std::function<void(LaunchRequest)> handler;
    QSocketNotifier *incoming=nullptr;
    bool open();
    void accept();
    void receive(const std::shared_ptr<Client> &client);
};

// Bring the window, or the dialog in use, to the front for a second launch.
void activateForLaunch(QWidget *window,const LaunchRequest &request);

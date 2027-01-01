#include "single_instance.h"
#include <QApplication>
#include <QGuiApplication>
#include <QWidget>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <cstring>

namespace {
// Ask the window manager as a launcher does. Qt's own request carries an old
// time, so desktops would only flash the taskbar.
void activateOnX11(Display *display,Window window,const QByteArray &startupId){
    const Window root=DefaultRootWindow(display);
    XEvent event;std::memset(&event,0,sizeof event);
    event.xclient.type=ClientMessage;event.xclient.window=window;event.xclient.format=32;
    event.xclient.message_type=XInternAtom(display,"_NET_ACTIVE_WINDOW",False);
    event.xclient.data.l[0]=2;event.xclient.data.l[1]=CurrentTime;
    XSendEvent(display,root,False,SubstructureRedirectMask|SubstructureNotifyMask,&event);
    if(!startupId.isEmpty()){
        // The second launch has no window, so end its "starting" cursor here.
        QByteArray id=startupId;id.replace('\\',"\\\\").replace('"',"\\\"");
        const QByteArray text="remove: ID=\""+id+"\"";
        const Atom begin=XInternAtom(display,"_NET_STARTUP_INFO_BEGIN",False),more=XInternAtom(display,"_NET_STARTUP_INFO",False);
        for(int at=0;at<=text.size();at+=20){ // includes the closing zero
            std::memset(&event,0,sizeof event);
            event.xclient.type=ClientMessage;event.xclient.window=window;event.xclient.format=8;
            event.xclient.message_type=at?more:begin;
            std::memcpy(event.xclient.data.b,text.constData()+at,size_t(qMin(20,int(text.size())+1-at)));
            XSendEvent(display,root,False,PropertyChangeMask,&event);
        }
    }
    XFlush(display);
}
}
void activateForLaunch(QWidget *window,const LaunchRequest &request){
    if(window->isMinimized())window->setWindowState(window->windowState()&~Qt::WindowMinimized);
    window->show();window->raise();
    auto *front=QApplication::activeModalWidget();if(!front)front=window;
    front->raise();
    // Qt passes this on to a Wayland desktop with the next activation.
    if(!request.activationToken.isEmpty())qputenv("XDG_ACTIVATION_TOKEN",request.activationToken);
    front->activateWindow();
    qunsetenv("XDG_ACTIVATION_TOKEN");
    if(auto *x11=qGuiApp->nativeInterface<QNativeInterface::QX11Application>())
        activateOnX11(x11->display(),Window(front->winId()),request.startupId);
}

#include "learning_centre.h"
#include "app_info.h"
#include "lessons.h"
#include <QtWidgets>

LearningCentre::LearningCentre(QWidget *parent,Practice::Session *s,std::function<void()> help):QDialog(parent),session(s){
    setObjectName("learningCentre");setWindowTitle("RBSB 3D Text Maker — Learning Centre");setWindowModality(Qt::NonModal);resize(760,520);setMinimumSize(560,380);
    auto *root=new QVBoxLayout(this);auto *top=new QHBoxLayout;root->addLayout(top);
    auto *heading=new QLabel("Learning Centre");auto f=heading->font();f.setPointSize(f.pointSize()+7);f.setBold(true);heading->setFont(f);top->addWidget(heading);top->addStretch();
    auto *articles=new QPushButton("Help articles");articles->setObjectName("learningHelp");articles->setAutoDefault(false);top->addWidget(articles);connect(articles,&QPushButton::clicked,this,[help]{help();});
    auto *intro=new QLabel("Each lesson opens a separate practice window. You do the steps yourself, and your own work stays as it is.");intro->setWordWrap(true);root->addWidget(intro);
    auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);root->addWidget(scroll,1);
    auto *page=new QWidget;scroll->setWidget(page);auto *list=new QVBoxLayout(page);list->setContentsMargins(0,0,4,0);QString area;
    for(const auto &l:lessons()){
        if(l.area!=area){area=l.area;auto *h=new QLabel("<b>"+area.toUpper()+"</b>");h->setForegroundRole(QPalette::PlaceholderText);h->setContentsMargins(0,8,0,0);list->addWidget(h);}
        auto *frame=new QFrame;frame->setObjectName("lessonRow-"+l.id);frame->setStyleSheet("#"+frame->objectName()+" { background:palette(button); border:1px solid palette(mid); border-radius:6px; }");
        auto *row=new QHBoxLayout(frame);auto *words=new QVBoxLayout;row->addLayout(words,1);
        auto *title=new QLabel("<b>"+l.title.toHtmlEscaped()+"</b>");auto big=title->font();big.setPointSizeF(big.pointSizeF()*1.15);title->setFont(big);words->addWidget(title);
        auto *summary=new QLabel(l.summary);summary->setWordWrap(true);words->addWidget(summary);
        auto *state=new QLabel;state->setObjectName("lessonState-"+l.id);row->addWidget(state);
        auto *start=new QPushButton;start->setObjectName("lessonStart-"+l.id);start->setAutoDefault(false);start->setMinimumWidth(96);row->addWidget(start);
        connect(start,&QPushButton::clicked,this,[this,id=l.id]{
            const auto p=LessonProgress::of(id);session->start(id,std::max(0,p.step),p.assisted,palette().color(QPalette::Window).lightness()>=128);
        });
        rows.append({l.id,frame,state,start});list->addWidget(frame);
    }
    list->addStretch();
    auto *line=new QHBoxLayout;root->addLayout(line);message=new QLabel;message->setObjectName("learningMessage");message->setWordWrap(true);line->addWidget(message,1);
    stop=new QPushButton("Close practice window");stop->setObjectName("learningStop");stop->setAutoDefault(false);line->addWidget(stop);connect(stop,&QPushButton::clicked,this,[this]{session->stop();});
    auto *footer=new QHBoxLayout;root->addLayout(footer);count=new QLabel;count->setObjectName("learningCount");footer->addWidget(count);footer->addStretch();
    auto *credit=new QLabel(CreatorCredit);credit->setObjectName("creatorCredit");footer->addWidget(credit);footer->addStretch();footer->addWidget(new QLabel("Works offline"));
    auto *close=new QPushButton("Close");close->setObjectName("learningClose");close->setAutoDefault(false);footer->addWidget(close);connect(close,&QPushButton::clicked,this,&QDialog::close);
    connect(session,&Practice::Session::changed,this,[this]{refresh();});refresh();
}
void LearningCentre::refresh(){
    int finished=0;const bool busy=session->running();
    for(const auto &r:rows){
        const auto *l=findLesson(r.id);const auto p=LessonProgress::of(r.id);finished+=p.finished;
        QString text=p.finished?(p.withHelp?"✓ Completed with help":"✓ Completed"):QString();
        if(p.step>=0)text+=(text.isEmpty()?"":" · ")+QString("Step %1 of %2").arg(p.step+1).arg(l->steps.size());
        if(text.isEmpty())text=QString("About %1 min").arg(l->minutes);
        r.state->setText(text);auto f=r.state->font();f.setBold(p.finished);r.state->setFont(f);
        const bool here=busy&&session->lesson()==r.id;r.start->setText(here?"Open now":p.step>=0?"Continue":p.finished?"Again":"Start");r.start->setEnabled(!busy);
        r.start->setAccessibleName(r.start->text()+": "+l->title);
    }
    message->setText(!session->problem().isEmpty()?session->problem():busy?"The practice window is open. Your own work stays as it is.":QString());stop->setVisible(busy);
    count->setText(QString("%1 of %2 completed").arg(finished).arg(rows.size()));
}

LessonOffer::LessonOffer(QWidget *parent,std::function<void()> start,std::function<void()> all):QFrame(parent){
    setObjectName("lessonOffer");setAttribute(Qt::WA_DeleteOnClose);setFixedWidth(380);
    setStyleSheet("#lessonOffer { background:palette(window); border:2px solid #38bfd8; border-radius:10px; }");
    auto *l=new QVBoxLayout(this);l->setContentsMargins(14,10,14,10);auto *title=new QLabel("New here? Try a guided lesson");auto f=title->font();f.setPointSizeF(f.pointSizeF()*1.3);f.setBold(true);title->setFont(f);l->addWidget(title);
    auto *text=new QLabel("Make your first 3D text in about five minutes. It opens in a separate practice window, so your own work is not touched.");text->setWordWrap(true);l->addWidget(text);
    auto *row=new QHBoxLayout;l->addLayout(row);
    const auto button=[&](const QString &words,const char *name,std::function<void()> fn){
        auto *b=new QPushButton(words);b->setObjectName(name);b->setFocusPolicy(Qt::TabFocus);row->addWidget(b);
        connect(b,&QPushButton::clicked,this,[this,fn]{hide();deleteLater();if(fn)QTimer::singleShot(0,parentWidget(),fn);});
    };
    button("Start lesson","offerStart",std::move(start));button("See all lessons","offerAll",std::move(all));row->addStretch();button("No thanks","offerNo",{});
    auto *later=new QLabel("Shown once. Later: Help > Learning Centre.");auto s=later->font();s.setPointSizeF(s.pointSizeF()*.88);later->setFont(s);l->addWidget(later);
    parent->installEventFilter(this);place();show();raise();
}
void LessonOffer::place(){adjustSize();auto *p=parentWidget();move(std::max(4,p->width()-width()-14),std::max(4,p->height()-height()-14));}
bool LessonOffer::eventFilter(QObject *o,QEvent *e){if(o==parentWidget()&&e->type()==QEvent::Resize)place();return QFrame::eventFilter(o,e);}

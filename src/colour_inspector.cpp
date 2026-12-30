#include "colour_inspector.h"
#include <QApplication>
#include <QPainter>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QComboBox>
#include <QSpinBox>
#include <QLineEdit>
#include <QLabel>
#include <QFrame>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QDebug>
#include <algorithm>
#include <cmath>

namespace {
constexpr int maxHue=359;
qreal unit(qreal v){return std::clamp(v,0.0,1.0);}
QRectF fieldRect(const QWidget *w){return QRectF(w->rect()).adjusted(5,5,-5,-5);}
QColor hsv(int h,int s,int v){return QColor::fromHsv(std::clamp(h,0,maxHue),std::clamp(s,0,255),std::clamp(v,0,255));}
void marker(QPainter &p,QPointF pt){
    p.setBrush(Qt::NoBrush);p.setPen(QPen(Qt::black,3));p.drawEllipse(pt,5,5);
    p.setPen(QPen(Qt::white,1.5));p.drawEllipse(pt,5,5);
}
}
class SaturationValueField final : public QWidget {
    Q_OBJECT
public:
    explicit SaturationValueField(QWidget *parent=nullptr):QWidget(parent){
        setMinimumHeight(154);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        setFocusPolicy(Qt::StrongFocus);setAccessibleName("Saturation and brightness colour field");
        setToolTip("Drag to change saturation and brightness; arrow keys provide fine adjustment.");
    }
    QSize sizeHint()const override{return {240,170};}
    void setValues(int h,int s,int v){hue=h;saturation=s;value=v;update();}
signals:
    void edited(int saturation,int value);
protected:
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const auto r=fieldRect(this);
        QLinearGradient sat(r.topLeft(),r.topRight());sat.setColorAt(0,Qt::white);sat.setColorAt(1,hsv(hue,255,255));
        p.fillRect(r,sat);
        QLinearGradient brightness(r.topLeft(),r.bottomLeft());brightness.setColorAt(0,QColor(0,0,0,0));brightness.setColorAt(1,Qt::black);
        p.fillRect(r,brightness);
        p.setPen(QPen(palette().color(QPalette::Mid),1));p.drawRect(r);
        if(hasFocus()){p.setPen(QPen(palette().color(QPalette::Highlight),1.5));p.drawRect(r.adjusted(-2,-2,2,2));}
        marker(p,{r.left()+r.width()*saturation/255.0,r.bottom()-r.height()*value/255.0});
    }
    void mousePressEvent(QMouseEvent *e)override{if(e->button()==Qt::LeftButton){setFocus();pick(e->position());e->accept();}}
    void mouseMoveEvent(QMouseEvent *e)override{if(e->buttons()&Qt::LeftButton){pick(e->position());e->accept();}}
    void keyPressEvent(QKeyEvent *e)override{
        int ds=0,dv=0,step=e->modifiers()&Qt::ShiftModifier?10:1;
        switch(e->key()){
        case Qt::Key_Left:ds=-step;break;case Qt::Key_Right:ds=step;break;
        case Qt::Key_Up:dv=step;break;case Qt::Key_Down:dv=-step;break;
        default:QWidget::keyPressEvent(e);return;
        }
        emit edited(std::clamp(saturation+ds,0,255),std::clamp(value+dv,0,255));e->accept();
    }
private:
    int hue=0,saturation=0,value=0;
    void pick(QPointF pos){
        const auto r=fieldRect(this);
        if(r.width()<=0||r.height()<=0)return;
        emit edited(qRound(unit((pos.x()-r.left())/r.width())*255),qRound(unit((r.bottom()-pos.y())/r.height())*255));
    }
};
class HueField final : public QWidget {
    Q_OBJECT
public:
    explicit HueField(QWidget *parent=nullptr):QWidget(parent){
        setMinimumHeight(28);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        setFocusPolicy(Qt::StrongFocus);setAccessibleName("Hue spectrum");
        setToolTip("Drag along the hue spectrum; use left and right arrow keys for fine changes.");
    }
    QSize sizeHint()const override{return {240,30};}
    void setValue(int h){hue=h;update();}
signals:
    void edited(int hue);
protected:
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);const auto r=fieldRect(this);
        QLinearGradient gradient(r.topLeft(),r.topRight());
        for(int i=0;i<=6;++i)gradient.setColorAt(i/6.0,QColor::fromHsv((i*60)%360,255,255));
        p.fillRect(r,gradient);p.setPen(QPen(palette().color(QPalette::Mid),1));p.drawRect(r);
        qreal x=r.left()+r.width()*hue/maxHue;
        p.setPen(QPen(Qt::black,5));p.drawLine(QPointF(x,r.top()-2),QPointF(x,r.bottom()+2));
        p.setPen(QPen(Qt::white,2));p.drawLine(QPointF(x,r.top()-2),QPointF(x,r.bottom()+2));
        if(hasFocus()){p.setPen(QPen(palette().color(QPalette::Highlight),1.5));p.drawRect(r.adjusted(-2,-2,2,2));}
    }
    void mousePressEvent(QMouseEvent *e)override{if(e->button()==Qt::LeftButton){setFocus();pick(e->position());e->accept();}}
    void mouseMoveEvent(QMouseEvent *e)override{if(e->buttons()&Qt::LeftButton){pick(e->position());e->accept();}}
    void keyPressEvent(QKeyEvent *e)override{
        int step=e->modifiers()&Qt::ShiftModifier?10:1;
        if(e->key()==Qt::Key_Left||e->key()==Qt::Key_Right){
            emit edited((hue+(e->key()==Qt::Key_Left?-step:step)+360)%360);e->accept();
        }else QWidget::keyPressEvent(e);
    }
private:
    int hue=0;
    void pick(QPointF p){const auto r=fieldRect(this);if(r.width()>0)emit edited(qRound(unit((p.x()-r.left())/r.width())*maxHue));}
};
ColourInspector::ColourInspector(QWidget *parent):QWidget(parent){
    colours={QColor("#37b9d1"),QColor("#278399"),QColor("#309eb5"),QColor("#37b9d1"),QColor("#080a0d"),QColor("#ffd64a"),QColor("#37b9d1")};
    for(size_t i=0;i<colours.size();++i)hues[i]=std::max(0,colours[i].hsvHue());
    auto *root=new QVBoxLayout(this);root->setContentsMargins(0,0,0,0);root->setSpacing(9);
    auto *targetRow=new QHBoxLayout;root->addLayout(targetRow);targetRow->addWidget(new QLabel("Surface"));
    targets=new QComboBox;targets->setObjectName("colourTarget");targets->addItems({"Front face","Extrusion sides","Bevel","Back face","Background","Gradient end","All"});targetRow->addWidget(targets,1);
    plane=new SaturationValueField;plane->setObjectName("svField");root->addWidget(plane);
    hueStrip=new HueField;hueStrip->setObjectName("hueStrip");root->addWidget(hueStrip);
    auto *hexRow=new QHBoxLayout;root->addLayout(hexRow);
    sample=new QLabel;sample->setFixedSize(48,32);sample->setAccessibleName("Current colour preview");hexRow->addWidget(sample);
    hexRow->addWidget(new QLabel("HEX"));
    hex=new QLineEdit;hex->setObjectName("hexColour");hex->setMaxLength(7);hex->setPlaceholderText("#RRGGBB");
    hex->setAccessibleName("Hexadecimal colour");hexRow->addWidget(hex,1);
    auto *modeRow=new QHBoxLayout;root->addLayout(modeRow);modeRow->addWidget(new QLabel("Channels"));
    mode=new QComboBox;mode->setObjectName("colourMode");mode->addItems({"RGB (0–255)","HSV"});modeRow->addWidget(mode,1);
    auto *grid=new QGridLayout;grid->setHorizontalSpacing(8);grid->setVerticalSpacing(5);root->addLayout(grid);
    for(int i=0;i<3;++i){
        channelLabels[size_t(i)]=new QLabel;
        channelLabels[size_t(i)]->setAlignment(Qt::AlignCenter);grid->addWidget(channelLabels[size_t(i)],0,i);
        channels[size_t(i)]=new QSpinBox;channels[size_t(i)]->setObjectName(QString("colourChannel%1").arg(i));
        channels[size_t(i)]->setKeyboardTracking(true);grid->addWidget(channels[size_t(i)],1,i);
        connect(channels[size_t(i)],&QSpinBox::valueChanged,this,[this]{channelsChanged();});
    }
    connect(targets,&QComboBox::currentIndexChanged,this,[this]{refresh();});
    connect(mode,&QComboBox::currentIndexChanged,this,[this]{refresh();});
    connect(plane,&SaturationValueField::edited,this,[this](int s,int v){apply(hsv(hues[size_t(active())],s,v),hues[size_t(active())]);});
    connect(hueStrip,&HueField::edited,this,[this](int h){
        auto c=colours[size_t(active())];apply(hsv(h,c.hsvSaturation(),c.value()),h);
    });
    connect(hex,&QLineEdit::textEdited,this,[this](const QString &s){
        static const QRegularExpression regex("^#?[0-9a-fA-F]{6}$");
        if(regex.match(s).hasMatch()){QString normalized=s.startsWith('#')?s:"#"+s;apply(QColor(normalized));}
        else hex->setToolTip("Enter six hexadecimal digits, optionally prefixed by #.");
    });
    connect(hex,&QLineEdit::editingFinished,this,[this]{refresh();});
    root->addStretch();refresh();
}
int ColourInspector::active()const{return std::clamp(targets->currentIndex(),0,int(ColourTarget::Count)-1);}
QColor ColourInspector::colour(ColourTarget target)const{
    const int i=int(target);return i>=0&&i<int(ColourTarget::Count)?colours[size_t(i)]:QColor();
}
void ColourInspector::setColour(ColourTarget target,const QColor &c){
    const int i=int(target);if(i<0||i>=int(ColourTarget::Count)||!c.isValid())return;
    auto opaque=c.toRgb();opaque.setAlpha(255);
    if(colours[size_t(i)]==opaque)return;
    colours[size_t(i)]=opaque;
    const int h=c.hsvHue();if(h>=0)hues[size_t(i)]=h;
    if(i==active())refresh();
}
void ColourInspector::selectTarget(ColourTarget target){
    const int i=int(target);if(i>=0&&i<int(ColourTarget::Count))targets->setCurrentIndex(i);
}
void ColourInspector::setSurfaceEditingEnabled(bool enabled){
    if(surfaceEditingEnabled==enabled)return;
    surfaceEditingEnabled=enabled;refresh();
}
void ColourInspector::apply(const QColor &c,int rememberedHue){
    if(!c.isValid())return;
    const int i=active();
    if(!surfaceEditingEnabled&&i!=int(ColourTarget::Background))return;
    QColor opaque=c.toRgb();opaque.setAlpha(255);
    if(rememberedHue>=0)hues[size_t(i)]=std::clamp(rememberedHue,0,maxHue);
    else if(opaque.hsvHue()>=0)hues[size_t(i)]=opaque.hsvHue();
    colours[size_t(i)]=opaque;refresh();
    // The representative colour may already match one item in a mixed scope.
    // An explicit edit must still reach all the other targets.
    emit colourEdited(i,opaque);
}
void ColourInspector::refresh(){
    if(syncing)return;
    syncing=true;const int i=active();const auto c=colours[size_t(i)];
    const bool enabled=surfaceEditingEnabled||i==int(ColourTarget::Background);
    for(QWidget *w:std::initializer_list<QWidget*>{plane,hueStrip,hex,mode})w->setEnabled(enabled);
    for(auto *channel:channels)channel->setEnabled(enabled);
    const auto h=hues[size_t(i)];
    plane->setValues(h,c.hsvSaturation(),c.value());hueStrip->setValue(h);
    sample->setStyleSheet("background:"+c.name()+";border: 1px solid palette(mid);border-radius:4px;");
    sample->setToolTip(c.name().toUpper());
    {QSignalBlocker block(hex);hex->setText(c.name().toUpper());hex->setToolTip("Enter an exact RGB colour as #RRGGBB.");}
    const bool isHSV=mode->currentIndex()==1;
    const std::array<int,3> values=isHSV?std::array<int,3>{h,c.hsvSaturation(),c.value()}:std::array<int,3>{c.red(),c.green(),c.blue()};
    const QStringList labels=isHSV?QStringList{"H (°)","S (0–255)","V (0–255)"}:QStringList{"R","G","B"};
    for(int j=0;j<3;++j){
        auto *spin=channels[size_t(j)];QSignalBlocker block(spin);
        spin->setRange(0,isHSV&&j==0?maxHue:255);spin->setValue(values[size_t(j)]);
        spin->setAccessibleName(labels[j]);channelLabels[size_t(j)]->setText(labels[j]);
    }
    syncing=false;
}
void ColourInspector::channelsChanged(){
    if(syncing)return;
    const auto a=channels[0]->value(),b=channels[1]->value(),c=channels[2]->value();
    if(mode->currentIndex()==1)apply(hsv(a,b,c),a);else apply(QColor(a,b,c));
}
bool ColourInspector::checkControls(){
    auto fail=[](const char *s){qCritical()<<"Colour controls:"<<s;return false;};
    int count=0;auto conn=connect(this,&ColourInspector::colourEdited,this,[&](int,QColor){++count;});
    selectTarget(ColourTarget::Front);mode->setCurrentIndex(0);
    channels[0]->setValue(212);channels[1]->setValue(175);channels[2]->setValue(55);
    if(colour(ColourTarget::Front)!=QColor("#d4af37")||count<1){disconnect(conn);return fail("exact RGB");}
    const auto front=colour(ColourTarget::Front);mode->setCurrentIndex(1);mode->setCurrentIndex(0);
    if(colour(ColourTarget::Front)!=front){disconnect(conn);return fail("mode switch changed RGB");}
    selectTarget(ColourTarget::Sides);
    // Invoke the same text-edited signal as a user's typed hex input.
    hex->setText("#93603B");QMetaObject::invokeMethod(hex,"textEdited",Qt::DirectConnection,Q_ARG(QString,QString("#93603B")));
    if(colour(ColourTarget::Sides)!=QColor("#93603b")||colour(ColourTarget::Front)!=front){disconnect(conn);return fail("hex/target isolation");}
    hex->setText("#xx0000");QMetaObject::invokeMethod(hex,"textEdited",Qt::DirectConnection,Q_ARG(QString,QString("#xx0000")));
    QMetaObject::invokeMethod(hex,"editingFinished",Qt::DirectConnection);
    if(colour(ColourTarget::Sides)!=QColor("#93603b")||hex->text()!="#93603B"){disconnect(conn);return fail("invalid hex rollback");}
    selectTarget(ColourTarget::Bevel);mode->setCurrentIndex(1);
    channels[0]->setValue(37);channels[1]->setValue(140);channels[2]->setValue(235);
    if(colour(ColourTarget::Bevel)!=hsv(37,140,235).toRgb()){disconnect(conn);return fail("exact HSV");}
    selectTarget(ColourTarget::Back);mode->setCurrentIndex(0);channels[0]->setValue(83);channels[1]->setValue(109);channels[2]->setValue(132);
    const auto back=colour(ColourTarget::Back);
    selectTarget(ColourTarget::Background);mode->setCurrentIndex(1);channels[1]->setValue(0);channels[2]->setValue(0);
    // A real keyboard event changes hue even while black; then the 2D field makes that hue visible.
    hueStrip->setValue(0);QKeyEvent key(QEvent::KeyPress,Qt::Key_Right,Qt::NoModifier);
    QApplication::sendEvent(hueStrip,&key);
    const QPointF pos=fieldRect(plane).topRight();
    QMouseEvent press(QEvent::MouseButtonPress,pos,plane->mapToGlobal(pos.toPoint()),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(plane,&press);
    if(colour(ColourTarget::Background).value()!=255||colour(ColourTarget::Background).hsvSaturation()!=255||
       colour(ColourTarget::Background).hsvHue()!=1||colour(ColourTarget::Back)!=back){disconnect(conn);return fail("visual field/keyboard");}
    // Leave the artwork on a dark background, and the front colour selected.
    selectTarget(ColourTarget::Background);mode->setCurrentIndex(0);channels[0]->setValue(8);channels[1]->setValue(10);channels[2]->setValue(13);
    selectTarget(ColourTarget::Front);disconnect(conn);
    qInfo()<<"Colour controls passed: RGB, HSV, HEX, invalid input, target isolation, visual field and keyboard";
    return true;
}
#include "colour_inspector.moc"


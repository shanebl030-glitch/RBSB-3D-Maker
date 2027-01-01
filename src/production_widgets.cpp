#include "production_widgets.h"
#include <QApplication>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QSettings>
#include <QStyledItemDelegate>
#include <QToolTip>
#include <QVBoxLayout>

namespace {
constexpr int IconWidth=26;
// Drawn here so that they look the same in every icon theme.
void drawEye(QPainter &p,QPoint at,bool open){
    QPainterPath eye;eye.moveTo(-8,0);eye.quadTo(0,-9,8,0);eye.quadTo(0,9,-8,0);
    p.save();p.translate(at);p.drawPath(eye);
    if(open)p.drawEllipse(QPointF(0,0),2.4,2.4);else p.drawLine(QPointF(-6,6),QPointF(6,-6));
    p.restore();
}
void drawLock(QPainter &p,QPoint at,bool closed){
    p.save();p.translate(at);p.drawRoundedRect(QRectF(-5,-1,10,7),1.5,1.5);
    QPainterPath bow;bow.moveTo(-3,-1);bow.lineTo(-3,-4);bow.arcTo(QRectF(-3,-7,6,6),180,-180);if(closed)bow.lineTo(3,-1);
    p.drawPath(bow);p.restore();
}
QColor faded(const QColor &c,bool selected=false){auto f=c;f.setAlphaF(selected?.65f:.45f);return f;}
class LayerDelegate final:public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &o,const QModelIndex &)const override{return {80,std::max(26,o.fontMetrics.height()+10)};}
    void paint(QPainter *p,const QStyleOptionViewItem &o,const QModelIndex &i)const override{
        const bool selected=o.state&QStyle::State_Selected,visible=i.data(ReorderList::Visible).toBool(),locked=i.data(ReorderList::Locked).toBool();
        p->save();p->setRenderHint(QPainter::Antialiasing);
        if(selected)p->fillRect(o.rect,o.palette.highlight());
        else if(o.state&QStyle::State_MouseOver)p->fillRect(o.rect,o.palette.alternateBase());
        const auto colour=o.palette.color(selected?QPalette::HighlightedText:QPalette::Text);const int y=o.rect.center().y();
        p->setPen(QPen(visible?colour:faded(colour,selected),1.5));drawEye(*p,{o.rect.left()+IconWidth/2,y},visible);
        p->setPen(QPen(locked?colour:faded(colour,selected),1.5));drawLock(*p,{o.rect.right()-IconWidth/2,y},locked);
        const auto text=o.rect.adjusted(IconWidth,0,-IconWidth,0);p->setPen(visible?colour:faded(colour,selected));p->setFont(o.font);
        p->drawText(text,Qt::AlignVCenter|Qt::AlignLeft,o.fontMetrics.elidedText(i.data(ReorderList::Name).toString(),Qt::ElideRight,text.width()));
        p->restore();
    }
};
class SceneDelegate final:public QStyledItemDelegate {
    const SceneStrip *strip;
public:
    explicit SceneDelegate(SceneStrip *s):QStyledItemDelegate(s),strip(s){}
    // Room after the card for the name of the transition.
    static int after(const QFontMetrics &m,const QModelIndex &i){const auto t=i.data(ReorderList::Transition).toString();return t.isEmpty()?0:m.horizontalAdvance(t)+26;}
    void paint(QPainter *p,const QStyleOptionViewItem &o,const QModelIndex &i)const override{
        QFont smallFont=o.font;smallFont.setPointSizeF(smallFont.pointSizeF()*.88);const QFontMetrics small(smallFont);
        const int gap=after(small,i);QRect card=o.rect.adjusted(0,1,-gap-(gap?0:1),-2);
        const bool on=strip->highlighted()==i.row();const auto text=o.palette.color(QPalette::Text),accent=o.palette.color(QPalette::Highlight);
        p->save();p->setRenderHint(QPainter::Antialiasing);
        auto fill=on?accent:o.palette.color(QPalette::Button);if(on)fill.setAlphaF(.35f);
        p->setPen(QPen(on?accent:o.palette.color(QPalette::Mid),on?2:1));p->setBrush(fill);p->drawRoundedRect(QRectF(card).adjusted(1,1,-1,-1),4,4);
        const QRect picture(card.topLeft()+QPoint(6,(card.height()-SceneStrip::pictureSize().height())/2),SceneStrip::pictureSize());
        p->fillRect(picture,QColor("#080a0d"));
        if(const auto image=qvariant_cast<QPixmap>(i.data(Qt::DecorationRole));!image.isNull())p->drawPixmap(picture,image);
        const QRect words(picture.right()+9,card.top(),card.right()-picture.right()-14,card.height());
        auto bold=o.font;bold.setBold(true);p->setFont(bold);p->setPen(text);
        p->drawText(words.adjusted(0,0,0,-words.height()/2),Qt::AlignLeft|Qt::AlignBottom,QFontMetrics(bold).elidedText(QString("%1. %2").arg(i.row()+1).arg(i.data(ReorderList::Name).toString()),Qt::ElideRight,words.width()));
        p->setFont(smallFont);p->drawText(words.adjusted(0,words.height()/2+2,0,0),Qt::AlignLeft|Qt::AlignTop,small.elidedText(i.data(ReorderList::Detail).toString(),Qt::ElideRight,words.width()));
        if(strip->positionRow()==i.row()){ // where the preview is
            p->setRenderHint(QPainter::Antialiasing,false);
            p->fillRect(QRect(card.left()+2+qRound((card.width()-6)*strip->position()),card.top()+2,2,card.height()-4),text);p->setRenderHint(QPainter::Antialiasing);
        }
        if(gap){
            const QRect pill(card.right()+5,card.center().y()-small.height()/2-3,gap-9,small.height()+6);
            p->setPen(QPen(o.palette.color(QPalette::Mid)));p->setBrush(o.palette.button());p->drawRoundedRect(pill,pill.height()/2.,pill.height()/2.);
            p->setPen(text);p->drawText(pill,Qt::AlignCenter,i.data(ReorderList::Transition).toString());
        }
        if(o.state&QStyle::State_HasFocus&&i.row()==strip->currentRow()){QPen focus(text);focus.setStyle(Qt::DotLine);p->setPen(focus);p->setBrush(Qt::NoBrush);p->drawRect(card.adjusted(3,3,-4,-4));}
        p->restore();
    }
};
}

ReorderList::ReorderList(QWidget *parent):QListWidget(parent){
    setEditTriggers(NoEditTriggers);setSelectionMode(SingleSelection);setDragDropMode(NoDragDrop);
    setHorizontalScrollMode(ScrollPerPixel);setVerticalScrollMode(ScrollPerPixel);viewport()->setMouseTracking(true);
}
void ReorderList::cancelDrag(){from=gap=-1;viewport()->unsetCursor();viewport()->update();}
int ReorderList::gapAt(QPoint at)const{
    for(int i=0;i<count();++i){const auto c=visualItemRect(item(i)).center();if(along()?at.x()<c.x():at.y()<c.y())return i;}
    return count();
}
void ReorderList::mousePressEvent(QMouseEvent *e){
    cancelDrag();QListWidget::mousePressEvent(e);
    const auto *hit=itemAt(e->position().toPoint());
    if(e->button()==Qt::LeftButton&&hit&&movable(row(hit))){from=row(hit);start=e->position().toPoint();}
}
void ReorderList::mouseMoveEvent(QMouseEvent *e){
    // The base class would select every row the pointer crosses.
    if(!(e->buttons()&Qt::LeftButton)){
        if(from>=0)cancelDrag(); // the button was released over another window
        QListWidget::mouseMoveEvent(e);return;
    }
    const auto at=e->position().toPoint();
    if(from<0||(gap<0&&(at-start).manhattanLength()<QApplication::startDragDistance()))return;
    auto *bar=along()?horizontalScrollBar():verticalScrollBar();const int pos=along()?at.x():at.y(),end=along()?viewport()->width():viewport()->height();
    if(pos<16)bar->setValue(bar->value()-12);else if(pos>end-16)bar->setValue(bar->value()+12);
    gap=gapAt(at);viewport()->setCursor(Qt::ClosedHandCursor);viewport()->update();
}
void ReorderList::mouseReleaseEvent(QMouseEvent *e){
    const int row=from,place=gap;cancelDrag();QListWidget::mouseReleaseEvent(e);
    if(row<0||place<0||row>=count())return;
    const int to=place>row?place-1:place;if(to!=row&&moved)moved(row,to);
}
void ReorderList::mouseDoubleClickEvent(QMouseEvent *e){mousePressEvent(e);}
void ReorderList::keyPressEvent(QKeyEvent *e){
    if(gap>=0&&e->key()==Qt::Key_Escape){cancelDrag();return;} // and keep the window open
    QListWidget::keyPressEvent(e);
}
void ReorderList::paintEvent(QPaintEvent *e){
    QListWidget::paintEvent(e);if(gap<0||!count())return;
    const auto r=visualItemRect(item(std::min(gap,count()-1)));QPainter p(viewport());const auto colour=palette().color(QPalette::Text);
    if(along())p.fillRect(QRect(std::clamp(gap<count()?r.left()-2:r.right()-2,0,viewport()->width()-3),r.top(),3,r.height()),colour);
    else p.fillRect(QRect(r.left(),std::clamp(gap<count()?r.top()-1:r.bottom()-1,0,viewport()->height()-3),r.width(),3),colour);
}

LayerList::LayerList(QWidget *parent):ReorderList(parent){
    setItemDelegate(new LayerDelegate(this));setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);setUniformItemSizes(true);
}
void LayerList::setLayer(int row,const QString &name,bool visible,bool locked){
    auto *i=item(row);i->setData(Name,name);i->setData(Visible,visible);i->setData(Locked,locked);
    i->setText(name+(visible?QString():QString(" (hidden)"))+(locked?QString(" (locked)"):QString())); // for screen readers
}
void LayerList::mousePressEvent(QMouseEvent *e){
    const auto at=e->position().toPoint();auto *hit=itemAt(at);
    if(hit&&e->button()==Qt::LeftButton){
        const auto r=visualItemRect(hit);const int at_=row(hit);
        if(at.x()<r.left()+IconWidth){if(toggleVisible)toggleVisible(at_);return;}
        if(at.x()>r.right()-IconWidth){if(toggleLocked)toggleLocked(at_);return;}
    }
    ReorderList::mousePressEvent(e);
}
bool LayerList::viewportEvent(QEvent *e){
    if(e->type()!=QEvent::ToolTip)return ReorderList::viewportEvent(e);
    auto *help=static_cast<QHelpEvent*>(e);auto *hit=itemAt(help->pos());if(!hit){QToolTip::hideText();return true;}
    const auto r=visualItemRect(hit);QString text=hit->data(Name).toString();
    if(help->pos().x()<r.left()+IconWidth)text=hit->data(Visible).toBool()?"Hide this layer":"Show this layer";
    else if(help->pos().x()>r.right()-IconWidth)text=hit->data(Locked).toBool()?"Unlock this layer":"Lock this layer";
    QToolTip::showText(help->globalPos(),text,viewport());return true;
}

SceneStrip::SceneStrip(QWidget *parent):ReorderList(parent){
    setItemDelegate(new SceneDelegate(this));setFlow(LeftToRight);setWrapping(false);setFrameShape(NoFrame);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);setSpacing(0);arrange();
}
void SceneStrip::setScene(int row,const QString &name,const QString &detail,const QString &transition,const QString &transitionName,int milliseconds){
    auto *i=item(row);i->setData(Name,name);i->setData(Detail,detail);i->setData(Transition,transition);i->setData(Milliseconds,milliseconds);
    i->setText(QString("%1. %2, %3").arg(row+1).arg(name,detail)+(transitionName.isEmpty()?QString():", then "+transitionName));
    i->setToolTip(i->text());
}
void SceneStrip::setPosition(int row,double part,bool isPlaying){
    if(row==shownRow&&qFuzzyCompare(1+part,1+shownPart)&&isPlaying==playing)return;
    // During playback this runs for every frame, so only the cards that change
    // are drawn again.
    const bool other=playing&&row!=shownRow,all=isPlaying!=playing;const int before=shownRow;
    shownRow=row;shownPart=part;playing=isPlaying;
    if(other&&row>=0&&row<count())scrollToItem(item(row));
    if(all){viewport()->update();return;}
    for(const int i:{before,row})if(i>=0&&i<count())viewport()->update(visualItemRect(item(i)));
}
void SceneStrip::arrange(){
    auto smallFont=font();smallFont.setPointSizeF(smallFont.pointSizeF()*.88);const QFontMetrics small(smallFont);
    const int least=pictureSize().width()+96;int total=0,fixed=0;
    for(int i=0;i<count();++i){total+=item(i)->data(Milliseconds).toInt();fixed+=least+SceneDelegate::after(small,indexFromItem(item(i)));}
    const int spare=std::max(0,viewport()->width()-fixed-1);const bool bar=fixed>viewport()->width();
    for(int i=0;i<count();++i){
        const int width=least+SceneDelegate::after(small,indexFromItem(item(i)))+(total?int(qint64(spare)*item(i)->data(Milliseconds).toInt()/total):0);
        const QSize size(count()==1?std::min(width,2*least):width,CardHeight);if(item(i)->sizeHint()!=size)item(i)->setSizeHint(size);
    }
    const int high=CardHeight+(bar?horizontalScrollBar()->sizeHint().height():0);if(height()!=high||minimumHeight()!=high)setFixedHeight(high);
}
void SceneStrip::resizeEvent(QResizeEvent *e){ReorderList::resizeEvent(e);arrange();}
void SceneStrip::wheelEvent(QWheelEvent *e){
    const int step=e->angleDelta().y()?e->angleDelta().y():e->angleDelta().x();
    horizontalScrollBar()->setValue(horizontalScrollBar()->value()-step/2);e->accept();
}

Section::Section(const QString &id,const QString &heading,bool open,QWidget *parent):QWidget(parent),header(new QToolButton),body(new QWidget),title(heading){
    const auto key="studio/section"+id;const auto store=[]{return QSettings(QSettings::IniFormat,QSettings::UserScope,"RBSB","RBSB 3D Maker");};
    open=store().value(key,open).toBool();
    auto *l=new QVBoxLayout(this);l->setContentsMargins(0,0,0,0);l->setSpacing(2);l->addWidget(header);l->addWidget(body);
    header->setObjectName("section"+id);body->setObjectName("section"+id+"Body");
    header->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);header->setAutoRaise(true);header->setCheckable(true);header->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    auto f=header->font();f.setBold(true);header->setFont(f);
    header->setStyleSheet("QToolButton { text-align: left; border: none; border-top: 1px solid palette(mid); padding: 5px 2px; } QToolButton:focus { border: 1px dotted palette(text); }");
    const auto apply=[this](bool on){header->setArrowType(on?Qt::DownArrow:Qt::RightArrow);body->setVisible(on);};
    header->setChecked(open);apply(open);
    connect(header,&QToolButton::toggled,this,[apply,key,store](bool on){apply(on);auto s=store();s.setValue(key,on);});
    showTitle();
}
void Section::showTitle(){
    header->setText(header->fontMetrics().elidedText(title,Qt::ElideRight,std::max(40,width()-34)).replace('&',"&&"));header->setAccessibleName(title);
}
void Section::resizeEvent(QResizeEvent *e){QWidget::resizeEvent(e);showTitle();}

#include "style_presets.h"
#include <QButtonGroup>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QIcon>
#include <QSizePolicy>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>
#include <QAbstractButton>
#include <algorithm>

QStringList surfaceFinishNames(){
    return {"Classic", "Studio metal", "Gradient", "Iridescent", "Gloss enamel"};
}
const QList<StylePreset> &stylePresets(){
    using F=SurfaceFinish;
    static const QList<StylePreset> presets{
        {"Mirror steel","STEEL","DejaVu Sans",true,false,17,2,32,{10,-20,10},
            {QColor("#d0e3ef"),QColor("#9caab8"),QColor("#f0f7ff"),QColor("#aebdcb"),QColor("#06090e"),QColor("#fff9e8"),F::StudioMetal}},
        {"Royal gold","GOLD","DejaVu Serif",true,false,16,2,33,{9,-15,0},
            {QColor("#ffc653"),QColor("#b67625"),QColor("#ffe3a0"),QColor("#d09c3c"),QColor("#100d09"),QColor("#fff0a0"),F::StudioMetal}},
        {"Solar rush","SOLAR","DejaVu Sans",true,true,30,1,12,{10,28,5},
            {QColor("#ff400b"),QColor("#2358c9"),QColor("#59e5ff"),QColor("#ffa92a"),QColor("#091d38"),QColor("#ffe229"),F::Gradient}},
        {"Prism","PRISM","DejaVu Sans",true,false,23,2,30,{14,-22,2},
            {QColor("#277e88"),QColor("#449eb4"),QColor("#6df5e8"),QColor("#267a92"),QColor("#071e24"),QColor("#fde378"),F::Iridescent}},
        {"Rose copper","COPPER","DejaVu Serif",true,false,16,2,30,{7,-17,0},
            {QColor("#df987b"),QColor("#a25c49"),QColor("#ffd2b0"),QColor("#bc765b"),QColor("#1b0e10"),QColor("#f8e5d4"),F::StudioMetal}},
        {"Electric ink","VOLT","DejaVu Sans",true,true,26,2,22,{12,22,-5},
            {QColor("#7556f2"),QColor("#342077"),QColor("#f4aaff"),QColor("#6133b0"),QColor("#110d29"),QColor("#38b7ec"),F::Gloss}}
    };
    return presets;
}
QFont presetFont(const StylePreset &p){
    QFont f(p.family,12);f.setBold(p.bold);f.setItalic(p.italic);return f;
}
MeshOptions presetMesh(const StylePreset &p){
    MeshOptions m;m.depth=p.depth/100.f;m.profile=p.profile;m.bevelWidth=p.width/1000.f;
    m.quality=MeshQuality::High;
    return m;
}
TemplateGallery::TemplateGallery(QWidget *parent,const QList<QImage> &previews):QDialog(parent){
    setWindowTitle("Choose a template");setModal(true);
    auto *root=new QVBoxLayout(this);root->setContentsMargins(20,18,20,18);root->setSpacing(14);
    auto *heading=new QLabel("Templates");QFont title=heading->font();title.setPointSize(title.pointSize()+6);title.setBold(true);heading->setFont(title);root->addWidget(heading);
    auto *grid=new QGridLayout;grid->setSpacing(10);root->addLayout(grid);
    cards=new QButtonGroup(this);cards->setExclusive(true);
    const auto &presets=stylePresets();
    for(int i=0;i<presets.size();++i){
        auto *card=new QToolButton;card->setText(presets[i].name);
        card->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);card->setIconSize(QSize(232,131));
        card->setMinimumSize(248,164);card->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        card->setCheckable(true);card->setAutoRaise(false);
        card->setStyleSheet("QToolButton { padding: 7px; border: 1px solid palette(mid); border-radius: 5px; background: palette(button); } QToolButton:hover { border: 1px solid palette(highlight); } QToolButton:checked { border: 2px solid palette(highlight); background: palette(alternate-base); }");
        const bool valid=i<previews.size()&&!previews[i].isNull();
        if(valid)card->setIcon(QIcon(QPixmap::fromImage(previews[i])));
        else{card->setEnabled(false);card->setToolTip("Preview could not be rendered.");}
        cards->addButton(card,i);grid->addWidget(card,i/3,i%3);
        if(valid&&cards->checkedId()<0)card->setChecked(true);
    }
    auto *options=new QHBoxLayout;options->addWidget(new QLabel("Apply to"));
    mode=new QComboBox;
    mode->addItems({"My text and fonts (style only)","My text with the template font","Template sample text and font"});
    options->addWidget(mode,1);root->addLayout(options);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Cancel|QDialogButtonBox::Apply);
    apply=buttons->button(QDialogButtonBox::Apply);apply->setText("Apply template");apply->setDefault(true);
    apply->setEnabled(cards->checkedId()>=0);
    connect(cards,&QButtonGroup::idClicked,this,[this](int){apply->setEnabled(true);});
    connect(apply,&QPushButton::clicked,this,&QDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    root->addWidget(buttons);
}
int TemplateGallery::selected()const{return cards->checkedId();}
int TemplateGallery::textMode()const{return mode->currentIndex();}
bool TemplateGallery::checkControls(){
    if(cards->buttons().size()!=stylePresets().size()||selected()!=0||textMode()!=0)return false;
    for(int i=0;i<stylePresets().size();++i){
        auto *b=cards->button(i);
        if(!b||!b->isEnabled()||b->icon().isNull())return false;
        b->click();if(selected()!=i||!apply->isEnabled())return false;
    }
    mode->setCurrentIndex(2);if(textMode()!=2)return false;
    mode->setCurrentIndex(0);cards->button(0)->click();
    return true;
}

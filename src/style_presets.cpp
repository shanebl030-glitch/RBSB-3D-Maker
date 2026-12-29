#include "style_presets.h"
#include <QButtonGroup>
#include <QFontDatabase>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QScrollArea>
#include <QScrollBar>
#include <QPixmap>
#include <QIcon>
#include <QSizePolicy>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>
#include <QAbstractButton>
#include <algorithm>

QStringList surfaceFinishNames(){
    return {"Classic", "Studio metal", "Gradient", "Iridescent", "Gloss enamel", "Satin metal", "Matte",
            "Polished gold", "Polished silver", "Chrome", "Brushed metal", "Glass"};
}
QString presetCategory(const StylePreset &p){
    switch(p.look.finish){
    case SurfaceFinish::StudioMetal:case SurfaceFinish::SatinMetal:return "Metals";
    case SurfaceFinish::Gradient:return "Gradients";
    case SurfaceFinish::Iridescent:return "Iridescent";
    case SurfaceFinish::Gloss:return "Enamel";
    default:return "Classic";
    }
}
const QList<StylePreset> &stylePresets(){
    using F=SurfaceFinish;
    static const QList<StylePreset> presets=[](){
        QList<StylePreset> list{
        {"Mirror steel","STEEL","DejaVu Sans",true,false,17,2,25,{10,-20,10},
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
            {QColor("#7556f2"),QColor("#342077"),QColor("#f4aaff"),QColor("#6133b0"),QColor("#110d29"),QColor("#38b7ec"),F::Gloss}},
        {"Platinum","PLATINUM","DejaVu Sans",true,false,16,2,24,{9,-19,0},
            {QColor("#e8eaf3"),QColor("#aab7ca"),QColor("#f8fbff"),QColor("#b4bcca"),QColor("#10141f"),QColor("#dfe6ff"),F::StudioMetal}},
        {"Ancient bronze","BRONZE","DejaVu Serif",true,false,26,4,30,{13,-28,0},
            {QColor("#c38f50"),QColor("#855621"),QColor("#e6b671"),QColor("#bc8747"),QColor("#19120a"),QColor("#ffe1b1"),F::StudioMetal}},
        {"Black titanium","TITAN","DejaVu Sans",true,true,28,2,28,{10,25,-4},
            {QColor("#6c7786"),QColor("#343e4a"),QColor("#b4c7dd"),QColor("#778696"),QColor("#070a0f"),QColor("#bed9f0"),F::StudioMetal}},
        {"Emerald metal","JADE","DejaVu Serif",true,false,20,2,24,{12,-18,5},
            {QColor("#37b88a"),QColor("#176447"),QColor("#8cf7c5"),QColor("#289775"),QColor("#071a14"),QColor("#cbffff"),F::StudioMetal}},
        {"Sapphire metal","AZURE","DejaVu Sans",true,false,25,2,26,{11,-24,0},
            {QColor("#568fff"),QColor("#2853a8"),QColor("#b1d8ff"),QColor("#4787db"),QColor("#081123"),QColor("#e4faff"),F::StudioMetal}},
        {"Sunset","SUNSET","DejaVu Sans",true,true,25,2,16,{10,23,4},
            {QColor("#ff5a7e"),QColor("#712b64"),QColor("#ffc69b"),QColor("#e54585"),QColor("#251025"),QColor("#ffd05b"),F::Gradient}},
        {"Deep ocean","OCEAN","DejaVu Sans",true,false,27,1,16,{15,-21,0},
            {QColor("#56d9ef"),QColor("#174285"),QColor("#90f1f5"),QColor("#258cb9"),QColor("#08192e"),QColor("#2366ce"),F::Gradient}},
        {"Lime flash","FLASH","DejaVu Sans",true,true,25,1,13,{10,25,9},
            {QColor("#f5ff65"),QColor("#1f7548"),QColor("#dbff99"),QColor("#8cc23c"),QColor("#0a2014"),QColor("#32d874"),F::Gradient}},
        {"Ember","EMBER","DejaVu Serif",true,false,24,2,23,{9,-18,0},
            {QColor("#fff2a0"),QColor("#771d19"),QColor("#ff8b2a"),QColor("#c43215"),QColor("#230c09"),QColor("#c21d0c"),F::Gradient}},
        {"Arctic sky","ARCTIC","DejaVu Sans",true,false,19,1,12,{10,-15,0},
            {QColor("#f3fcff"),QColor("#3e7393"),QColor("#cbeaff"),QColor("#78a3c6"),QColor("#101f2b"),QColor("#77bde8"),F::Gradient}},
        {"Aurora","AURORA","DejaVu Sans",true,false,25,2,26,{12,-24,0},
            {QColor("#4861b6"),QColor("#3769a2"),QColor("#b9fbff"),QColor("#5868ce"),QColor("#090f2b"),QColor("#8bffcc"),F::Iridescent}},
        {"Opal","OPAL","DejaVu Serif",true,false,19,2,26,{12,-18,0},
            {QColor("#a8b8b6"),QColor("#8e93af"),QColor("#f7f8e2"),QColor("#8bb7b5"),QColor("#20212c"),QColor("#f3b9e4"),F::Iridescent}},
        {"Midnight spectrum","NOVA","DejaVu Sans",true,true,32,2,25,{7,20,-5},
            {QColor("#2d315b"),QColor("#48508f"),QColor("#c5b3ff"),QColor("#373459"),QColor("#070918"),QColor("#a1d8ef"),F::Iridescent}},
        {"Candy enamel","CANDY","DejaVu Sans",true,false,22,2,30,{12,-18,3},
            {QColor("#ff6fbb"),QColor("#ad346d"),QColor("#ffe1f2"),QColor("#f477bf"),QColor("#311225"),QColor("#ff9e64"),F::Gloss}},
        {"Racing red","RACE","DejaVu Sans",true,true,34,1,15,{13,28,4},
            {QColor("#f23438"),QColor("#54141b"),QColor("#ffd1c5"),QColor("#e93830"),QColor("#190d15"),QColor("#a0050f"),F::Gloss}},
        {"Porcelain","IVORY","DejaVu Serif",true,false,19,2,26,{8,-16,0},
            {QColor("#fff3df"),QColor("#c6afa2"),QColor("#fff7f4"),QColor("#efdecb"),QColor("#292423"),QColor("#e3d6c6"),F::Gloss}},
        {"Sandstone","STONE","DejaVu Serif",true,false,30,1,18,{17,-26,0},
            {QColor("#d6ba91"),QColor("#876f51"),QColor("#cdb28e"),QColor("#c9ac86"),QColor("#24201d"),QColor("#d5b98f"),F::Classic}},
        {"Graphite","GRAPHITE","DejaVu Sans",true,false,28,1,16,{14,25,0},
            {QColor("#a3a9ad"),QColor("#494f55"),QColor("#d0d5d7"),QColor("#838b92"),QColor("#0d1419"),QColor("#a3b0b8"),F::Classic}}
        };
        // Give the new styles their own studio lighting; the original six
        // retain the familiar neutral rig.
        for(int i=6;i<list.size();++i){
            auto &r=list[i].lighting;
            r.lights[0].azimuth=-28;r.lights[0].elevation=33;r.lights[0].intensity=.72f;
            r.lights[1].azimuth=57;r.lights[1].elevation=-19;r.lights[1].intensity=.32f;
            r.lights[2].enabled=true;r.lights[2].intensity=.18f;
            r.lights[2].colour=(i%3==0)?QColor("#ffe1ba"):(i%3==1)?QColor("#a1d6ff"):QColor("#edc6ff");
            r.ambient=.20f;
        }
        // A satin gold face and polished bronze edge are separate materials,
        // rather than the uniform full-face mirror finish.
        const auto families=QFontDatabase::families();
        auto available=[&](const QString &wanted,const QString &fallback){
            return families.contains(wanted,Qt::CaseInsensitive)?wanted:fallback;
        };
        StylePreset heritage{"RBSB Heritage Gold","RBSB\nRespect Between Solid Brothers",
            available("Comic Sans MS","DejaVu Sans"),true,false,15,2,20,{9,-22,0},
            {QColor("#d1c963"),QColor("#99602d"),QColor("#ab7438"),QColor("#d1c963"),QColor("#000000"),QColor("#c5bd66"),F::SatinMetal}};
        heritage.subtitleFamily=available("Cooper Black","DejaVu Serif");
        heritage.subtitleSize=17;heritage.lineSpacing=91;
        heritage.lighting.lights[0]={-32.f,38.f,.86f,QColor("#fff2d8"),true};
        heritage.lighting.lights[1]={35.f,-12.f,.26f,QColor("#fff5b5"),true};
        heritage.lighting.lights[2]={135.f,37.f,.28f,QColor("#ffdfb4"),true};
        heritage.lighting.ambient=.27f;
        list.append(heritage);
        return list;
    }();
    return presets;
}
QFont presetFont(const StylePreset &p){
    QFont f(p.family,12);f.setBold(p.bold);f.setItalic(p.italic);return f;
}
std::vector<TextStyleRun> presetRuns(const StylePreset &p){
    if(p.subtitleFamily.isEmpty())return {};
    const int newline=int(p.sample.indexOf('\n'));
    if(newline<0)return {};
    std::vector<TextStyleRun> runs{{0,newline+1,p.family,100,p.bold,p.italic},
            {newline+1,int(p.sample.size())-newline-1,p.subtitleFamily,p.subtitleSize,true,false}};
    // Keep the main headline thick and rounded, while the small slogan has
    // its own proportionate depth and bevel rather than restricting both.
    runs[0].part.depth=18;runs[0].part.width=20;
    runs[1].part.depth=4;runs[1].part.width=4;
    return runs;
}
MeshOptions presetMesh(const StylePreset &p){
    MeshOptions m;m.depth=p.depth/100.f;m.profile=p.profile;m.bevelWidth=p.width/1000.f;
    m.quality=MeshQuality::High;m.lineSpacing=p.lineSpacing;m.runs=presetRuns(p);
    return m;
}
TemplateGallery::TemplateGallery(QWidget *parent,const QList<QImage> &previews):QDialog(parent){
    setWindowTitle("Choose a template");setModal(true);
    auto *root=new QVBoxLayout(this);root->setContentsMargins(20,18,20,18);root->setSpacing(14);
    auto *heading=new QLabel("Templates");QFont title=heading->font();title.setPointSize(title.pointSize()+6);title.setBold(true);heading->setFont(title);root->addWidget(heading);
    auto *filters=new QHBoxLayout;search=new QLineEdit;search->setPlaceholderText("Search templates…");
    search->setClearButtonEnabled(true);search->setAccessibleName("Search templates");
    category=new QComboBox;category->addItems({"All styles","Metals","Gradients","Iridescent","Enamel","Classic"});
    count=new QLabel;filters->addWidget(search,1);filters->addWidget(category);filters->addWidget(count);
    root->addLayout(filters);
    scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);
    auto *contents=new QWidget;grid=new QGridLayout(contents);grid->setSpacing(10);
    grid->setContentsMargins(0,0,2,0);grid->setAlignment(Qt::AlignTop);
    scroll->setWidget(contents);scroll->setMinimumHeight(350);root->addWidget(scroll,1);
    empty=new QLabel("No matching templates");empty->setAlignment(Qt::AlignCenter);empty->hide();root->addWidget(empty);
    cards=new QButtonGroup(this);cards->setExclusive(true);
    const auto &presets=stylePresets();
    for(int i=0;i<presets.size();++i){
        auto *card=new QToolButton;card->setText(presets[i].name);
        card->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);card->setIconSize(QSize(232,131));
        card->setMinimumSize(248,164);card->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        card->setCheckable(true);card->setAutoRaise(false);
        card->setStyleSheet("QToolButton { padding: 7px; border: 1px solid palette(mid); border-radius: 5px; background: palette(button); } QToolButton:hover { border: 1px solid palette(text); } QToolButton:checked { border: 2px solid palette(highlight); background: palette(alternate-base); }");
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
    connect(search,&QLineEdit::textChanged,this,[this]{filter();});
    connect(category,&QComboBox::currentIndexChanged,this,[this]{filter();});
    resize(850,680);filter();
}
void TemplateGallery::filter(){
    const auto &presets=stylePresets();int first=-1,n=0;bool selectedVisible=false;
    const QString query=search->text().trimmed();
    const QString group=category->currentText();
    for(int i=0;i<presets.size();++i){
        auto *card=cards->button(i);grid->removeWidget(card);
        const auto &p=presets[i];const auto type=presetCategory(p);
        const bool show=(category->currentIndex()==0||type==group)&&
            (query.isEmpty()||p.name.contains(query,Qt::CaseInsensitive)||p.sample.contains(query,Qt::CaseInsensitive)||type.contains(query,Qt::CaseInsensitive));
        card->setVisible(show);
        if(show){
            grid->addWidget(card,n/3,n%3);++n;
            if(card->isEnabled()&&first<0)first=i;
            if(i==cards->checkedId()&&card->isEnabled())selectedVisible=true;
        }
    }
    visibleCount=n;count->setText(QString("%1 / %2").arg(n).arg(presets.size()));
    if(!selectedVisible){
        if(first>=0)cards->button(first)->setChecked(true);
        else if(auto *checked=cards->checkedButton()){
            cards->setExclusive(false);checked->setChecked(false);cards->setExclusive(true);
        }
    }
    apply->setEnabled(cards->checkedId()>=0&&n>0);empty->setVisible(n==0);
    scroll->verticalScrollBar()->setValue(0);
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
    category->setCurrentText("Metals");
    if(visibleCount<5||selected()<0||presetCategory(stylePresets()[selected()])!="Metals")return false;
    search->setText("Royal gold");if(visibleCount!=1||selected()!=1)return false;
    search->setText("RBSB Heritage Gold");if(visibleCount!=1||selected()!=stylePresets().size()-1)return false;
    search->setText("no-such-template-zz");if(visibleCount!=0||apply->isEnabled()||selected()!=-1)return false;
    search->clear();category->setCurrentIndex(0);if(visibleCount!=stylePresets().size())return false;
    mode->setCurrentIndex(2);if(textMode()!=2)return false;
    mode->setCurrentIndex(0);cards->button(0)->click();
    return true;
}

#include "help_center.h"
#include "app_info.h"
#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QEvent>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTextBrowser>
#include <QTextBlock>
#include <QTextFragment>
#include <QTextList>
#include <QPalette>
#include <QTextCursor>
#include <QTextDocument>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

HelpCenter::HelpCenter(QWidget *parent):QDialog(parent){
    setObjectName("helpCenter");
    setWindowTitle("RBSB 3D Text Maker — Help Centre");
    setWindowModality(Qt::NonModal);
    setAttribute(Qt::WA_DeleteOnClose,false);
    resize(1080,720);
    setMinimumSize(570,400);
    QFile file(":/help/topics.json");
    if(file.open(QIODevice::ReadOnly)){
        const auto doc=QJsonDocument::fromJson(file.readAll());
        for(const auto &value:doc.array()){
            const auto o=value.toObject();
            topics.append(Topic{o.value("id").toString(),o.value("category").toString(),
                o.value("title").toString(),o.value("keywords").toString(),o.value("body").toString().replace("{version}",AppVersion).replace("{credit}",CreatorCredit)});
        }
    }
    auto *layout=new QVBoxLayout(this);
    auto *heading=new QLabel("Help Centre");
    auto font=heading->font();font.setPointSize(font.pointSize()+7);font.setBold(true);heading->setFont(font);
    layout->addWidget(heading);
    auto *toolbar=new QHBoxLayout;
    back=new QPushButton("‹ Back");forward=new QPushButton("Forward ›");
    back->setObjectName("helpBack");forward->setObjectName("helpForward");
    auto *home=new QPushButton("Home");home->setObjectName("helpHome");
    for(auto *button:{back,forward,home}){
        button->setAutoDefault(false);toolbar->addWidget(button);
    }
    search=new QLineEdit;search->setObjectName("helpSearch");
    search->setPlaceholderText("Search help topics…");
    search->setAccessibleName("Search help topics");
    search->setClearButtonEnabled(true);
    toolbar->addSpacing(12);toolbar->addWidget(search,1);
    layout->addLayout(toolbar);
    auto *split=new QSplitter(Qt::Horizontal);
    tree=new QTreeWidget;tree->setObjectName("helpTopics");
    tree->setHeaderHidden(true);tree->setAccessibleName("Help categories and topics");
    tree->setWordWrap(true);tree->setTextElideMode(Qt::ElideNone);
    tree->setMinimumWidth(165);tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    browser=new QTextBrowser;browser->setObjectName("helpArticle");
    browser->setAccessibleName("Help article");browser->setOpenLinks(false);browser->setOpenExternalLinks(false);
    auto articleFont=browser->font();
    articleFont.setPointSize(qMax(11,articleFont.pointSize()));
    browser->setFont(articleFont);
    browser->document()->setDocumentMargin(20);
    split->addWidget(tree);split->addWidget(browser);
    split->setStretchFactor(0,0);split->setStretchFactor(1,1);split->setSizes({350,690});
    layout->addWidget(split,1);
    auto *footer=new QHBoxLayout;
    count=new QLabel;count->setObjectName("helpResultCount");footer->addWidget(count);
    footer->addStretch();
    auto *credit=new QLabel(CreatorCredit);credit->setObjectName("creatorCredit");footer->addWidget(credit);footer->addSpacing(18);
    auto *offline=new QLabel("Offline help · F1 / Ctrl+F");footer->addWidget(offline);
    auto *close=new QPushButton("Close");close->setAutoDefault(false);footer->addWidget(close);layout->addLayout(footer);
    connect(close,&QPushButton::clicked,this,&QDialog::close);
    connect(home,&QPushButton::clicked,this,[this]{openTopic("welcome");});
    connect(back,&QPushButton::clicked,this,[this]{travel(-1);});
    connect(forward,&QPushButton::clicked,this,[this]{travel(1);});
    connect(search,&QLineEdit::textChanged,this,[this]{rebuild();});
    connect(tree,&QTreeWidget::currentItemChanged,this,[this](QTreeWidgetItem *item){
        if(item){const auto id=item->data(0,Qt::UserRole).toString();if(!id.isEmpty())display(id,true);}
    });
    connect(browser,&QTextBrowser::anchorClicked,this,[this](const QUrl &url){follow(url);});
    auto *find=new QShortcut(QKeySequence("Ctrl+F"),this);
    connect(find,&QShortcut::activated,this,[this]{search->setFocus();search->selectAll();});
    openTopic("welcome");
}

const HelpCenter::Topic *HelpCenter::findTopic(const QString &id)const{
    for(const auto &topic:topics)if(topic.id==id)return &topic;
    return nullptr;
}
bool HelpCenter::matches(const Topic &topic)const{
    const auto query=search->text().trimmed();
    if(query.isEmpty())return true;
    const auto haystack=(topic.title+" "+topic.category+" "+topic.keywords+" "+topic.body).toCaseFolded();
    for(const auto &word:query.toCaseFolded().split(QRegularExpression("\\s+"),Qt::SkipEmptyParts))
        if(!haystack.contains(word))return false;
    return true;
}
void HelpCenter::rebuild(){
    const QSignalBlocker blocked(tree);
    tree->clear();
    QTreeWidgetItem *selected=nullptr,*first=nullptr,*category=nullptr;
    QString lastCategory;
    int results=0;
    for(const auto &topic:topics){
        if(!matches(topic))continue;
        if(!category||lastCategory!=topic.category){
            category=new QTreeWidgetItem(tree,QStringList{topic.category});
            category->setFlags(category->flags()&~Qt::ItemIsSelectable);
            auto font=category->font(0);font.setBold(true);category->setFont(0,font);
            lastCategory=topic.category;
        }
        auto *item=new QTreeWidgetItem(category,QStringList{topic.title});
        item->setData(0,Qt::UserRole,topic.id);item->setToolTip(0,topic.title);
        if(!first)first=item;
        if(topic.id==current)selected=item;
        ++results;
    }
    tree->expandAll();
    count->setText(search->text().trimmed().isEmpty()
        ?QString("%1 help topics").arg(results)
        :QString("%1 matching topics").arg(results));
    if(!first){
        browser->setMarkdown(topics.isEmpty()?"# Help unavailable\n\nThe bundled help data could not be loaded. Reinstall RBSB 3D Text Maker.":"# No matching topics\n\nTry a shorter term such as **SVG**, **3MF**, **texture**, or **animation**. Clear the search to view all topics.");
        updateButtons();return;
    }
    if(!selected)selected=first;
    tree->setCurrentItem(selected);tree->scrollToItem(selected);
    display(selected->data(0,Qt::UserRole).toString(),current!=selected->data(0,Qt::UserRole).toString());
}
void HelpCenter::display(const QString &id,bool record){
    const auto *topic=findTopic(id);
    if(!topic)return;
    current=id;
    if(record&&(historyIndex<0||history.value(historyIndex)!=id)){
        while(history.size()>historyIndex+1)history.removeLast();
        history.append(id);historyIndex=history.size()-1;
    }
    browser->setMarkdown("# "+topic->title+"\n\n"+topic->body);
    styleArticle();
    browser->moveCursor(QTextCursor::Start);
    updateButtons();
}
void HelpCenter::changeEvent(QEvent *event){
    QDialog::changeEvent(event);
    if(browser&&event->type()==QEvent::PaletteChange)styleArticle();
}
void HelpCenter::styleArticle(){
    // Markdown anchors have a fixed blue foreground in some Qt versions.
    // Use a high-contrast theme-aware colour rather than relying on that default.
    const bool dark=QApplication::palette().color(QPalette::Base).lightness()<128;
    const QColor linkColour(dark?"#65d8ef":"#005b9b");
    QVector<QPair<int,int>> anchors;
    for(auto block=browser->document()->begin();block.isValid();block=block.next()){
        for(auto it=block.begin();!it.atEnd();++it){
            const auto fragment=it.fragment();
            if(fragment.isValid()&&fragment.charFormat().isAnchor())
                anchors.append({fragment.position(),fragment.length()});
        }
        QTextCursor blockCursor(block);
        auto format=block.blockFormat();
        format.setBottomMargin(block.textList()?3:8);
        blockCursor.setBlockFormat(format);
    }
    for(const auto &span:anchors){
        QTextCursor cursor(browser->document());
        cursor.setPosition(span.first);
        cursor.setPosition(span.first+span.second,QTextCursor::KeepAnchor);
        QTextCharFormat format;format.setForeground(linkColour);format.setFontUnderline(true);
        cursor.mergeCharFormat(format);
    }
}
void HelpCenter::openTopic(const QString &id){
    if(!findTopic(id)){rebuild();return;}
    current=id;
    {const QSignalBlocker blocked(search);search->clear();}
    display(id,true);rebuild();
}
void HelpCenter::travel(int delta){
    const int target=historyIndex+delta;
    if(target<0||target>=history.size())return;
    historyIndex=target;current=history.at(target);
    {const QSignalBlocker blocked(search);search->clear();}
    rebuild();updateButtons();
}
void HelpCenter::follow(const QUrl &url){
    if(url.scheme()=="help")openTopic(url.path());
}
void HelpCenter::updateButtons(){
    back->setEnabled(historyIndex>0);
    forward->setEnabled(historyIndex>=0&&historyIndex+1<history.size());
}
int HelpCenter::selfTest(const QString &folder){
    HelpCenter h;
    auto fail=[](const QString &message){qCritical()<<"Help Centre test failed:"<<message;return 1;};
    QSet<QString> ids,categories;
    const QRegularExpression links(R"(\]\(help:([a-z0-9-]+)\))");
    for(const auto &topic:h.topics){
        if(topic.id.isEmpty()||topic.title.isEmpty()||topic.category.isEmpty()||topic.body.isEmpty()||ids.contains(topic.id))
            return fail("invalid or duplicate topic");
        ids.insert(topic.id);categories.insert(topic.category);
    }
    if(ids.size()<25||categories.size()<9)return fail("incomplete catalogue");
    for(const auto &topic:h.topics){
        auto matches=links.globalMatch(topic.body);
        while(matches.hasNext())if(!ids.contains(matches.next().captured(1)))return fail("invalid internal link");
    }
    for(const auto &query:QStringList{"3MF","slicer","Blender","Ctrl+Shift+M","bevel","SVG","texture","animation","fixed artwork size"}){
        h.search->setText(query);
        if(!h.tree->topLevelItemCount()||!h.findTopic(h.current)||!h.matches(*h.findTopic(h.current)))
            return fail("search "+query);
    }
    h.search->setText("xyzzy-no-topic-123");
    if(h.tree->topLevelItemCount()!=0||!h.browser->toPlainText().contains("No matching topics"))return fail("empty search");
    h.search->clear();
    if(h.tree->topLevelItemCount()!=categories.size())return fail("clear filter");
    h.openTopic("welcome");
    bool foundPrintingLink=false;
    for(auto block=h.browser->document()->begin();block.isValid();block=block.next()){
        for(auto it=block.begin();!it.atEnd();++it){
            const auto format=it.fragment().charFormat();
            if(format.isAnchor()&&format.anchorHref()=="help:printing"&&format.foreground().color()==QColor("#65d8ef"))
                foundPrintingLink=true;
        }
    }
    if(!foundPrintingLink)return fail("markdown link or dark-theme contrast");
    h.follow(QUrl("help:printing"));
    if(h.current!="printing"||!h.browser->toPlainText().contains("slicer"))return fail("internal link");
    h.back->click();if(h.current!="welcome")return fail("back");
    h.forward->click();if(h.current!="printing")return fail("forward");
    h.openTopic("shortcuts");
    if(!h.browser->toPlainText().contains("Ctrl+Shift+M"))return fail("shortcut reference");
    h.show();QApplication::processEvents();
    if(!folder.isEmpty()){
        if(!QDir().mkpath(folder))return fail("artifact folder");
        h.openTopic("printing");QApplication::processEvents();
        if(!h.grab().save(QDir(folder).filePath("help-printing.png")))return fail("printing screenshot");
        h.search->setText("SVG");h.openTopic("svg-transform");h.search->setText("SVG");QApplication::processEvents();
        if(!h.grab().save(QDir(folder).filePath("help-search.png")))return fail("search screenshot");
    }
    qInfo()<<"Help Centre tests passed:"<<ids.size()<<"topics,"<<categories.size()<<"categories; search, links, navigation and shortcuts.";
    return 0;
}

#pragma once
#include <QListWidget>
#include <QToolButton>
#include <functional>

// A list whose rows can be dragged to a new place. It never changes its own
// rows: `moved` is asked to, so that the production stays the only source.
class ReorderList:public QListWidget {
public:
    enum Role { Name=Qt::UserRole,Visible,Locked,Detail,Transition,Milliseconds };
    std::function<void(int from,int to)> moved;
    explicit ReorderList(QWidget *parent=nullptr);
    void cancelDrag();
protected:
    virtual bool movable(int)const{return true;}
    bool along()const{return flow()==LeftToRight;}
    void mousePressEvent(QMouseEvent *e)override;
    void mouseMoveEvent(QMouseEvent *e)override;
    void mouseReleaseEvent(QMouseEvent *e)override;
    void mouseDoubleClickEvent(QMouseEvent *e)override;
    void keyPressEvent(QKeyEvent *e)override;
    void focusOutEvent(QFocusEvent *e)override;
    void paintEvent(QPaintEvent *e)override;
private:
    int from=-1,gap=-1;QPoint start; // gap: the place between rows, from 0 to count()
    int gapAt(QPoint at)const;
};
// Layers of a scene, with an eye and a padlock on each row.
class LayerList final:public ReorderList {
public:
    std::function<void(int row)> toggleVisible,toggleLocked;
    explicit LayerList(QWidget *parent=nullptr);
    void setLayer(int row,const QString &name,bool visible,bool locked);
protected:
    bool movable(int row)const override{return !item(row)->data(Locked).toBool();}
    void mousePressEvent(QMouseEvent *e)override;
    bool viewportEvent(QEvent *e)override;
};
// Scenes from left to right, each about as wide as it is long in time.
class SceneStrip final:public ReorderList {
    int shownRow=-1;double shownPart=0;bool playing=false;
    void arrange();
public:
    static constexpr int CardHeight=74;
    explicit SceneStrip(QWidget *parent=nullptr);
    void setScene(int row,const QString &name,const QString &detail,const QString &transition,const QString &transitionName,int milliseconds);
    void finish(){arrange();}
    // Where the preview is: a part from 0 to 1 of scene `row`.
    void setPosition(int row,double part,bool isPlaying);
    int highlighted()const{return playing?shownRow:currentRow();}
    int positionRow()const{return shownRow;}
    double position()const{return shownPart;}
    static QSize pictureSize(){return {106,60};}
protected:
    void resizeEvent(QResizeEvent *e)override;
    void wheelEvent(QWheelEvent *e)override;
};
// A heading that folds its contents away. The choice is remembered.
class Section final:public QWidget {
    QToolButton *header;QWidget *body;QString title;
    void showTitle();
public:
    Section(const QString &id,const QString &heading,bool open,QWidget *parent=nullptr);
    QWidget *contents(){return body;}
    void setTitle(const QString &text){title=text;showTitle();}
    void open(){header->setChecked(true);}
protected:
    void resizeEvent(QResizeEvent *e)override;
};

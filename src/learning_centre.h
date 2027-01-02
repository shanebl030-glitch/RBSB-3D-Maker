#pragma once
#include "practice.h"
#include <QDialog>
#include <QFrame>
#include <functional>
class QLabel;class QPushButton;

// The list of lessons, with what has been finished.
class LearningCentre final:public QDialog {
public:
    LearningCentre(QWidget *parent,Practice::Session *session,std::function<void()> help);
private:
    struct Row { QString id;QFrame *frame;QLabel *state;QPushButton *start; };
    Practice::Session *session;QVector<Row> rows;QLabel *message,*count;QPushButton *stop;
    void refresh();
};
// Asks once, in a corner of the window, without stopping anything.
class LessonOffer final:public QFrame {
public:
    LessonOffer(QWidget *parent,std::function<void()> start,std::function<void()> all);
private:
    void place();
    bool eventFilter(QObject *,QEvent *)override;
};

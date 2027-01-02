#pragma once
#include "practice.h"
#include <QDialog>
#include <QFrame>
#include <functional>
class QComboBox;class QLabel;class QLineEdit;class QPushButton;

// The list of lessons by category, with what has been finished, and a search.
class LearningCentre final:public QDialog {
public:
    LearningCentre(QWidget *parent,Practice::Session *session,std::function<void()> help);
private:
    struct Row { QString id;QFrame *frame;QLabel *state;QPushButton *start; };
    struct Heading { QString area;QLabel *label; };
    Practice::Session *session;QVector<Row> rows;QVector<Heading> headings;QLabel *message,*count;QPushButton *stop;
    QLineEdit *search;QComboBox *category;QWidget *none;
    void refresh();
    void filter();
};
// Asks once, in a corner of the window, without stopping anything.
class LessonOffer final:public QFrame {
public:
    LessonOffer(QWidget *parent,std::function<void()> start,std::function<void()> all);
private:
    void place();
    bool eventFilter(QObject *,QEvent *)override;
};

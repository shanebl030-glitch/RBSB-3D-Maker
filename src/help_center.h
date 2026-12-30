#pragma once
#include <QDialog>
#include <QStringList>
#include <QVector>
class QLineEdit;
class QTreeWidget;
class QTextBrowser;
class QPushButton;
class QLabel;
class QUrl;

class HelpCenter final : public QDialog {
public:
    explicit HelpCenter(QWidget *parent=nullptr);
    void openTopic(const QString &id);
    static int selfTest(const QString &folder={});
protected:
    void changeEvent(QEvent *event) override;
private:
    void styleArticle();
    struct Topic { QString id, category, title, keywords, body; };
    QVector<Topic> topics;
    QString current;
    QStringList history;
    int historyIndex=-1;
    QLineEdit *search=nullptr;
    QTreeWidget *tree=nullptr;
    QTextBrowser *browser=nullptr;
    QPushButton *back=nullptr,*forward=nullptr;
    QLabel *count=nullptr;
    const Topic *findTopic(const QString &id) const;
    bool matches(const Topic &topic) const;
    void rebuild();
    void display(const QString &id, bool record);
    void travel(int delta);
    void follow(const QUrl &url);
    void updateButtons();
};

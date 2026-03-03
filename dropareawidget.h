#ifndef DROPAREAWIDGET_H
#define DROPAREAWIDGET_H

#include <QWidget>
#include <QTreeWidget>
#include <QMenu>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QList>
#include <QStringList>

enum UndoType { Drop, Delete, EditValue };

struct UndoAction
{
    UndoType type;
    QStringList texts;
    QString parentPath;
    int index = -1;
    QString oldValue;
    QString newValue;
};

class DropAreaWidget : public QWidget
{
    Q_OBJECT
public:
    explicit DropAreaWidget(QWidget *parent = nullptr);
    void saveDropState(const QStringList &texts, QTreeWidgetItem *parent, int index);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    QString getItemPath(QTreeWidgetItem *item);
    QTreeWidgetItem* getItemByPath(const QString &path);

private slots:
    void saveNodeValue();
    void deleteSelectedNode();
    void undoLastAction();

private:
    void saveEditState(QTreeWidgetItem *item, const QString &oldVal, const QString &newVal);
    void saveDeleteState(QTreeWidgetItem *item);

private:
    QTreeWidget *m_tree = nullptr;
    QMenu *m_menu = nullptr;
    QLineEdit *m_valueEdit = nullptr;
    QLabel *m_nodeNameLabel = nullptr;
    QPushButton *m_saveBtn = nullptr;
    QList<UndoAction> m_undoStack;
};

#endif // DROPAREAWIDGET_H

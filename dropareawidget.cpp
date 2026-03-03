#include "dropareawidget.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QMimeData>
#include <QDataStream>
#include <QMessageBox>
#include <QKeyEvent>
#include <QFrame>
#include <QAbstractItemView>
#include <QApplication>

// ===================== 内部工具函数 =====================
/**
 * @brief 从数据流中递归读取并构建树形节点（与拖拽端格式对应）
 * @param ds 包含节点数据的数据流
 * @return 构建好的节点（包含所有子节点）
 */
static QTreeWidgetItem *readItemFromStream(QDataStream &ds)
{
    // 读取节点文本 + 子节点数量
    QString text;
    int childCount;
    ds >> text >> childCount;

    // 创建新节点，第0列=名称，第1列=值（默认为空）
    QTreeWidgetItem *item = new QTreeWidgetItem;
    item->setText(0, text);
    item->setText(1, "");

    // 递归创建所有子节点
    for (int i = 0; i < childCount; ++i) {
        item->addChild(readItemFromStream(ds));
    }

    return item;
}

// ===================== 自定义接收拖放的 Tree 控件 =====================
/**
 * @brief 只接收拖入、禁止拖出的专用树控件
 * 用于接收左侧 dragdroptreewidget 拖过来的节点
 */
class DropTree : public QTreeWidget
{
public:
    explicit DropTree(QWidget *parent = nullptr)
        : QTreeWidget(parent)
    {
        setAcceptDrops(true);                // 允许接收拖放
        setDropIndicatorShown(true);         // 显示拖放插入位置提示线
        setDragDropMode(QAbstractItemView::DropOnly); // 只允许拖入，不允许拖出
    }

protected:
    /**
     * @brief 接收拖放数据的核心函数
     * @param parent 要插入到的父节点
     * @param index 插入位置索引
     * @param data 拖放携带的数据
     * @param action 拖放动作（复制/移动）
     * @return 是否处理成功
     */
    bool dropMimeData(QTreeWidgetItem *parent, int index, const QMimeData *data,
                      Qt::DropAction action) override
    {
        Q_UNUSED(action); // 本项目只使用复制，无需处理action

        // 只接收我们自定义的树形节点格式
        if (!data->hasFormat("application/x-treewidget-items"))
            return false;

        // 读取数据流
        QByteArray ba = data->data("application/x-treewidget-items");
        QDataStream ds(ba);

        // 读取拖放的节点数量
        int count = 0;
        ds >> count;

        QStringList texts;          // 记录节点名，用于撤销
        int insertIndex = index;    // 插入位置
        QTreeWidgetItem *dropParent = parent;

        // 循环创建所有拖入的节点
        for (int i = 0; i < count; ++i) {
            QTreeWidgetItem *item = readItemFromStream(ds);
            texts << item->text(0);

            // 插入到对应位置
            if (dropParent)
                dropParent->insertChild(insertIndex++, item);
            else
                insertTopLevelItem(insertIndex++, item);
        }

        // 通知父窗口保存撤销状态
        auto *owner = qobject_cast<DropAreaWidget*>(this->parentWidget());
        if (owner) {
            owner->saveDropState(texts, dropParent, index);
        }

        return true;
    }

    /**
     * @brief 声明支持接收的MIME数据类型
     */
    QStringList mimeTypes() const override
    {
        return { "application/x-treewidget-items" };
    }
};

// ===================== 主界面：拖放区域控件 =====================
/**
 * @brief 构造函数：初始化界面、布局、右键菜单、信号槽
 */
DropAreaWidget::DropAreaWidget(QWidget *parent)
    : QWidget(parent)
{
    // 设置控件样式：虚线边框 + 灰色背景
    setStyleSheet(R"(
        DropAreaWidget {
            border: 2px dashed #666;
            background-color: #f8f8f8;
        }
    )");

    // 主布局：左右结构
    QHBoxLayout *mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(20, 20, 20, 20);
    mainLayout->setSpacing(15);

    // ===================== 左侧：树形拖放区域 =====================
    QVBoxLayout *dropLayout = new QVBoxLayout;
    QLabel *title = new QLabel("拖放区域（节点 | 值）");
    title->setAlignment(Qt::AlignCenter);
    dropLayout->addWidget(title);

    // 创建接收拖放的树（2列：节点名 + 值）
    m_tree = new DropTree;
    m_tree->setColumnCount(2);
    m_tree->setHeaderLabels({"节点","值"});
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection); // 支持多选
    dropLayout->addWidget(m_tree);
    mainLayout->addLayout(dropLayout, 7); // 占70%宽度

    // ===================== 右侧：值编辑区域 =====================
    QVBoxLayout *valueLayout = new QVBoxLayout;
    valueLayout->addWidget(new QLabel("<b>节点值设置</b>"));

    // 分隔线
    QFrame *line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    valueLayout->addWidget(line);

    // 当前节点显示
    valueLayout->addWidget(new QLabel("当前节点："));
    m_nodeNameLabel = new QLabel("未选中节点");
    valueLayout->addWidget(m_nodeNameLabel);

    // 值编辑框
    valueLayout->addWidget(new QLabel("设置值："));
    m_valueEdit = new QLineEdit;
    valueLayout->addWidget(m_valueEdit);

    // 保存按钮
    m_saveBtn = new QPushButton("保存值");
    valueLayout->addWidget(m_saveBtn);
    valueLayout->addStretch(); // 占位弹簧
    mainLayout->addLayout(valueLayout, 3); // 占30%宽度

    // ===================== 右键菜单 =====================
    m_menu = new QMenu(this);
    QAction *delAction = new QAction("删除节点", this);
    connect(delAction, &QAction::triggered, this, &DropAreaWidget::deleteSelectedNode);
    m_menu->addAction(delAction);

    // 右键菜单触发
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QTreeWidget::customContextMenuRequested, [this](QPoint p) {
        auto item = m_tree->itemAt(p);
        if (item) {
            m_tree->setCurrentItem(item);                  // 设置当前节点
            m_nodeNameLabel->setText(item->text(0));       // 显示节点名
            m_valueEdit->setText(item->text(1));           // 加载节点当前值
            m_menu->exec(m_tree->mapToGlobal(p));          // 弹出菜单
        }
    });

    // 点击节点时，同步显示名称和值
    connect(m_tree, &QTreeWidget::itemClicked, [this](QTreeWidgetItem *item) {
        if (item) {
            m_nodeNameLabel->setText(item->text(0));
            m_valueEdit->setText(item->text(1));
        }
    });

    // 保存按钮点击 → 保存节点值
    connect(m_saveBtn, &QPushButton::clicked, this, &DropAreaWidget::saveNodeValue);

    // 安装全局事件过滤器，用于监听 Ctrl+Z 撤销
    QApplication::instance()->installEventFilter(this);
}

/**
 * @brief 全局事件过滤：监听 Ctrl+Z（撤销快捷键）
 */
bool DropAreaWidget::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress) {
        QKeyEvent *e = static_cast<QKeyEvent*>(event);
        if (e->matches(QKeySequence::Undo)) { // 匹配系统撤销快捷键
            undoLastAction();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

// ===================== 保存节点值 =====================
/**
 * @brief 将编辑框的值保存到当前选中节点
 */
void DropAreaWidget::saveNodeValue()
{
    auto item = m_tree->currentItem();
    if (!item) {
        QMessageBox::warning(this, "提示", "请先选中节点！");
        return;
    }

    QString oldVal = item->text(1);
    QString newVal = m_valueEdit->text().trimmed();

    // 值没变化，无需保存
    if (oldVal == newVal) return;

    // 保存撤销记录
    saveEditState(item, oldVal, newVal);
    // 更新节点第1列的值
    item->setText(1, newVal);
}

/**
 * @brief 记录“编辑值”操作，用于撤销
 */
void DropAreaWidget::saveEditState(QTreeWidgetItem *item, const QString &oldVal, const QString &newVal)
{
    UndoAction act;
    act.type = EditValue;
    act.parentPath = getItemPath(item); // 节点路径
    act.oldValue = oldVal;
    act.newValue = newVal;
    m_undoStack.append(act);
}

// ===================== 删除节点 =====================
/**
 * @brief 删除当前选中的节点
 */
void DropAreaWidget::deleteSelectedNode()
{
    auto item = m_tree->currentItem();
    if (!item) return;

    // 确认删除
    if (QMessageBox::question(this, "确认", "确认删除？") != QMessageBox::Yes)
        return;

    // 保存删除前状态（用于撤销）
    saveDeleteState(item);
    // 删除节点
    delete item;

    // 清空右侧编辑区
    m_nodeNameLabel->setText("未选中节点");
    m_valueEdit->clear();
}

/**
 * @brief 记录“删除节点”操作，用于撤销
 */
void DropAreaWidget::saveDeleteState(QTreeWidgetItem *item)
{
    UndoAction act;
    act.type = Delete;
    act.texts << item->text(0);
    act.parentPath = getItemPath(item->parent()); // 父节点路径
    // 记录节点在父节点中的位置
    act.index = item->parent() ? item->parent()->indexOfChild(item)
                               : m_tree->indexOfTopLevelItem(item);
    m_undoStack.append(act);
}

// ===================== 保存拖放操作（用于撤销） =====================
/**
 * @brief 记录拖放操作，方便撤销时删除对应节点
 */
void DropAreaWidget::saveDropState(const QStringList &texts, QTreeWidgetItem *parent, int index)
{
    UndoAction act;
    act.type = Drop;
    act.texts = texts;
    act.parentPath = getItemPath(parent);
    act.index = index;
    m_undoStack.append(act);
}

// ===================== 撤销最近一步操作 =====================
/**
 * @brief 撤销：支持撤销拖放、删除、编辑值
 */
void DropAreaWidget::undoLastAction()
{
    if (m_undoStack.isEmpty()) {
        QMessageBox::information(this, "提示", "无操作可撤销！");
        return;
    }

    // 取出最后一步操作并移除
    UndoAction act = m_undoStack.last();
    m_undoStack.pop_back();

    if (act.type == Drop) {
        // 撤销拖放：删除拖入的节点
        QTreeWidgetItem *parent = getItemByPath(act.parentPath);
        for (int i = 0; i < act.texts.size(); ++i) {
            if (parent)
                delete parent->takeChild(act.index + i);
            else
                delete m_tree->takeTopLevelItem(act.index + i);
        }
    }
    else if (act.type == Delete) {
        // 撤销删除：恢复节点到原来位置
        QTreeWidgetItem *parent = getItemByPath(act.parentPath);
        QTreeWidgetItem *item = new QTreeWidgetItem;
        item->setText(0, act.texts[0]);
        if (parent)
            parent->insertChild(act.index, item);
        else
            m_tree->insertTopLevelItem(act.index, item);
    }
    else if (act.type == EditValue) {
        // 撤销编辑：恢复旧值
        QTreeWidgetItem *item = getItemByPath(act.parentPath);
        if (item) {
            item->setText(1, act.oldValue);
            m_valueEdit->setText(act.oldValue);
        }
    }
}

// ===================== 工具函数：节点路径 =====================
/**
 * @brief 获取节点的路径字符串（如 MessageRoot/data/DataItem）
 * 用于唯一标识节点，方便撤销时定位
 */
QString DropAreaWidget::getItemPath(QTreeWidgetItem *item)
{
    if (!item) return "";
    QString path = item->text(0);
    while (item->parent()) {
        item = item->parent();
        path = item->text(0) + "/" + path;
    }
    return path;
}

/**
 * @brief 根据路径字符串反向查找节点
 */
QTreeWidgetItem* DropAreaWidget::getItemByPath(const QString &path)
{
    if (path.isEmpty()) return nullptr;
    QStringList parts = path.split('/');
    QTreeWidgetItem *cur = nullptr;

    // 查找顶层节点
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        if (m_tree->topLevelItem(i)->text(0) == parts[0]) {
            cur = m_tree->topLevelItem(i);
            break;
        }
    }
    if (!cur) return nullptr;

    // 递归查找子节点
    for (int i = 1; i < parts.size(); ++i) {
        bool found = false;
        for (int k = 0; k < cur->childCount(); ++k) {
            if (cur->child(k)->text(0) == parts[i]) {
                cur = cur->child(k);
                found = true;
                break;
            }
        }
        if (!found) return nullptr;
    }

    return cur;
}

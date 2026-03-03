#include "dragdroptreewidget.h"
#include <QMimeData>
#include <QDrag>
#include <QDataStream>
#include <QAbstractItemView>
#include <QDragMoveEvent>
#include <QDropEvent>

// 声明递归序列化节点的工具函数
static void copyItemToStream(QDataStream &ds, QTreeWidgetItem *item);

// ===================== 构造函数 =====================
/**
 * @brief 构造函数：初始化拖拽树的基本属性
 * @param parent 父控件
 */
dragdroptreewidget::dragdroptreewidget(QWidget* parent)
    : QTreeWidget(parent)
{
    setDragEnabled(true);                    // 启用拖拽功能
    setDropIndicatorShown(true);             // 显示拖拽位置提示线
    setSelectionMode(QAbstractItemView::ExtendedSelection); // 支持多选节点
    setDragDropMode(QAbstractItemView::DragOnly);          // 仅允许拖出，不接收拖入
    initTestData();                          // 初始化结构体字段树形数据
}

// ===================== 初始化树形结构（对应 MessageStruct 结构体） =====================
/**
 * @brief 构建与 MessageStruct 完全对应的字段树
 * 结构：MessageRoot -> id / name / data
 * data -> DataItem 字段 + byt + bit
 * byt -> BytItem 字段
 * bit -> BitItem 字段 + Message
 * Message -> BitMessageItem 字段
 */
void dragdroptreewidget::initTestData()
{
    setColumnCount(1);                       // 只显示1列：字段名
    setHeaderLabel("结构体字段树（可拖放）");  // 表头标题

    // -------------------- 根级字段 --------------------
    QTreeWidgetItem *item_id = new QTreeWidgetItem(this, {"id"});        // 消息ID
    QTreeWidgetItem *item_name = new QTreeWidgetItem(this, {"name"});    // 消息名称

    // -------------------- data 数组节点 --------------------
    QTreeWidgetItem *item_data = new QTreeWidgetItem(this, {"data"});

    // -------------------- DataItem 结构体字段 --------------------
    new QTreeWidgetItem(item_data, {"code"});
    new QTreeWidgetItem(item_data, {"name"});
    new QTreeWidgetItem(item_data, {"dataType"});
    new QTreeWidgetItem(item_data, {"start"});
    new QTreeWidgetItem(item_data, {"length"});
    new QTreeWidgetItem(item_data, {"switch_bytbit"});

    // -------------------- byt 数组节点 --------------------
    QTreeWidgetItem *bytNode = new QTreeWidgetItem(item_data, {"byt"});
    // BytItem 结构体字段
    new QTreeWidgetItem(bytNode, {"code"});
    new QTreeWidgetItem(bytNode, {"min"});
    new QTreeWidgetItem(bytNode, {"max"});
    new QTreeWidgetItem(bytNode, {"unit"});
    new QTreeWidgetItem(bytNode, {"Offset"});
    new QTreeWidgetItem(bytNode, {"factor"});
    new QTreeWidgetItem(bytNode, {"switch_result"});
    new QTreeWidgetItem(bytNode, {"result"});

    // -------------------- bit 数组节点 --------------------
    QTreeWidgetItem *bitNode = new QTreeWidgetItem(item_data, {"bit"});
    // BitItem 结构体字段
    new QTreeWidgetItem(bitNode, {"name"});
    new QTreeWidgetItem(bitNode, {"bit_start"});
    new QTreeWidgetItem(bitNode, {"bit_length"});

    // -------------------- Message 数组节点 --------------------
    QTreeWidgetItem *msgNode = new QTreeWidgetItem(bitNode, {"Message"});
    // BitMessageItem 结构体字段
    new QTreeWidgetItem(msgNode, {"code"});
    new QTreeWidgetItem(msgNode, {"min"});
    new QTreeWidgetItem(msgNode, {"max"});
    new QTreeWidgetItem(msgNode, {"unit"});
    new QTreeWidgetItem(msgNode, {"Offset"});
    new QTreeWidgetItem(msgNode, {"factor"});
    new QTreeWidgetItem(msgNode, {"switch_result"});
    new QTreeWidgetItem(msgNode, {"result"});

    expandAll(); // 默认展开所有节点，方便查看和拖拽
}

// ===================== 递归序列化节点到数据流 =====================
/**
 * @brief 递归将节点文本 + 子节点数量写入数据流
 * 用于拖拽时传输完整的节点结构
 * @param ds 数据输出流
 * @param item 当前要序列化的节点
 */
static void copyItemToStream(QDataStream &ds, QTreeWidgetItem *item)
{
    if (!item) return; // 空节点直接返回

    ds << item->text(0);              // 写入节点文本（字段名）
    ds << item->childCount();         // 写入子节点数量

    // 递归序列化所有子节点
    for (int i = 0; i < item->childCount(); ++i) {
        copyItemToStream(ds, item->child(i));
    }
}

// ===================== 开始拖拽（重写系统方法） =====================
/**
 * @brief 重写拖拽启动函数，实现多选节点拖拽
 * 将选中的节点序列化后放入 QMimeData 进行传输
 * @param supportedActions 支持的拖拽动作
 */
void dragdroptreewidget::startDrag(Qt::DropActions supportedActions)
{
    QList<QTreeWidgetItem*> items = selectedItems(); // 获取所有选中的节点
    if (items.isEmpty()) return;                     // 无选中节点则不执行拖拽

    QMimeData *mimeData = new QMimeData;             // 存储拖拽数据
    QByteArray data;                                 // 字节数组载体
    QDataStream stream(&data, QIODevice::WriteOnly); // 数据流

    // 先写入选中节点的总数量（支持多选）
    stream << items.size();

    // 遍历所有选中节点，递归序列化每个节点
    for (auto *item : items) {
        copyItemToStream(stream, item);
    }

    // 设置自定义 MIME 类型，与接收端匹配
    mimeData->setData("application/x-treewidget-items", data);

    // 创建拖拽对象并执行
    QDrag *drag = new QDrag(this);
    drag->setMimeData(mimeData);
    drag->exec(Qt::CopyAction); // 执行复制式拖拽
    delete drag;                // 拖拽完成后释放对象
}

// ===================== 拖拽移动事件 =====================
/**
 * @brief 拖拽经过时的事件
 * 直接接受事件，保证拖拽图标正常显示
 */
void dragdroptreewidget::dragMoveEvent(QDragMoveEvent *e)
{
    e->accept();
}

// ===================== 放下事件 =====================
/**
 * @brief 本控件只允许拖出，不允许拖入
 * 所以直接忽略放下操作
 */
void dragdroptreewidget::dropEvent(QDropEvent *e)
{
    e->ignore();
}

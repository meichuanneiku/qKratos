#ifndef QPROTOMESSAGE_H
#define QPROTOMESSAGE_H

#include <QByteArray>
#include <QSharedPointer>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>
#include <QtGlobal>

namespace google {
namespace protobuf {
class Message;
} // namespace protobuf
} // namespace google

class QProtoSchemaPrivate;

// QProtoMessage —— DynamicMessage 的 Qt 友好包装。
//
// 特点：
//   * 字段按名字（或字段号）读写，不需要编译期类型；
//   * typeName()/activeFieldNames()/toVariantMap() 直接服务于「入库」；
//   * 未设置的字段不会出现在 toVariantMap() 中，避免把默认值写进数据库；
//   * 生命周期独立于 QProtoSchema（内部共享描述符池/工厂）。
//
// QVariant 映射：
//   int32/sint32/sfixed32 -> int          uint32/fixed32 -> uint
//   int64/sint64/sfixed64 -> qlonglong    uint64/fixed64 -> qulonglong
//   float/double          -> double       bool            -> bool
//   string                -> QString      bytes           -> QByteArray
//   enum                  -> int（toVariantMap(true) 时为 QString 名称）
//   message               -> QVariantMap  repeated        -> QVariantList
//   map<K,V>              -> QVariantMap（键统一转成 QString）
class QProtoMessage
{
public:
    ~QProtoMessage();

    // 全限定类型名，如 "udp.UdpEnvelope"。
    QString typeName() const;

    // 按字段名或字段号赋值。返回 false 时 error 给出原因。
    bool setField(const QString &fieldName, const QVariant &value, QString *error = nullptr);

    // 按字段名或字段号取值；字段不存在返回无效 QVariant。
    QVariant getField(const QString &fieldName) const;

    // 该字段当前是否有值（proto3 标量按 wire 语义：非默认值才算有值）。
    bool hasField(const QString &fieldName) const;

    // 当前有值的字段名（按字段号排序），可直接作为入库列。
    QStringList activeFieldNames() const;

    // 递归转成 QVariant 容器，便于拼 SQL / 写 ORM。
    QVariantMap toVariantMap(bool enumAsName = false) const;

    // 序列化为 protobuf 二进制；失败返回空。
    QByteArray serialize() const;

    // 从二进制解析（先清空已有内容）；失败返回 false 并清空。
    bool parse(const QByteArray &data, QString *error = nullptr);

    bool isInitialized() const;

    void clear();

    // 直通底层，处理特殊字段类型或复用消息对象。
    const google::protobuf::Message *raw() const;
    google::protobuf::Message *raw();

private:
    friend class QProtoSchema;

    QProtoMessage(google::protobuf::Message *message,
                  const QSharedPointer<QProtoSchemaPrivate> &schema);

    Q_DISABLE_COPY(QProtoMessage)

    google::protobuf::Message *m_message;
    QSharedPointer<QProtoSchemaPrivate> d;
};

#endif // QPROTOMESSAGE_H

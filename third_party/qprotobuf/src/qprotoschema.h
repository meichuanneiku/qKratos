#ifndef QPROTOSCHEMA_H
#define QPROTOSCHEMA_H

#include <QByteArray>
#include <QSharedPointer>
#include <QString>
#include <QStringList>

namespace google {
namespace protobuf {
class Descriptor;
class DescriptorPool;
} // namespace protobuf
} // namespace google

class QProtoMessage;
class QProtoSchemaPrivate;

// QProtoSchema —— 运行时描述符池。
//
// 用途：不重新编译程序，也能解析新的 Protobuf 报文。
// schema 来源是 protoc 的 --descriptor_set_out 产物（建议加 --include_imports）：
//
//   protoc --descriptor_set_out=udp_envelope.pb --include_imports
//          -Iprotos protos/udp_envelope.proto
//
// 典型用法：
//   QProtoSchema schema;
//   QString error;
//   if (!schema.loadDescriptorSetFile("udp_envelope.pb", &error)) { ... }
//   QSharedPointer<QProtoMessage> msg = schema.createMessage("udp.UdpEnvelope", &error);
//   if (msg && msg->parse(packet)) { const QVariantMap row = msg->toVariantMap(); }
class QProtoSchema
{
public:
    QProtoSchema();
    ~QProtoSchema();

    // 加载一个 FileDescriptorSet（支持多文件、自动按依赖顺序构建）。
    bool loadDescriptorSet(const QByteArray &descriptorSet, QString *error = nullptr);
    bool loadDescriptorSetFile(const QString &filePath, QString *error = nullptr);

    bool isValid() const;

    // 当前池中的描述符池，供高级用法直接访问。
    const google::protobuf::DescriptorPool *pool() const;

    // 按全限定名查找消息，如 "udp.UdpEnvelope"。
    const google::protobuf::Descriptor *findMessage(const QString &fullTypeName) const;

    // 已加载文件里的顶层消息全限定名。
    QStringList messageTypes() const;

    // 创建一个动态消息实例；实例持有内部状态，可脱离 schema 对象存活。
    QSharedPointer<QProtoMessage> createMessage(const QString &fullTypeName,
                                                QString *error = nullptr) const;

private:
    QSharedPointer<QProtoSchemaPrivate> d;
};

#endif // QPROTOSCHEMA_H

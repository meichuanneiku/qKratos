#ifndef QPROTOSCHEMA_P_H
#define QPROTOSCHEMA_P_H

#include <QStringList>
#include <QtGlobal>

#include <google/protobuf/descriptor.h>
#include <google/protobuf/dynamic_message.h>

// 供 QProtoSchema / QProtoMessage 共享的内部状态。
// 通过 QSharedPointer 持有：即使 QProtoSchema 先销毁，
// 已创建的消息仍可安全使用（工厂晚于消息释放）。
class QProtoSchemaPrivate
{
public:
    QProtoSchemaPrivate();
    ~QProtoSchemaPrivate();

    void refreshMessageTypes();

    google::protobuf::DescriptorPool *pool;
    google::protobuf::DynamicMessageFactory *factory;
    QStringList files;
    QStringList messageTypes;

private:
    Q_DISABLE_COPY(QProtoSchemaPrivate)
};

#endif // QPROTOSCHEMA_P_H

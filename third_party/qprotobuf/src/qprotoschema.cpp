#include "qprotoschema.h"

#include "qprotomessage.h"
#include "qprotoschema_p.h"

#include <QFile>
#include <QVector>

#include <google/protobuf/descriptor.h>
#include <google/protobuf/descriptor.pb.h>
#include <google/protobuf/dynamic_message.h>

namespace {

// 收集 DescriptorPool 的构建错误，转成可读文本。
class DescriptorErrorCollector : public google::protobuf::DescriptorPool::ErrorCollector
{
public:
    QString message;

    void AddError(const std::string &filename,
                  const std::string &element_name,
                  const google::protobuf::Message *,
                  ErrorLocation,
                  const std::string &error) override
    {
        if (!message.isEmpty())
            message += QLatin1String("; ");
        message += QString::fromStdString(filename);
        if (!element_name.empty())
            message += QLatin1Char('.') + QString::fromStdString(element_name);
        message += QLatin1String(": ") + QString::fromStdString(error);
    }
};

} // namespace

QProtoSchemaPrivate::QProtoSchemaPrivate()
    : pool(new google::protobuf::DescriptorPool)
    , factory(new google::protobuf::DynamicMessageFactory(pool))
{
}

QProtoSchemaPrivate::~QProtoSchemaPrivate()
{
    // 动态消息实例持有本对象的 QSharedPointer，因此执行到这里时消息已全部销毁。
    delete factory;
    delete pool;
}

void QProtoSchemaPrivate::refreshMessageTypes()
{
    messageTypes.clear();
    for (int i = 0; i < files.size(); ++i) {
        const google::protobuf::FileDescriptor *file =
            pool->FindFileByName(files.at(i).toStdString());
        if (!file)
            continue;
        for (int m = 0; m < file->message_type_count(); ++m) {
            const google::protobuf::Descriptor *descriptor = file->message_type(m);
            if (descriptor)
                messageTypes.append(QString::fromStdString(descriptor->full_name()));
        }
    }
}

QProtoSchema::QProtoSchema()
    : d(new QProtoSchemaPrivate)
{
}

QProtoSchema::~QProtoSchema() = default;

bool QProtoSchema::isValid() const
{
    return d && !d->files.isEmpty();
}

bool QProtoSchema::loadDescriptorSet(const QByteArray &descriptorSet, QString *error)
{
    if (descriptorSet.isEmpty()) {
        if (error)
            *error = QStringLiteral("描述符数据为空");
        return false;
    }

    google::protobuf::FileDescriptorSet set;
    if (!set.ParseFromArray(descriptorSet.constData(), descriptorSet.size())) {
        if (error)
            *error = QStringLiteral("不是有效的 FileDescriptorSet，"
                                    "请确认是 protoc --descriptor_set_out 的产物");
        return false;
    }
    if (set.file_size() == 0) {
        if (error)
            *error = QStringLiteral("FileDescriptorSet 中没有任何 .proto 文件");
        return false;
    }

    QVector<const google::protobuf::FileDescriptorProto *> pending;
    pending.reserve(set.file_size());
    for (int i = 0; i < set.file_size(); ++i)
        pending.append(&set.file(i));

    // 多轮构建：每一轮只构建依赖已就绪的文件，直到没有进展。
    int previousCount = -1;
    while (!pending.isEmpty() && pending.size() != previousCount) {
        previousCount = pending.size();
        for (int i = 0; i < pending.size();) {
            const google::protobuf::FileDescriptorProto *proto = pending.at(i);

            // 已经加载过（重复加载同一描述符集）直接跳过。
            if (d->pool->FindFileByName(proto->name()) != nullptr) {
                pending.remove(i);
                continue;
            }

            bool dependenciesReady = true;
            for (int k = 0; k < proto->dependency_size(); ++k) {
                if (d->pool->FindFileByName(proto->dependency(k)) == nullptr) {
                    dependenciesReady = false;
                    break;
                }
            }
            if (!dependenciesReady) {
                ++i;
                continue;
            }

            DescriptorErrorCollector collector;
            const google::protobuf::FileDescriptor *file =
                d->pool->BuildFileCollectingErrors(*proto, &collector);
            if (!file) {
                if (error) {
                    if (collector.message.isEmpty())
                        *error = QStringLiteral("构建描述符失败：%1")
                                     .arg(QString::fromStdString(proto->name()));
                    else
                        *error = QStringLiteral("构建描述符失败：%1").arg(collector.message);
                }
                return false;
            }

            const QString fileName = QString::fromStdString(file->name());
            if (!d->files.contains(fileName))
                d->files.append(fileName);
            pending.remove(i);
        }
    }

    if (!pending.isEmpty()) {
        QStringList missing;
        const google::protobuf::FileDescriptorProto *proto = pending.first();
        missing.append(QString::fromStdString(proto->name()));
        for (int k = 0; k < proto->dependency_size(); ++k) {
            if (d->pool->FindFileByName(proto->dependency(k)) == nullptr)
                missing.append(QString::fromStdString(proto->dependency(k)));
        }
        if (error)
            *error = QStringLiteral("缺少依赖描述符：%1（生成描述符集时请加 --include_imports）")
                         .arg(missing.join(QStringLiteral(", ")));
        return false;
    }

    d->refreshMessageTypes();
    return true;
}

bool QProtoSchema::loadDescriptorSetFile(const QString &filePath, QString *error)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("无法打开描述符文件：%1（%2）").arg(filePath, file.errorString());
        return false;
    }
    const QByteArray data = file.readAll();
    file.close();
    return loadDescriptorSet(data, error);
}

const google::protobuf::DescriptorPool *QProtoSchema::pool() const
{
    return d ? d->pool : nullptr;
}

const google::protobuf::Descriptor *QProtoSchema::findMessage(const QString &fullTypeName) const
{
    if (!d || !d->pool)
        return nullptr;
    return d->pool->FindMessageTypeByName(fullTypeName.toStdString());
}

QStringList QProtoSchema::messageTypes() const
{
    return d ? d->messageTypes : QStringList();
}

QSharedPointer<QProtoMessage> QProtoSchema::createMessage(const QString &fullTypeName,
                                                          QString *error) const
{
    if (!d) {
        if (error)
            *error = QStringLiteral("schema 未初始化");
        return QSharedPointer<QProtoMessage>();
    }

    const google::protobuf::Descriptor *descriptor = d->pool->FindMessageTypeByName(
        fullTypeName.toStdString());
    if (!descriptor) {
        if (error) {
            const QStringList available = d->messageTypes;
            *error = QStringLiteral("未找到消息类型：%1（可用：%2）")
                         .arg(fullTypeName,
                              available.isEmpty() ? QStringLiteral("<空>")
                                                  : available.join(QStringLiteral(", ")));
        }
        return QSharedPointer<QProtoMessage>();
    }

    const google::protobuf::Message *prototype = d->factory->GetPrototype(descriptor);
    if (!prototype) {
        if (error)
            *error = QStringLiteral("无法创建消息原型：%1").arg(fullTypeName);
        return QSharedPointer<QProtoMessage>();
    }

    google::protobuf::Message *instance = prototype->New();
    if (!instance) {
        if (error)
            *error = QStringLiteral("无法创建消息实例：%1").arg(fullTypeName);
        return QSharedPointer<QProtoMessage>();
    }

    return QSharedPointer<QProtoMessage>(new QProtoMessage(instance, d));
}

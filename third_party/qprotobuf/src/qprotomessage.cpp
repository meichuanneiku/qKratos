#include "qprotomessage.h"

#include "qprotobufcodec.h"
#include "qprotoschema_p.h"

#include <algorithm>
#include <string>
#include <vector>

#include <google/protobuf/descriptor.h>
#include <google/protobuf/message.h>
#include <google/protobuf/reflection.h>

namespace {

using google::protobuf::Descriptor;
using google::protobuf::EnumValueDescriptor;
using google::protobuf::FieldDescriptor;
using google::protobuf::Message;
using google::protobuf::MessageFactory;
using google::protobuf::Reflection;

void setError(QString *error, const QString &text)
{
    if (error)
        *error = text;
}

// 支持「字段名」和「字段号」两种写法。
const FieldDescriptor *findField(const Descriptor *descriptor, const QString &name)
{
    if (!descriptor)
        return nullptr;
    bool isNumber = false;
    const int number = name.toInt(&isNumber);
    if (isNumber)
        return descriptor->FindFieldByNumber(number);
    return descriptor->FindFieldByName(name.toStdString());
}

QVariantMap messageToVariantMap(const Message &message, bool enumAsName);

QVariant readSingular(const Message &message,
                      const FieldDescriptor *field,
                      const Reflection *reflection,
                      bool enumAsName)
{
    switch (field->cpp_type()) {
    case FieldDescriptor::CPPTYPE_INT32:
        return QVariant(static_cast<int>(reflection->GetInt32(message, field)));
    case FieldDescriptor::CPPTYPE_INT64:
        return QVariant(static_cast<qlonglong>(reflection->GetInt64(message, field)));
    case FieldDescriptor::CPPTYPE_UINT32:
        return QVariant(static_cast<uint>(reflection->GetUInt32(message, field)));
    case FieldDescriptor::CPPTYPE_UINT64:
        return QVariant(static_cast<qulonglong>(reflection->GetUInt64(message, field)));
    case FieldDescriptor::CPPTYPE_DOUBLE:
        return QVariant(reflection->GetDouble(message, field));
    case FieldDescriptor::CPPTYPE_FLOAT:
        return QVariant(static_cast<double>(reflection->GetFloat(message, field)));
    case FieldDescriptor::CPPTYPE_BOOL:
        return QVariant(reflection->GetBool(message, field));
    case FieldDescriptor::CPPTYPE_ENUM: {
        const int value = reflection->GetEnumValue(message, field);
        if (enumAsName) {
            const EnumValueDescriptor *valueDescriptor =
                field->enum_type()->FindValueByNumber(value);
            if (valueDescriptor)
                return QVariant(QString::fromStdString(valueDescriptor->name()));
        }
        return QVariant(value);
    }
    case FieldDescriptor::CPPTYPE_STRING: {
        const std::string text = reflection->GetString(message, field);
        if (field->type() == FieldDescriptor::TYPE_BYTES)
            return QVariant(QByteArray(text.data(), static_cast<int>(text.size())));
        return QVariant(QString::fromStdString(text));
    }
    case FieldDescriptor::CPPTYPE_MESSAGE: {
        const Message &subMessage = reflection->GetMessage(message, field, nullptr);
        return QVariant(messageToVariantMap(subMessage, enumAsName));
    }
    }
    return QVariant();
}

QVariantList readRepeated(const Message &message,
                          const FieldDescriptor *field,
                          const Reflection *reflection,
                          bool enumAsName)
{
    QVariantList list;
    const int count = reflection->FieldSize(message, field);
    for (int i = 0; i < count; ++i) {
        switch (field->cpp_type()) {
        case FieldDescriptor::CPPTYPE_INT32:
            list.append(QVariant(static_cast<int>(reflection->GetRepeatedInt32(message, field, i))));
            break;
        case FieldDescriptor::CPPTYPE_INT64:
            list.append(QVariant(static_cast<qlonglong>(reflection->GetRepeatedInt64(message, field, i))));
            break;
        case FieldDescriptor::CPPTYPE_UINT32:
            list.append(QVariant(static_cast<uint>(reflection->GetRepeatedUInt32(message, field, i))));
            break;
        case FieldDescriptor::CPPTYPE_UINT64:
            list.append(QVariant(static_cast<qulonglong>(reflection->GetRepeatedUInt64(message, field, i))));
            break;
        case FieldDescriptor::CPPTYPE_DOUBLE:
            list.append(QVariant(reflection->GetRepeatedDouble(message, field, i)));
            break;
        case FieldDescriptor::CPPTYPE_FLOAT:
            list.append(QVariant(static_cast<double>(reflection->GetRepeatedFloat(message, field, i))));
            break;
        case FieldDescriptor::CPPTYPE_BOOL:
            list.append(QVariant(reflection->GetRepeatedBool(message, field, i)));
            break;
        case FieldDescriptor::CPPTYPE_ENUM: {
            const int value = reflection->GetRepeatedEnumValue(message, field, i);
            if (enumAsName) {
                const EnumValueDescriptor *valueDescriptor =
                    field->enum_type()->FindValueByNumber(value);
                if (valueDescriptor) {
                    list.append(QVariant(QString::fromStdString(valueDescriptor->name())));
                    break;
                }
            }
            list.append(QVariant(value));
            break;
        }
        case FieldDescriptor::CPPTYPE_STRING: {
            const std::string text = reflection->GetRepeatedString(message, field, i);
            if (field->type() == FieldDescriptor::TYPE_BYTES)
                list.append(QVariant(QByteArray(text.data(), static_cast<int>(text.size()))));
            else
                list.append(QVariant(QString::fromStdString(text)));
            break;
        }
        case FieldDescriptor::CPPTYPE_MESSAGE:
            list.append(QVariant(messageToVariantMap(
                reflection->GetRepeatedMessage(message, field, i), enumAsName)));
            break;
        }
    }
    return list;
}

// map<K,V> 在反射层表现为 repeated 的 entry message（key/value 两个字段）。
QVariantMap readMap(const Message &message,
                    const FieldDescriptor *field,
                    const Reflection *reflection,
                    bool enumAsName)
{
    QVariantMap result;
    const Descriptor *entryDescriptor = field->message_type();
    if (!entryDescriptor)
        return result;

    // map 的 entry 消息恒为 key = 1、value = 2（protobuf 规范保证）。
    // 不用 Descriptor::map_key()/map_value()：3.11.x 及更早没有这两个接口。
    const FieldDescriptor *keyField = entryDescriptor->FindFieldByNumber(1);
    const FieldDescriptor *valueField = entryDescriptor->FindFieldByNumber(2);
    if (!keyField || !valueField)
        return result;

    const int count = reflection->FieldSize(message, field);
    for (int i = 0; i < count; ++i) {
        const Message &entry = reflection->GetRepeatedMessage(message, field, i);
        const Reflection *entryReflection = entry.GetReflection();
        const QVariant key = readSingular(entry, keyField, entryReflection, false);
        const QVariant value = readSingular(entry, valueField, entryReflection, enumAsName);
        result.insert(key.toString(), value);
    }
    return result;
}

QVariantMap messageToVariantMap(const Message &message, bool enumAsName)
{
    QVariantMap result;
    const Reflection *reflection = message.GetReflection();
    std::vector<const FieldDescriptor *> fields;
    reflection->ListFields(message, &fields);

    for (size_t i = 0; i < fields.size(); ++i) {
        const FieldDescriptor *field = fields.at(i);
        const QString name = QString::fromStdString(field->name());
        if (field->is_map())
            result.insert(name, QVariant(readMap(message, field, reflection, enumAsName)));
        else if (field->is_repeated())
            result.insert(name, QVariant(readRepeated(message, field, reflection, enumAsName)));
        else
            result.insert(name, readSingular(message, field, reflection, enumAsName));
    }
    return result;
}

// ---- 写入 ----

bool writeMessageMap(Message *message,
                     const QVariantMap &values,
                     MessageFactory *factory,
                     QString *error);

bool writeMap(Message *message,
              const FieldDescriptor *field,
              const QVariantMap &values,
              MessageFactory *factory,
              QString *error);

bool writeRepeated(Message *message,
                   const FieldDescriptor *field,
                   const QVariantList &values,
                   MessageFactory *factory,
                   QString *error);

bool writeSingular(Message *message,
                   const FieldDescriptor *field,
                   const QVariant &value,
                   MessageFactory *factory,
                   QString *error)
{
    const Reflection *reflection = message->GetReflection();
    const QString fieldName = QString::fromStdString(field->name());

    switch (field->cpp_type()) {
    case FieldDescriptor::CPPTYPE_INT32:
        reflection->SetInt32(message, field, static_cast<int32_t>(value.toInt()));
        return true;
    case FieldDescriptor::CPPTYPE_INT64:
        reflection->SetInt64(message, field, static_cast<int64_t>(value.toLongLong()));
        return true;
    case FieldDescriptor::CPPTYPE_UINT32:
        reflection->SetUInt32(message, field, static_cast<uint32_t>(value.toUInt()));
        return true;
    case FieldDescriptor::CPPTYPE_UINT64:
        reflection->SetUInt64(message, field, static_cast<uint64_t>(value.toULongLong()));
        return true;
    case FieldDescriptor::CPPTYPE_DOUBLE:
        reflection->SetDouble(message, field, value.toDouble());
        return true;
    case FieldDescriptor::CPPTYPE_FLOAT:
        reflection->SetFloat(message, field, static_cast<float>(value.toDouble()));
        return true;
    case FieldDescriptor::CPPTYPE_BOOL:
        reflection->SetBool(message, field, value.toBool());
        return true;
    case FieldDescriptor::CPPTYPE_ENUM: {
        if (value.type() == QVariant::String) {
            const EnumValueDescriptor *valueDescriptor =
                field->enum_type()->FindValueByName(value.toString().toStdString());
            if (!valueDescriptor) {
                setError(error, QStringLiteral("枚举字段 %1 不存在取值 %2")
                                    .arg(fieldName, value.toString()));
                return false;
            }
            reflection->SetEnum(message, field, valueDescriptor);
        } else {
            reflection->SetEnumValue(message, field, value.toInt());
        }
        return true;
    }
    case FieldDescriptor::CPPTYPE_STRING: {
        if (field->type() == FieldDescriptor::TYPE_BYTES) {
            const QByteArray bytes = value.toByteArray();
            reflection->SetString(message, field,
                                  std::string(bytes.constData(), static_cast<size_t>(bytes.size())));
        } else {
            const QByteArray utf8 = value.toString().toUtf8();
            reflection->SetString(message, field,
                                  std::string(utf8.constData(), static_cast<size_t>(utf8.size())));
        }
        return true;
    }
    case FieldDescriptor::CPPTYPE_MESSAGE: {
        reflection->ClearField(message, field);
        Message *subMessage = reflection->MutableMessage(message, field, factory);
        if (!subMessage) {
            setError(error, QStringLiteral("无法创建子消息字段 %1").arg(fieldName));
            return false;
        }
        if (value.type() == QVariant::ByteArray) {
            const QByteArray bytes = value.toByteArray();
            if (!subMessage->ParseFromArray(bytes.constData(), bytes.size())) {
                setError(error, QStringLiteral("子消息字段 %1 的二进制数据无法解析").arg(fieldName));
                return false;
            }
            return true;
        }
        if (value.type() != QVariant::Map) {
            setError(error, QStringLiteral("子消息字段 %1 需要 QVariantMap 或 QByteArray").arg(fieldName));
            return false;
        }
        return writeMessageMap(subMessage, value.toMap(), factory, error);
    }
    }
    return false;
}

bool writeRepeated(Message *message,
                   const FieldDescriptor *field,
                   const QVariantList &values,
                   MessageFactory *factory,
                   QString *error)
{
    const Reflection *reflection = message->GetReflection();
    const QString fieldName = QString::fromStdString(field->name());
    reflection->ClearField(message, field);

    for (int i = 0; i < values.size(); ++i) {
        const QVariant &value = values.at(i);
        switch (field->cpp_type()) {
        case FieldDescriptor::CPPTYPE_INT32:
            reflection->AddInt32(message, field, static_cast<int32_t>(value.toInt()));
            break;
        case FieldDescriptor::CPPTYPE_INT64:
            reflection->AddInt64(message, field, static_cast<int64_t>(value.toLongLong()));
            break;
        case FieldDescriptor::CPPTYPE_UINT32:
            reflection->AddUInt32(message, field, static_cast<uint32_t>(value.toUInt()));
            break;
        case FieldDescriptor::CPPTYPE_UINT64:
            reflection->AddUInt64(message, field, static_cast<uint64_t>(value.toULongLong()));
            break;
        case FieldDescriptor::CPPTYPE_DOUBLE:
            reflection->AddDouble(message, field, value.toDouble());
            break;
        case FieldDescriptor::CPPTYPE_FLOAT:
            reflection->AddFloat(message, field, static_cast<float>(value.toDouble()));
            break;
        case FieldDescriptor::CPPTYPE_BOOL:
            reflection->AddBool(message, field, value.toBool());
            break;
        case FieldDescriptor::CPPTYPE_ENUM: {
            if (value.type() == QVariant::String) {
                const EnumValueDescriptor *valueDescriptor =
                    field->enum_type()->FindValueByName(value.toString().toStdString());
                if (!valueDescriptor) {
                    setError(error, QStringLiteral("枚举字段 %1 不存在取值 %2")
                                        .arg(fieldName, value.toString()));
                    return false;
                }
                reflection->AddEnum(message, field, valueDescriptor);
            } else {
                reflection->AddEnumValue(message, field, value.toInt());
            }
            break;
        }
        case FieldDescriptor::CPPTYPE_STRING: {
            if (field->type() == FieldDescriptor::TYPE_BYTES) {
                const QByteArray bytes = value.toByteArray();
                reflection->AddString(message, field,
                                      std::string(bytes.constData(), static_cast<size_t>(bytes.size())));
            } else {
                const QByteArray utf8 = value.toString().toUtf8();
                reflection->AddString(message, field,
                                      std::string(utf8.constData(), static_cast<size_t>(utf8.size())));
            }
            break;
        }
        case FieldDescriptor::CPPTYPE_MESSAGE: {
            Message *subMessage = reflection->AddMessage(message, field, factory);
            if (!subMessage) {
                setError(error, QStringLiteral("无法创建 repeated 子消息字段 %1").arg(fieldName));
                return false;
            }
            if (value.type() == QVariant::ByteArray) {
                const QByteArray bytes = value.toByteArray();
                if (!subMessage->ParseFromArray(bytes.constData(), bytes.size())) {
                    setError(error, QStringLiteral("repeated 子消息字段 %1 的元素无法解析").arg(fieldName));
                    return false;
                }
            } else if (value.type() == QVariant::Map) {
                if (!writeMessageMap(subMessage, value.toMap(), factory, error))
                    return false;
            } else {
                setError(error, QStringLiteral("repeated 子消息字段 %1 的元素需要 QVariantMap 或 QByteArray")
                                    .arg(fieldName));
                return false;
            }
            break;
        }
        }
    }
    return true;
}

bool writeMap(Message *message,
              const FieldDescriptor *field,
              const QVariantMap &values,
              MessageFactory *factory,
              QString *error)
{
    const Reflection *reflection = message->GetReflection();
    const Descriptor *entryDescriptor = field->message_type();
    if (!entryDescriptor) {
        setError(error, QStringLiteral("map 字段 %1 缺少 entry 描述符")
                            .arg(QString::fromStdString(field->name())));
        return false;
    }

    const FieldDescriptor *keyField = entryDescriptor->FindFieldByNumber(1);
    const FieldDescriptor *valueField = entryDescriptor->FindFieldByNumber(2);
    if (!keyField || !valueField) {
        setError(error, QStringLiteral("map 字段 %1 缺少 key/value 描述符")
                            .arg(QString::fromStdString(field->name())));
        return false;
    }

    reflection->ClearField(message, field);

    for (QVariantMap::const_iterator it = values.constBegin(); it != values.constEnd(); ++it) {
        Message *entry = reflection->AddMessage(message, field, factory);
        if (!entry) {
            setError(error, QStringLiteral("无法创建 map 字段 %1 的条目")
                                .arg(QString::fromStdString(field->name())));
            return false;
        }
        // 键统一以 QString 传入，由 writeSingular 按目标类型转换。
        if (!writeSingular(entry, keyField, QVariant(it.key()), factory, error))
            return false;
        if (!writeSingular(entry, valueField, it.value(), factory, error))
            return false;
    }
    return true;
}

bool writeMessageMap(Message *message,
                     const QVariantMap &values,
                     MessageFactory *factory,
                     QString *error)
{
    const Descriptor *descriptor = message->GetDescriptor();

    for (QVariantMap::const_iterator it = values.constBegin(); it != values.constEnd(); ++it) {
        const FieldDescriptor *field = findField(descriptor, it.key());
        if (!field) {
            setError(error, QStringLiteral("消息 %1 中不存在字段 %2")
                                .arg(QString::fromStdString(descriptor->full_name()), it.key()));
            return false;
        }

        const QVariant &value = it.value();
        if (field->is_map()) {
            if (value.type() != QVariant::Map) {
                setError(error, QStringLiteral("map 字段 %1 需要 QVariantMap")
                                    .arg(QString::fromStdString(field->name())));
                return false;
            }
            if (!writeMap(message, field, value.toMap(), factory, error))
                return false;
        } else if (field->is_repeated()) {
            if (value.type() == QVariant::List) {
                if (!writeRepeated(message, field, value.toList(), factory, error))
                    return false;
            } else {
                QVariantList single;
                single.append(value);
                if (!writeRepeated(message, field, single, factory, error))
                    return false;
            }
        } else {
            if (!writeSingular(message, field, value, factory, error))
                return false;
        }
    }
    return true;
}

bool setFieldValue(Message *message,
                   const FieldDescriptor *field,
                   const QVariant &value,
                   MessageFactory *factory,
                   QString *error)
{
    if (field->is_map()) {
        if (value.type() != QVariant::Map) {
            setError(error, QStringLiteral("map 字段 %1 需要 QVariantMap")
                                .arg(QString::fromStdString(field->name())));
            return false;
        }
        return writeMap(message, field, value.toMap(), factory, error);
    }
    if (field->is_repeated()) {
        if (value.type() == QVariant::List)
            return writeRepeated(message, field, value.toList(), factory, error);
        QVariantList single;
        single.append(value);
        return writeRepeated(message, field, single, factory, error);
    }
    return writeSingular(message, field, value, factory, error);
}

} // namespace

QProtoMessage::QProtoMessage(google::protobuf::Message *message,
                             const QSharedPointer<QProtoSchemaPrivate> &schema)
    : m_message(message)
    , d(schema)
{
}

QProtoMessage::~QProtoMessage()
{
    // 先销毁消息，再释放工厂（d 在成员析构阶段释放）。
    delete m_message;
    m_message = nullptr;
}

QString QProtoMessage::typeName() const
{
    if (!m_message)
        return QString();
    const Descriptor *descriptor = m_message->GetDescriptor();
    if (!descriptor)
        return QString::fromStdString(m_message->GetTypeName());
    return QString::fromStdString(descriptor->full_name());
}

bool QProtoMessage::setField(const QString &fieldName, const QVariant &value, QString *error)
{
    if (!m_message) {
        setError(error, QStringLiteral("消息未初始化"));
        return false;
    }

    const FieldDescriptor *field = findField(m_message->GetDescriptor(), fieldName);
    if (!field) {
        setError(error, QStringLiteral("消息 %1 中不存在字段 %2").arg(typeName(), fieldName));
        return false;
    }

    QString localError;
    if (!setFieldValue(m_message, field, value, d ? d->factory : nullptr, &localError)) {
        setError(error, localError);
        return false;
    }
    return true;
}

QVariant QProtoMessage::getField(const QString &fieldName) const
{
    if (!m_message)
        return QVariant();

    const FieldDescriptor *field = findField(m_message->GetDescriptor(), fieldName);
    if (!field)
        return QVariant();

    const Reflection *reflection = m_message->GetReflection();
    if (field->is_map())
        return QVariant(readMap(*m_message, field, reflection, false));
    if (field->is_repeated())
        return QVariant(readRepeated(*m_message, field, reflection, false));
    return readSingular(*m_message, field, reflection, false);
}

bool QProtoMessage::hasField(const QString &fieldName) const
{
    if (!m_message)
        return false;

    const FieldDescriptor *field = findField(m_message->GetDescriptor(), fieldName);
    if (!field)
        return false;

    const Reflection *reflection = m_message->GetReflection();
    if (field->is_repeated())
        return reflection->FieldSize(*m_message, field) > 0;

    std::vector<const FieldDescriptor *> fields;
    reflection->ListFields(*m_message, &fields);
    return std::find(fields.begin(), fields.end(), field) != fields.end();
}

QStringList QProtoMessage::activeFieldNames() const
{
    QStringList names;
    if (!m_message)
        return names;

    std::vector<const FieldDescriptor *> fields;
    m_message->GetReflection()->ListFields(*m_message, &fields);
    names.reserve(static_cast<int>(fields.size()));
    for (size_t i = 0; i < fields.size(); ++i)
        names.append(QString::fromStdString(fields.at(i)->name()));
    return names;
}

QVariantMap QProtoMessage::toVariantMap(bool enumAsName) const
{
    if (!m_message)
        return QVariantMap();
    return messageToVariantMap(*m_message, enumAsName);
}

QByteArray QProtoMessage::serialize() const
{
    if (!m_message)
        return QByteArray();
    return QProtoCodec::encode(*m_message);
}

bool QProtoMessage::parse(const QByteArray &data, QString *error)
{
    if (!m_message) {
        setError(error, QStringLiteral("消息未初始化"));
        return false;
    }

    m_message->Clear();
    if (!QProtoCodec::decode(data, m_message)) {
        m_message->Clear();
        setError(error, QStringLiteral("报文不是有效的 %1 编码（%2 字节）")
                            .arg(typeName())
                            .arg(data.size()));
        return false;
    }
    return true;
}

bool QProtoMessage::isInitialized() const
{
    return m_message && m_message->IsInitialized();
}

void QProtoMessage::clear()
{
    if (m_message)
        m_message->Clear();
}

const google::protobuf::Message *QProtoMessage::raw() const
{
    return m_message;
}

google::protobuf::Message *QProtoMessage::raw()
{
    return m_message;
}

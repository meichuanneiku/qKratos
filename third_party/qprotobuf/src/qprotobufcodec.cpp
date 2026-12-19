#include "qprotobufcodec.h"

#include <string>

#include <google/protobuf/message.h>
#include <google/protobuf/message_lite.h>
#include <google/protobuf/util/json_util.h>

QProtoCodec::QProtoCodec() = default;

QByteArray QProtoCodec::encode(const google::protobuf::MessageLite &message)
{
    std::string buffer;
    if (!message.SerializeToString(&buffer))
        return QByteArray();
    return QByteArray(buffer.data(), static_cast<int>(buffer.size()));
}

bool QProtoCodec::decode(const QByteArray &data, google::protobuf::MessageLite *message)
{
    return decode(data.constData(), data.size(), message);
}

bool QProtoCodec::decode(const char *data, int size, google::protobuf::MessageLite *message)
{
    if (!message || size < 0 || (data == nullptr && size > 0))
        return false;
    return message->ParseFromArray(data, size);
}

bool QProtoCodec::decodeStrict(const QByteArray &data, google::protobuf::MessageLite *message)
{
    return decode(data, message) && message->IsInitialized();
}

QString QProtoCodec::toJson(const google::protobuf::Message &message, bool pretty)
{
    google::protobuf::util::JsonPrintOptions options;
    options.add_whitespace = pretty;
    options.preserve_proto_field_names = true;
    options.always_print_enums_as_ints = false;

    std::string output;
    const google::protobuf::util::Status status =
        google::protobuf::util::MessageToJsonString(message, &output, options);
    if (!status.ok())
        return QString();
    return QString::fromStdString(output);
}

bool QProtoCodec::fromJson(const QString &json, google::protobuf::Message *message)
{
    if (!message)
        return false;

    google::protobuf::util::JsonParseOptions options;
    options.ignore_unknown_fields = false;

    const google::protobuf::util::Status status =
        google::protobuf::util::JsonStringToMessage(json.toStdString(), message, options);
    return status.ok();
}

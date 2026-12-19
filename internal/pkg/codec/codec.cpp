#include "codec.h"

namespace qKratos::Codec {

QByteArray EncodeDynamic(const QProtoMessage &msg)
{
    return msg.serialize();
}

bool DecodeDynamic(const QByteArray &data, QProtoMessage *msg, QString *error)
{
    if (!msg) {
        if (error)
            *error = QStringLiteral("消息为空");
        return false;
    }
    return msg->parse(data, error);
}

} // namespace qKratos::Codec
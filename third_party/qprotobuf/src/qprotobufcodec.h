#ifndef QPROTOBUFCODEC_H
#define QPROTOBUFCODEC_H

#include <QByteArray>
#include <QString>

namespace google {
namespace protobuf {
class Message;
class MessageLite;
} // namespace protobuf
} // namespace google

// QProtoCodec —— protobuf 编解码门面（无状态，全部静态方法）。
//
// 同时服务两种使用方式：
//   1. 类型化：protoc 生成的类（如 udp::UdpEnvelope），编译期确定 schema；
//   2. 动态：QProtoMessage 包装的 DynamicMessage，运行期加载 schema。
// 二者都继承自 google::protobuf::MessageLite，因此共用同一套接口。
//
// 约定：
//   * encode() 失败（例如缺少 required 字段）返回空 QByteArray；
//   * decode() 只校验 wire format，不校验业务必填字段；
//   * decodeStrict() 额外调用 IsInitialized()（proto2 required 场景）。
class QProtoCodec
{
public:
    // 序列化为 protobuf 二进制；失败返回空。
    static QByteArray encode(const google::protobuf::MessageLite &message);

    // 从 QByteArray 解析（会先 Clear 目标消息）。
    static bool decode(const QByteArray &data, google::protobuf::MessageLite *message);

    // 直接对接 socket 缓冲区，避免一次 QByteArray 拷贝。
    static bool decode(const char *data, int size, google::protobuf::MessageLite *message);

    // 解析 + 校验必填字段。
    static bool decodeStrict(const QByteArray &data, google::protobuf::MessageLite *message);

    // proto3 JSON（调试 / 日志 / 入库前可读格式）。需要完整 runtime。
    static QString toJson(const google::protobuf::Message &message, bool pretty = false);
    static bool fromJson(const QString &json, google::protobuf::Message *message);

private:
    QProtoCodec();
};

#endif // QPROTOBUFCODEC_H

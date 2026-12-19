#ifndef QKRATOS_PKG_CODEC_H
#define QKRATOS_PKG_CODEC_H

// ============================================================================
// internal/pkg/codec —— 对齐 Go Kratos 的 encoding 层
//
// 在 HTTP 传输层按 Content-Type 在 JSON / Protobuf 之间分发：
//   * 请求体为 application/x-protobuf 时，用 QProtoCodec 解析到 protoc 生成类；
//   * 响应按 application/x-protobuf 编码回二进制。
// 同时提供基于 QProtoMessage 的「运行期 schema」动态编解码（描述符热加载）。
// ============================================================================

#include <QByteArray>
#include <QString>

#include <QHttpServerRequest>
#include <QHttpServerResponse>

#include "qprotobufcodec.h"
#include "qprotomessage.h"

namespace qKratos::Codec {

// Content-Type 是否为 protobuf（兼容 application/x-protobuf / application/protobuf）
inline bool isProtobufContentType(const QByteArray &contentType)
{
    const QByteArray ct = contentType.toLower();
    return ct.startsWith("application/x-protobuf") || ct.startsWith("application/protobuf");
}

inline bool isProtobufRequest(const QHttpServerRequest &req)
{
    return isProtobufContentType(req.headers().value("Content-Type").toByteArray());
}

// 将请求体解析为 protobuf 消息（protoc 生成的 MessageLite 派生类）。
template <typename Msg>
bool DecodeProto(const QHttpServerRequest &req, Msg *out, QString *error = nullptr)
{
    if (error)
        error->clear();
    if (!out) {
        if (error)
            *error = QStringLiteral("输出消息为空");
        return false;
    }
    if (!QProtoCodec::decode(req.body(), out)) {
        if (error)
            *error = QStringLiteral("protobuf 解码失败（%1 字节）").arg(req.body().size());
        return false;
    }
    return true;
}

// 按原始字节解码（用于已在 HTTP 线程提取 body 的场景）
template <typename Msg>
bool DecodeProto(const QByteArray &body, Msg *out, QString *error = nullptr)
{
    if (error)
        error->clear();
    if (!out) {
        if (error)
            *error = QStringLiteral("输出消息为空");
        return false;
    }
    if (!QProtoCodec::decode(body, out)) {
        if (error)
            *error = QStringLiteral("protobuf 解码失败（%1 字节）").arg(body.size());
        return false;
    }
    return true;
}

// 将 protobuf 消息编码为 application/x-protobuf 响应。
template <typename Msg>
QHttpServerResponse ProtoResponse(
    const Msg &msg,
    QHttpServerResponse::StatusCode status = QHttpServerResponse::StatusCode::Ok)
{
    const QByteArray body = QProtoCodec::encode(msg);
    return QHttpServerResponse("application/x-protobuf", body, status);
}

// 运行期 schema 动态编解码（基于 QProtoMessage / QProtoSchema）。
QByteArray EncodeDynamic(const QProtoMessage &msg);
bool DecodeDynamic(const QByteArray &data, QProtoMessage *msg, QString *error = nullptr);

} // namespace qKratos::Codec

#endif // QKRATOS_PKG_CODEC_H
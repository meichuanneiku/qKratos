#pragma once

#include <QString>

namespace qKratos::Error {

// 业务码集中定义：所有 code 的唯一来源（Success=200 与 HTTP 成功状态码一致）
enum ErrorCode : int {
    Success          = 200,

    InvalidParams    = 1000,
    UserNameEmpty    = 1001,
    PasswordTooShort = 1002,
    EmailInvalid     = 1003,
    UserIdEmpty      = 1004,
    UserNotFound     = 1005,
    UserIdInvalid    = 1006,
    Unauthorized     = 1007,
    Forbidden        = 1008,
    UnknownError     = 9999
};

// 消息集中映射：所有 code -> message 的唯一来源，新增错误码请在此补充文案
inline QString errorMessage(int code)
{
    switch (code) {
    case Success:          return QStringLiteral("成功");
    case 400:              return QStringLiteral("请求参数错误");
    case 401:              return QStringLiteral("未授权");
    case 403:              return QStringLiteral("禁止访问");
    case 404:              return QStringLiteral("资源不存在");
    case 405:              return QStringLiteral("方法不允许");
    case 500:              return QStringLiteral("服务器错误");

    case InvalidParams:    return QStringLiteral("无效的参数");
    case UserNameEmpty:    return QStringLiteral("用户名不能为空");
    case PasswordTooShort: return QStringLiteral("密码长度不足");
    case EmailInvalid:     return QStringLiteral("邮箱格式不正确");
    case UserIdEmpty:      return QStringLiteral("用户ID不能为空");
    case UserNotFound:     return QStringLiteral("用户名或密码不正确");
    case UserIdInvalid:    return QStringLiteral("用户ID无效");
    case Unauthorized:     return QStringLiteral("认证数据不可为空");
    case Forbidden:        return QStringLiteral("禁止访问");
    case UnknownError:     return QStringLiteral("未知错误");
    default:               return QStringLiteral("未知错误");
    }
}

} // namespace qKratos::Error

#ifndef USERSERVICEIMPL_H
#define USERSERVICEIMPL_H

#include <QHttpServerResponse>
#include <QRegularExpressionMatch>
#include "../../biz/user/user_biz.h"
#include "../../pkg/http/request_data.h"

class UserServiceImpl
{
public:
    QHttpServerResponse CreateUser(const RequestData& req);
    QHttpServerResponse ListUsers(const RequestData& request);
    QHttpServerResponse ListUsers(const int &systemId, const QString &page);
    QHttpServerResponse UpdateUser(const RequestData& request);
    QHttpServerResponse UpdateUserById(const int& systemId, quint64 id, const QJsonObject& data);
    QHttpServerResponse GetUser(const int &systemId, const QRegularExpressionMatch& match);
    QHttpServerResponse DeleteUser(const QRegularExpressionMatch& match);
    QHttpServerResponse GetUserByIdDirect(const int& systemId, const QString& id);
    QHttpServerResponse DeleteUser(const int& id);
    QHttpServerResponse GetUserByIdDirect(const RequestData &request);

    QHttpServerResponse GetProfile(const RequestData &request);

    QHttpServerResponse Login(const int &systemId, const RequestData &request);
    QHttpServerResponse Login(const int &systemId, const QString &username, const QString &password);
    QHttpServerResponse UserList(const int &systemId, const RequestData &request);
    QHttpServerResponse UserList(const int &systemId, const QString &fxtid, const QString &jsid,
                                const QString &zxzt, const QString &yhmc,
                                const QString &dlcsCondition, const int &dlcs,
                                const int &page, const int &pageSize);

    //测试web推送
    QJsonObject pollAndPush(const QJsonObject &doc);

    // ===== Protobuf（Content-Type: application/x-protobuf）=====
    QHttpServerResponse GetUserProto(const RequestData& req);
    QHttpServerResponse EchoProto(const RequestData& req);
    QHttpServerResponse Ping(const RequestData& req);

private:
    UserBiz m_biz;
};

#endif // USERSERVICEIMPL_H

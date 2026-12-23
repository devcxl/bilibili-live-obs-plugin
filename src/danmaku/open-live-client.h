#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <QByteArray>
#include <QNetworkAccessManager>
#include <QNetworkReply>

#include "open-live-types.h"

namespace danmaku {

// B站直播开放平台（Open Live）协议客户端：
// 负责官方签名（HMAC-SHA256）、请求体构造与响应解析；传输由调用方注入的
// QNetworkAccessManager 在其所属线程异步完成（不阻塞、可用 abort 取消）。
class OpenLiveClient {
public:
    // 三个官方接口的异步请求；返回在途回复，调用方负责 finished 处理后 deleteLater()
    static QNetworkReply *post_start(QNetworkAccessManager &nam,
                                     const OpenLiveCredentials &creds);
    static QNetworkReply *post_heartbeat(QNetworkAccessManager &nam,
                                         const std::string &game_id,
                                         const OpenLiveCredentials &creds);
    static QNetworkReply *post_end(QNetworkAccessManager &nam,
                                   const std::string &game_id,
                                   const OpenLiveCredentials &creds);

    // 纯解析函数（无状态、不抛异常）
    static OpenLiveStartResult parse_start_response(const QByteArray &body);
    static OpenLiveAck parse_ack(const QByteArray &body);
};

} // namespace danmaku

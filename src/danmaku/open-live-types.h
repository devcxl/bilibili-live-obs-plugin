#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace danmaku {

// 开放平台开发者凭据快照：在 UI 线程构造，按值传递给异步请求，
// 避免异步回调直接读取可变的 ConfigManager（CP.31）。
struct OpenLiveCredentials {
    int64_t app_id = 0;
    std::string access_key;
    std::string access_secret;
    std::string code;

    [[nodiscard]] bool complete() const
    {
        return app_id > 0 && !access_key.empty() && !access_secret.empty() && !code.empty();
    }
};

struct OpenLiveStartResult {
    bool ok = false;
    int code = -1;
    std::string msg;
    std::string game_id;
    std::string auth_body;
    std::vector<std::string> wss_links;
    int64_t room_id = 0;
    std::string anchor_name;
};

// 项目心跳 / end_app 等仅需业务码与文案的响应
struct OpenLiveAck {
    bool ok = false;
    int code = -1;
    std::string msg;
};

} // namespace danmaku

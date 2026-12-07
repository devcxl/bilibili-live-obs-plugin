#pragma once

#include <string>
#include <unordered_map>
#include <nlohmann/json.hpp>

#include "danmaku/open-live-client.h"
#include "tts/tts-types.h"

using json = nlohmann::json;

struct UserData {
    std::string uid;
    std::string uname;
    std::string face;
    std::string cookie;
    std::string roomId;
    std::string csrf;
    int level = 0;
    int current_exp = 0;
    int next_exp = 0;
    int money = 0;
    int bcoin = 0;
    int following = 0;
    int follower = 0;
    int dynamic_count = 0;
    std::string last_title;
    std::string last_area_id;
    std::vector<std::string> last_area_name;

    json to_json() const;
    static UserData from_json(const json &j);
};

struct TtsRoutingRulesData {
    bool danmaku = true;
    bool gift = true;
    bool sc = true;
    bool guard = true;
    bool entry = true;
    bool like = false;
};

struct TtsConfigData {
    bool enabled = false;
    std::string key;
    std::string region = "eastasia";
    std::string voice = "zh-CN-XiaoxiaoNeural";
    std::string rate = "+0%";
    std::string pitch = "+0%";
    int volume = 100;
    int entry_filter = 0;                // 进房播报范围: 0=全部观众, 1=仅粉丝勋章, 2=仅大航海(舰长/提督/总督)
    bool merge_enabled = true;

    // 通道 A：本机物理设备
    bool device_enabled = true;
    std::string audio_device_id;
    int device_volume = 80;
    TtsRoutingRulesData to_device;

    // 通道 B：OBS 混音推流源
    bool obs_enabled = true;
    TtsRoutingRulesData to_obs;
};

struct DanmakuConfigData {
    int64_t open_live_app_id = 0;          // 开放平台 App ID
    std::string open_live_access_key;      // 开放平台 AccessKey ID
    std::string open_live_secret;          // 开放平台 AccessKey Secret (加密落盘)
    std::string open_live_code;            // 主播身份码 (Code)
    bool show_fans_medal = true;           // 是否展示粉丝勋章
    bool show_guard_badge = true;          // 是否展示大航海标志
    int max_display_count = 1000;          // 弹幕最大保留条数
};

class ConfigManager {
public:
    ConfigManager();

    void load();
    void save();

    std::unordered_map<std::string, UserData> users;
    std::string current_uid;
    TtsConfigData tts;
    DanmakuConfigData danmaku;

    // 开放平台凭据快照：供异步请求按值捕获，避免回调读取可变的配置
    [[nodiscard]] danmaku::OpenLiveCredentials open_live_credentials() const;

    // TtsConfigData ↔ TtsConfig 的唯一映射入口，避免 UI 层重复逐字段拷贝
    [[nodiscard]] TtsConfig tts_runtime_config() const;
    void apply_runtime_tts_config(const TtsConfig &config);

    // 解析 tts JSON 段的路由字段，并兼容旧版 read_* 扁平字段。
    // 单独暴露供 load() 与单元测试复用，确保测试覆盖真实迁移逻辑。
    static void parse_tts_routing(const json &tts_json, TtsConfigData &tts);

    static std::string config_dir();
    static std::string config_path();

private:
    std::string key_;
    std::string key_path();

    std::string load_or_create_key();
    std::string encrypt(const std::string &plain) const;
    std::string decrypt(const std::string &cipher) const;

    void migrate_legacy(const json &legacy);
};

#pragma once

#include <cstdint>
#include <string>

#include <QMetaType>

// ─── 弹幕消息 ───
struct DanmakuMessage {
    std::string cmd;           // "LIVE_OPEN_PLATFORM_DM"
    std::string username;      // 发送者昵称
    std::string uid;           // 发送者 OpenID
    std::string message;       // 弹幕文本
    std::string fan_badge;     // 粉丝勋章名（可选）
    int fan_badge_level = 0;   // 粉丝勋章等级
    int guard_level = 0;       // 大航海等级：0=无，1=总督，2=提督，3=舰长
    bool is_admin = false;     // 是否房管
    int dm_type = 0;           // 0: 普通弹幕, 1: 表情包弹幕
    std::string emoji_url;     // 表情包图片 URL
};

// ─── 礼物消息 ───
struct GiftMessage {
    std::string username;      // 送礼者昵称
    std::string uid;           // 送礼者 OpenID
    std::string gift_name;     // 礼物名称
    int num = 1;               // 数量
    int combo_num = 0;         // 连送次数（combo）
    int64_t price = 0;         // 单价（1000 = 1元 = 10电池）
    bool paid = true;          // 是否付费礼物
    int guard_level = 0;       // 大航海等级
    std::string medal_name;    // 勋章名
    int medal_level = 0;       // 勋章等级
    std::string action = "赠送"; // "赠送" / "开通" / "续费"
};

// ─── SC 醒目留言 ───
struct SuperChatMessage {
    int64_t message_id = 0;    // 留言 ID
    std::string username;      // 发送者昵称
    std::string uid;           // 发送者 OpenID
    std::string message;       // SC 内容
    int price = 0;             // 金额（单位：分，例如 5000 代表 50 元）
    int guard_level = 0;       // 大航海等级
    std::string medal_name;    // 勋章名
    int medal_level = 0;       // 勋章等级
};

// ─── 付费大航海（上舰/续费）───
struct GuardMessage {
    std::string username;      // 上舰用户昵称
    std::string uid;           // 用户 OpenID
    int guard_level = 3;       // 1: 总督, 2: 提督, 3: 舰长
    int guard_num = 1;         // 数量
    std::string guard_unit = "月"; // 单位（如"月"）
    std::string medal_name;    // 粉丝勋章名
    int medal_level = 0;       // 粉丝勋章等级
    int64_t timestamp = 0;     // 秒级时间戳
};

// ─── 点赞信息 ───
struct LikeMessage {
    std::string username;      // 点赞用户昵称
    std::string uid;           // 点赞用户 OpenID
    std::string like_text = "点赞了"; // 点赞文案
    int64_t like_count = 1;    // 点赞点击次数
    std::string medal_name;    // 粉丝勋章名
    int medal_level = 0;       // 粉丝勋章等级
    int64_t timestamp = 0;     // 时间戳
};

// ─── 进房与互动消息 ───
struct EntryMessage {
    std::string username;      // 观众昵称
    std::string uid;           // 观众 OpenID
    int guard_level = 0;       // 大航海等级：0=无，1=总督，2=提督，3=舰长
    std::string medal_name;    // 粉丝勋章名
    int medal_level = 0;       // 粉丝勋章等级
    int msg_type = 1;          // 1: 进入房间, 2: 关注, 3: 分享
};

// 注册到 Qt 元对象系统（支持跨线程信号/槽值类型传递）
Q_DECLARE_METATYPE(DanmakuMessage)
Q_DECLARE_METATYPE(GiftMessage)
Q_DECLARE_METATYPE(SuperChatMessage)
Q_DECLARE_METATYPE(GuardMessage)
Q_DECLARE_METATYPE(LikeMessage)
Q_DECLARE_METATYPE(EntryMessage)

#include <QTest>
#include <QObject>
#include <obs-module.h>
#include "tts/tts-types.h"
#include "tts/obs-audio-source.h"
#include "config-manager.h"
#include <nlohmann/json.hpp>

using json = nlohmann::json;

class TestTtsAudioRouting : public QObject {
    Q_OBJECT

private slots:
    void test_default_routing();
    void test_custom_matrix_routing();
    void test_global_channel_switch();
    void test_config_backward_compatibility();
    void test_obs_source_registry();
};

void TestTtsAudioRouting::test_default_routing()
{
    TtsConfig cfg;
    cfg.enabled = true;

    // 默认配置下：Normal, Gift, SC, Guard, Entry 默认双通开启，Like 默认关闭
    TtsOutputChannel normal_mask = cfg.calculate_channels(TtsPriority::Normal);
    QVERIFY(normal_mask == TtsOutputChannel::Both);

    TtsOutputChannel sc_mask = cfg.calculate_channels(TtsPriority::SuperChat);
    QVERIFY(sc_mask == TtsOutputChannel::Both);

    TtsOutputChannel like_mask = cfg.calculate_channels(TtsPriority::Like);
    QVERIFY(like_mask == TtsOutputChannel::None);
}

void TestTtsAudioRouting::test_custom_matrix_routing()
{
    TtsConfig cfg;
    cfg.enabled = true;

    // 进房欢迎：仅本机设备播放（主播听），不推流给观众
    cfg.to_device.entry = true;
    cfg.to_obs.entry = false;
    TtsOutputChannel entry_mask = cfg.calculate_channels(TtsPriority::Entry);
    QVERIFY(entry_mask == TtsOutputChannel::Device);

    // 普通弹幕：仅推流给观众，主播耳机不播
    cfg.to_device.danmaku = false;
    cfg.to_obs.danmaku = true;
    TtsOutputChannel danmaku_mask = cfg.calculate_channels(TtsPriority::Normal);
    QVERIFY(danmaku_mask == TtsOutputChannel::Obs);

    // 大航海上舰：两端都播
    cfg.to_device.guard = true;
    cfg.to_obs.guard = true;
    TtsOutputChannel guard_mask = cfg.calculate_channels(TtsPriority::Guard);
    QVERIFY(guard_mask == TtsOutputChannel::Both);
}

void TestTtsAudioRouting::test_global_channel_switch()
{
    TtsConfig cfg;
    cfg.enabled = true;

    // 关闭本机通道总开关
    cfg.device_enabled = false;
    cfg.obs_enabled = true;
    TtsOutputChannel mask = cfg.calculate_channels(TtsPriority::Normal);
    QVERIFY(mask == TtsOutputChannel::Obs);

    // 关闭 OBS 通道总开关
    cfg.device_enabled = true;
    cfg.obs_enabled = false;
    mask = cfg.calculate_channels(TtsPriority::Normal);
    QVERIFY(mask == TtsOutputChannel::Device);

    // TTS 总开关关闭
    cfg.enabled = false;
    mask = cfg.calculate_channels(TtsPriority::Normal);
    QVERIFY(mask == TtsOutputChannel::None);
}

void TestTtsAudioRouting::test_config_backward_compatibility()
{
    // 旧版配置：仅有 read_* 扁平字段，迁移应继承到两个通道
    json legacy_json = json::parse(R"({
        "tts": {
            "enabled": true,
            "volume": 80,
            "read_danmaku": true,
            "read_gift": false,
            "read_sc": true,
            "read_guard": true,
            "read_entry": false,
            "read_like": false
        }
    })");

    TtsConfigData data;
    const auto &tj = legacy_json["tts"];
    data.enabled = tj.value("enabled", false);
    data.volume = tj.value("volume", 100);
    data.device_enabled = tj.value("device_enabled", true);
    data.audio_device_id = tj.value("audio_device_id", "");
    data.device_volume = tj.value("device_volume", data.volume);
    data.obs_enabled = tj.value("obs_enabled", true);

    // 调用生产迁移函数，而不是在测试中复制实现
    ConfigManager::parse_tts_routing(tj, data);

    QVERIFY(data.device_enabled);
    QVERIFY(data.obs_enabled);
    QCOMPARE(data.device_volume, 80);
    QVERIFY(data.to_device.danmaku);
    QVERIFY(!data.to_device.gift); // 原配置为 false
    QVERIFY(data.to_device.sc);
    QVERIFY(!data.to_device.entry); // 原配置为 false
    QVERIFY(data.to_obs.danmaku);
    QVERIFY(!data.to_obs.gift);
    QVERIFY(data.to_obs.sc);

    // 新版配置：显式 to_device / to_obs 优先于旧 read_*
    json modern_json = json::parse(R"({
        "tts": {
            "read_danmaku": true,
            "to_device": {"danmaku": false, "gift": true, "sc": false, "guard": true, "entry": false, "like": true},
            "to_obs": {"danmaku": true, "gift": false, "sc": true, "guard": false, "entry": true, "like": false}
        }
    })");
    TtsConfigData modern;
    ConfigManager::parse_tts_routing(modern_json["tts"], modern);
    QVERIFY(!modern.to_device.danmaku);
    QVERIFY(modern.to_device.like);
    QVERIFY(modern.to_obs.danmaku);
    QVERIFY(!modern.to_obs.gift);
    QVERIFY(modern.to_obs.entry);

    // 部分迁移：只有 to_device，to_obs 回退旧 read_*（缺省 true）
    json partial_json = json::parse(R"({
        "tts": {
            "read_gift": false,
            "to_device": {"danmaku": true, "gift": true, "sc": true, "guard": true, "entry": true, "like": false}
        }
    })");
    TtsConfigData partial;
    ConfigManager::parse_tts_routing(partial_json["tts"], partial);
    QVERIFY(partial.to_device.gift);
    QVERIFY(!partial.to_obs.gift); // read_gift=false 回退
}

void TestTtsAudioRouting::test_obs_source_registry()
{
    auto &reg = ObsAudioSourceRegistry::instance();

    // 初始状态下假定无活动源
    auto *dummy_source1 = reinterpret_cast<obs_source_t *>(uintptr_t(0x1000));
    auto *dummy_source2 = reinterpret_cast<obs_source_t *>(uintptr_t(0x2000));

    reg.add_source(dummy_source1);
    reg.add_source(dummy_source2);

    QVERIFY(!reg.has_active_sources());

    // 激活 source1
    reg.set_active(dummy_source1, true);
    QVERIFY(reg.has_active_sources());
    auto active = reg.acquire_active_sources();
    QCOMPARE(active.size(), static_cast<size_t>(1));
    QCOMPARE(active[0], dummy_source1);
    for (auto *source : active) {
        obs_source_release(source);
    }

    // 停用 source1
    reg.set_active(dummy_source1, false);
    QVERIFY(!reg.has_active_sources());

    // 移除 source
    reg.remove_source(dummy_source1);
    reg.remove_source(dummy_source2);
    QVERIFY(!reg.has_active_sources());
}

QTEST_MAIN(TestTtsAudioRouting)
#include "test_tts_audio_routing.moc"

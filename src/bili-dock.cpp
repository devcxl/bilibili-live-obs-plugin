#include "bili-dock.h"
#include "danmaku-settings-dialog.h"
#include "obs-stream-service.h"
#include "tts/tts-settings-dialog.h"

#include <QDialog>
#include <QNetworkReply>

#include <obs-module.h>

// ── BiliDock ──

BiliDock::BiliDock(QWidget *parent)
    : QWidget(parent)
    , obs_stream_(std::make_unique<ObsStreamService>())
{
    net_ = new QNetworkAccessManager(this);
    poll_timer_ = new QTimer(this);
    connect(poll_timer_, &QTimer::timeout, this, &BiliDock::poll_login);
    init_ui();
}

BiliDock::~BiliDock()
{
    restore_obs_stream_service();
}

void BiliDock::set_services(AuthService *auth, LiveService *live,
                             UserService *user, ConfigManager *cfg)
{
    auth_ = auth;
    live_ = live;
    user_ = user;
    cfg_ = cfg;
}

void BiliDock::set_danmaku_ws(DanmakuWebSocket *ws)
{
    danmaku_ws_ = ws;
    if (!ws) return;

    if (danmaku_display_) {
        connect(ws, &DanmakuWebSocket::danmaku_received,
                danmaku_display_, &DanmakuDisplay::append_danmaku);
        connect(ws, &DanmakuWebSocket::gift_received,
                danmaku_display_, &DanmakuDisplay::append_gift);
        connect(ws, &DanmakuWebSocket::super_chat_received,
                danmaku_display_, &DanmakuDisplay::append_super_chat);
        connect(ws, &DanmakuWebSocket::guard_received,
                danmaku_display_, &DanmakuDisplay::append_guard);
        connect(ws, &DanmakuWebSocket::like_received,
                danmaku_display_, &DanmakuDisplay::append_like);
        connect(ws, &DanmakuWebSocket::connection_state_changed,
                this, [this](DanmakuWebSocket::State state, int popularity) {
            danmaku_display_->set_connection_state(state);
            danmaku_display_->set_popularity(popularity);
        });
        connect(danmaku_display_, &DanmakuDisplay::reconnect_requested,
                this, &BiliDock::start_danmaku);
        connect(danmaku_display_, &DanmakuDisplay::disconnect_requested,
                this, &BiliDock::stop_danmaku);
    }

    connect_ws_to_tts();
}

void BiliDock::set_tts_manager(TtsManager *tts)
{
    tts_manager_ = tts;
    if (!tts_manager_) return;

    if (cfg_) {
        const TtsConfig c = cfg_->tts_runtime_config();
        tts_manager_->update_config(c);

        if (tts_toggle_) {
            tts_toggle_->setChecked(c.enabled);
        }
    }

    connect_ws_to_tts();
}

void BiliDock::connect_ws_to_tts()
{
    if (!danmaku_ws_ || !tts_manager_) return;

    connect(danmaku_ws_, &DanmakuWebSocket::danmaku_received,
            tts_manager_, &TtsManager::on_danmaku_received);
    connect(danmaku_ws_, &DanmakuWebSocket::gift_received,
            tts_manager_, &TtsManager::on_gift_received);
    connect(danmaku_ws_, &DanmakuWebSocket::super_chat_received,
            tts_manager_, &TtsManager::on_super_chat_received);
    connect(danmaku_ws_, &DanmakuWebSocket::guard_received,
            tts_manager_, &TtsManager::on_guard_received);
    connect(danmaku_ws_, &DanmakuWebSocket::like_received,
            tts_manager_, &TtsManager::on_like_received);
    connect(danmaku_ws_, &DanmakuWebSocket::entry_received,
            tts_manager_, &TtsManager::on_entry_received);
}

// 锁定上部设置区高度为当前内容所需高度（min==max，任何窗口高度下设置区都不被挤压，
// QSplitter 空间变化全部由弹幕区吸收）。额外加缓冲，避免 GroupBox 标题/边框在 QSS 下被压得过紧。
// 上区内容随登录/开播等状态变化，故在相关变化点调用刷新。
// 返回应用后的固定高度，供 splitter->setSizes() 做初始比例分配。
int BiliDock::reset_upper_height()
{
    if (!upper_) return 0;

    // 先解除上一次的固定高度，否则旧的 minimumSizeHint 可能参与本次计算。
    upper_->setMinimumHeight(0);
    upper_->setMaximumHeight(QWIDGETSIZE_MAX);

    // show()/hide() 后布局更新可能尚未执行，先刷新布局缓存再读取尺寸。
    if (auto *layout = upper_->layout()) {
        layout->invalidate();
        layout->activate();
    }

    const int h = qMax(upper_->sizeHint().height(), upper_->minimumSizeHint().height());
    upper_->setFixedHeight(h + 8);
    return h + 8;
}

void BiliDock::set_logged_out()
{
    btn_start_->hide();
    btn_stop_->hide();
    stream_status_->hide();
    stream_route_group_->hide();
    verify_group_->hide();
    user_face_label_->hide();
    user_face_label_->clear();
    user_info_label_->hide();
    user_detail_label_->hide();
    if (level_progress_) level_progress_->hide();
    if (btn_refresh_user_) btn_refresh_user_->hide();
    parent_combo_->clear();
    sub_combo_->clear();
    title_edit_->clear();
    if (btn_header_logout_) btn_header_logout_->hide();
    if (danmaku_display_) danmaku_display_->hide();
    if (danmaku_ws_) danmaku_ws_->disconnect_from_room();

    reset_upper_height();
}

// ── Danmaku interaction ──

// 发起弹幕连接：开播时 / 恢复开播 / 登录完成 / 已关闭状态下手动点击「连接」时调用。
// 连接成功后若发生网络抖动会由 DanmakuWebSocket 自动退避重连；
// 用户手动点击「关闭」则彻底停止互动且不再自动重连。
void BiliDock::start_danmaku()
{
    if (!danmaku_ws_ || !danmaku_display_) return;

    if (danmaku_ws_->state() != DanmakuWebSocket::State::Closed) {
        danmaku_display_->show();   // 已连接/连接中：仅确保面板可见
        return;
    }

    std::string room_id;
    if (live_) {
        room_id = live_->get_room_id();
    }
    if (room_id.empty() && cfg_ && !cfg_->current_uid.empty()) {
        auto it = cfg_->users.find(cfg_->current_uid);
        if (it != cfg_->users.end()) {
            room_id = it->second.roomId;
        }
    }

    danmaku_display_->show();

    if (room_id.empty()) {
        danmaku_display_->set_status_text("[无直播间]", "color: #F28B82; font-size: 11px; padding: 0 4px;");
        blog(LOG_WARNING, "[danmaku-open] room_id unavailable, cannot enter danmaku interaction");
        return;
    }

    danmaku_ws_->connect_to_room();
}

// 手动关闭弹幕互动：断开连接、结束官方项目，且不再自动重连（面板保留可供翻阅）
void BiliDock::stop_danmaku()
{
    if (!danmaku_ws_ || !danmaku_display_) return;

    danmaku_ws_->disconnect_from_room();
    danmaku_display_->set_connection_state(DanmakuWebSocket::State::Closed);
}

// ── Settings dialogs ──

void BiliDock::open_tts_settings()
{
    if (!cfg_ || !tts_manager_) return;

    TtsSettingsDialog dlg(tts_manager_->config(), tts_manager_, this);
    if (dlg.exec() == QDialog::Accepted) {
        const TtsConfig c = dlg.result_config();
        cfg_->apply_runtime_tts_config(c);
        cfg_->save();
        tts_manager_->update_config(c);
        if (tts_toggle_) {
            tts_toggle_->setChecked(c.enabled);
        }
        status_bar_->setText("TTS 设置已保存");
    }
}

void BiliDock::open_danmaku_settings()
{
    if (!cfg_) return;
    if (!open_danmaku_settings_dialog(this, cfg_)) return;

    status_bar_->setText("开放平台设置已保存，正在重新进入弹幕互动");
    // 设置变更需重建会话：先退出当前互动，再按新配置重连
    if (danmaku_ws_) danmaku_ws_->disconnect_from_room();
    start_danmaku();
}

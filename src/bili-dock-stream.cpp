#include "bili-dock.h"
#include "obs-stream-service.h"

#include <QTimer>

#include <obs-frontend-api.h>

// ── OBS streaming service / route ──

void BiliDock::apply_pending_stream_route()
{
    if (pending_stream_route_ < 0) return;

    int target_route = pending_stream_route_;
    const auto &target_addr = target_route == 0 ? primary_rtmp_addr_ : backup_rtmp_addr_;
    const auto &target_code = target_route == 0 ? primary_rtmp_code_ : backup_rtmp_code_;

    if (obs_stream_->configure(target_addr, target_code)) {
        active_stream_route_ = target_route;
        pending_stream_route_ = -1;
        stream_status_->setText(
            QString("正在连接%1...").arg(stream_route_combo_->itemText(active_stream_route_)));
    } else {
        pending_stream_route_ = -1;
        stream_route_combo_->blockSignals(true);
        stream_route_combo_->setCurrentIndex(active_stream_route_);
        stream_route_combo_->blockSignals(false);
        stream_status_->setText("线路切换失败，正在恢复原线路...");
        stream_status_->setStyleSheet("color:#F28B82;font-size:12px");
    }

    QTimer::singleShot(0, this, [this]() {
        if (bili_live_started_ && !restore_obs_service_pending_)
            obs_frontend_streaming_start();
    });
}

void BiliDock::restore_obs_stream_service()
{
    if (!obs_stream_->overridden()) return;
    obs_stream_->restore();
    restore_obs_service_pending_ = false;
}

void BiliDock::on_obs_streaming_started()
{
    if (!bili_live_started_) return;
    stream_route_combo_->setEnabled(stream_route_combo_->count() > 1);
    stream_status_->setText(
        QString("直播中 — OBS 使用%1").arg(stream_route_combo_->currentText()));
    stream_status_->setStyleSheet("color:#81C784;font-size:12px");
    status_bar_->setText("B站直播与 OBS 推流均已启动");
}

void BiliDock::on_obs_streaming_stopped()
{
    if (pending_stream_route_ >= 0) {
        apply_pending_stream_route();
        return;
    }

    if (restore_obs_service_pending_) {
        restore_obs_stream_service();
        btn_start_->setEnabled(true);
    }

    if (!bili_live_started_) return;
    stream_status_->setText("OBS 推流已停止，B站直播仍可能开启");
    stream_status_->setStyleSheet("color:#F28B82;font-size:12px");
    status_bar_->setText("请点击停止直播关闭 B站直播间");
}

void BiliDock::on_stream_route_changed(int index)
{
    if (!bili_live_started_ || pending_stream_route_ >= 0 || index < 0 ||
        index == active_stream_route_)
        return;
    if (index == 1 && backup_rtmp_addr_.empty()) return;

    pending_stream_route_ = index;
    stream_route_combo_->setEnabled(false);
    stream_status_->setText(
        QString("正在切换到%1...").arg(stream_route_combo_->itemText(index)));
    stream_status_->setStyleSheet("color:#FFB74D;font-size:12px");

    if (obs_frontend_streaming_active())
        obs_frontend_streaming_stop();
    else
        apply_pending_stream_route();
}

// ── Live control ──

void BiliDock::do_start_live()
{
    if (!live_) return;
    if (restore_obs_service_pending_) {
        stream_status_->setText("正在停止上一轮 OBS 推流，请稍候");
        stream_status_->setStyleSheet("color:#FFB74D;font-size:12px");
        stream_status_->show();
        return;
    }
    if (bili_live_started_) {
        stream_status_->setText("B站直播已开启，请先停止当前直播");
        stream_status_->setStyleSheet("color:#F28B82;font-size:12px");
        stream_status_->show();
        return;
    }
    if (obs_frontend_streaming_active()) {
        stream_status_->setText("OBS 已在推流，请先停止当前直播");
        stream_status_->setStyleSheet("color:#F28B82;font-size:12px");
        stream_status_->show();
        return;
    }

    btn_start_->setEnabled(false);
    stream_status_->setText("正在开播...");
    stream_status_->show();

    auto result = live_->start_live(
        parent_combo_->currentText().toStdString(),
        sub_combo_->currentText().toStdString(),
        title_edit_->text().toStdString());

    if (result["code"] == 0 && result.contains("data")) {
        verify_group_->hide();
        auto data = result["data"];
        auto rtmp1 = data["rtmp1"];
        auto rtmp2 = data["rtmp2"];

        primary_rtmp_addr_ = rtmp1["addr"].get<std::string>();
        primary_rtmp_code_ = rtmp1["code"].get<std::string>();
        backup_rtmp_addr_ = rtmp2["addr"].get<std::string>();
        backup_rtmp_code_ = rtmp2["code"].get<std::string>();

        stream_route_combo_->blockSignals(true);
        stream_route_combo_->clear();
        stream_route_combo_->addItem("主线路");
        if (!backup_rtmp_addr_.empty() && !backup_rtmp_code_.empty())
            stream_route_combo_->addItem("备用线路");
        stream_route_combo_->setCurrentIndex(0);
        stream_route_combo_->setEnabled(false);
        stream_route_combo_->blockSignals(false);
        active_stream_route_ = 0;
        pending_stream_route_ = -1;

        if (!obs_stream_->configure(primary_rtmp_addr_, primary_rtmp_code_)) {
            auto rollback = live_->stop_live();
            bili_live_started_ = rollback["code"] != 0;
            stream_status_->setText(
                rollback["code"] == 0
                    ? "OBS 推流配置失败，已回滚 B站开播"
                    : "OBS 推流配置失败，且 B站开播回滚失败，请手动停播");
            stream_status_->setStyleSheet("color:#F28B82;font-size:12px");
            status_bar_->setText("自动配置 OBS 失败");
            if (bili_live_started_) {
                btn_start_->hide();
                btn_stop_->setEnabled(true);
                btn_stop_->show();
            }
            btn_start_->setEnabled(true);
            return;
        }

        bili_live_started_ = true;
        start_danmaku();
        QTimer::singleShot(0, this, [this]() {
            if (bili_live_started_ && !restore_obs_service_pending_)
                obs_frontend_streaming_start();
        });
        stream_route_group_->show();
        reset_upper_height();

        btn_start_->hide();
        btn_stop_->setEnabled(true);
        btn_stop_->show();
        stream_status_->setText("B站已开播 — 等待 OBS 推流启动");
        stream_status_->setStyleSheet("color:#81C784;font-size:12px");
        status_bar_->setText("直播已开启 — OBS 推流已自动配置");

    } else if (result["code"] == 60024 || result["code"] == 60043) {
        QString qr = QString::fromStdString(result.value("qr", ""));
        stream_status_->setText("需要人脸验证, 请扫描下方二维码");
        stream_status_->setStyleSheet("color:#FFB74D;font-size:12px");
        status_bar_->setText("验证完成后重新点击开播");
        show_verify_qr(qr);
    } else {
        stream_status_->setText(
            QString("开播失败: %1").arg(QString::fromStdString(result.value("msg", "未知错误"))));
        stream_status_->setStyleSheet("color:#F28B82;font-size:12px");
    }
    btn_start_->setEnabled(true);
}

void BiliDock::do_stop_live()
{
    if (!live_ || !bili_live_started_) return;
    btn_stop_->setEnabled(false);
    auto result = live_->stop_live();
    if (result["code"] == 0) {
        bili_live_started_ = false;
        if (danmaku_ws_ && danmaku_display_) {
            danmaku_ws_->disconnect_from_room();
            danmaku_display_->hide();
        }
        pending_stream_route_ = -1;
        stream_route_combo_->setEnabled(false);
        if (obs_frontend_streaming_active()) {
            restore_obs_service_pending_ = true;
            obs_frontend_streaming_stop();
        } else {
            restore_obs_stream_service();
        }

        btn_stop_->hide();
        btn_start_->show();
        btn_start_->setEnabled(!restore_obs_service_pending_);
        stream_route_group_->hide();
        reset_upper_height();
        primary_rtmp_addr_.clear();
        primary_rtmp_code_.clear();
        backup_rtmp_addr_.clear();
        backup_rtmp_code_.clear();
        stream_status_->setText("已停止直播");
        stream_status_->setStyleSheet("color:#888;font-size:12px");
        status_bar_->setText("直播已停止");
    } else {
        btn_stop_->setEnabled(true);
        stream_status_->setText("B站停播失败，请重试");
        stream_status_->setStyleSheet("color:#F28B82;font-size:12px");
    }
}

void BiliDock::restore_live_state()
{
    if (!live_ || !user_ || !user_->has_valid_session()) return;

    auto result = live_->check_live_status();
    if (result["code"] != 0 || !result["is_live"].get<bool>()) return;

    bili_live_started_ = true;

    btn_start_->hide();
    btn_stop_->setEnabled(true);
    btn_stop_->show();
    stream_status_->setText("直播中 — OBS 已重启，推流未连接");
    stream_status_->setStyleSheet("color:#FFB74D;font-size:12px");
    stream_status_->show();
    status_bar_->setText("B站直播仍在进行，OBS 推流已中断");

    reset_upper_height();

    // 连接编排统一走 start_danmaku()（含配置回退与无直播间提示），不随意清空可能已收到的弹幕
    start_danmaku();
}

#include "bili-dock.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPixmap>
#include <thread>

// ── Login ──

void BiliDock::start_login()
{
    if (!auth_) return;
    btn_login_->setEnabled(false);
    btn_login_->setText("获取中...");

    auto result = auth_->get_login_qrcode();
    if (result["code"] != 0) {
        set_login_error("获取二维码失败");
        return;
    }

    qrcode_key_ = QString::fromStdString(result["data"]["qrcode_key"].get<std::string>());
    QString login_url = QString::fromStdString(result["data"]["url"].get<std::string>());

    btn_login_->hide();
    show_qr_in_label(login_qr_, login_url);
    login_status_->setText("请使用 Bilibili 客户端扫码登录");
    login_status_->show();
    reset_upper_height();
    poll_count_ = 0;
    poll_timer_->start(2000);
}

void BiliDock::poll_login()
{
    if (polling_in_flight_ || !auth_ || qrcode_key_.isEmpty()) return;
    polling_in_flight_ = true;
    poll_count_++;

    std::string key = qrcode_key_.toStdString();
    AuthService *auth = auth_;

    std::thread([this, auth, key]() {
        json result = auth->poll_login_status(key);
        QMetaObject::invokeMethod(this, [this, result = std::move(result)]() {
            polling_in_flight_ = false;
            handle_poll_login_result(result);
        }, Qt::QueuedConnection);
    }).detach();
}

void BiliDock::handle_poll_login_result(const json &result)
{
    int code = result.value("code", -1);

    if (code == 0) {
        poll_timer_->stop();
        on_login_done(QJsonDocument::fromJson(
            QByteArray::fromStdString(result["data"].dump())).object());
    } else if (code == 86038) {
        poll_timer_->stop();
        set_login_error("二维码已过期");
    } else if (code == 86090) {
        login_status_->setText("已扫码，请在手机上确认...");
    } else if (poll_count_ >= 150) {
        poll_timer_->stop();
        set_login_error("登录超时");
    } else if (code < 0) {
        poll_timer_->stop();
        set_login_error(QString::fromStdString(result.value("msg", "")));
    }
}

void BiliDock::on_login_done(const QJsonObject &data)
{
    hide_login_ui();
    verify_group_->hide();
    update_user_display(data);
    load_partitions();
    btn_start_->show();

    restoring_ = true;
    title_edit_->setText(data["last_title"].toString());
    auto names = data["last_area_name"].toArray();
    if (names.size() >= 1)
        parent_combo_->setCurrentText(names[0].toString());
    if (names.size() >= 2)
        sub_combo_->setCurrentText(names[1].toString());
    restoring_ = false;

    btn_header_logout_->show();
    status_bar_->setText("已登录 — 就绪");

    reset_upper_height();

    // 默认启用弹幕：登录完成后立即自动连接直播间弹幕并显示
    start_danmaku();
}

static QString format_count(qint64 n)
{
    if (n >= 10000)
        return QString::number(n / 10000.0, 'f', 1) + "万";
    return QString::number(n);
}

void BiliDock::update_user_display(const QJsonObject &data)
{
    user_info_label_->setText(
        QString("%1  Lv.%2")
            .arg(data["uname"].toString())
            .arg(data["level"].toInt()));
    user_info_label_->show();

    user_detail_label_->setText(
        QString("UID: %1  |  房间: %2\n关注 %3 · 粉丝 %4 · 动态 %5  |  硬币 %6 · B币 %7")
            .arg(data["uid"].toString())
            .arg(data["roomId"].toString())
            .arg(format_count(data["following"].toInt()))
            .arg(format_count(data["follower"].toInt()))
            .arg(format_count(data["dynamic_count"].toInt()))
            .arg(format_count(data["money"].toInt()))
            .arg(data["bcoin"].toInt()));
    user_detail_label_->show();

    // 升级经验条（当前经验 / 升级所需经验）
    int cur_exp = data["current_exp"].toInt();
    int next_exp = data["next_exp"].toInt();
    if (next_exp > 0) {
        level_progress_->setRange(0, next_exp);
        level_progress_->setValue(cur_exp);
        level_progress_->setFormat(QString("经验 %1 / %2").arg(cur_exp).arg(next_exp));
        level_progress_->show();
    } else {
        level_progress_->hide();
    }

    if (btn_refresh_user_) btn_refresh_user_->show();

    QString face = data["face"].toString();
    if (!face.isEmpty()) {
        QNetworkRequest req{QUrl(face)};
        req.setRawHeader("Referer", "https://www.bilibili.com/");
        auto *reply = net_->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            on_face_reply(reply);
        });
    }
}

void BiliDock::on_face_reply(QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) return;

    QPixmap pix;
    pix.loadFromData(reply->readAll());
    if (pix.isNull()) return;

    user_face_label_->setPixmap(pix.scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    user_face_label_->show();
}

void BiliDock::set_login_error(const QString &msg)
{
    polling_in_flight_ = false;
    hide_login_ui();
    btn_login_->setEnabled(true);
    btn_login_->setText("扫码登录");
    btn_login_->show();
    status_bar_->setText(msg);
    reset_upper_height();
}

void BiliDock::show_verify_qr(const QString &url)
{
    verify_group_->show();
    reset_upper_height();
    show_qr_in_label(verify_qr_, url);
}

void BiliDock::hide_login_ui()
{
    login_qr_->hide();
    login_status_->hide();
    btn_login_->hide();
}

// ── Account management ──

void BiliDock::do_logout()
{
    std::string uid = cfg_->current_uid;
    if (uid.empty() || !user_) return;

    auto result = user_->logout(uid);
    set_logged_out();
    btn_login_->show();
    if (result.value("server_logout", false)) {
        status_bar_->setText("已登出");
    } else {
        status_bar_->setText("已登出（B站会话注销失败，凭据可能仍有效）");
    }
}

// 刷新当前用户信息（自动刷新静默降级；手动刷新由调用方决定是否提示失败）
bool BiliDock::do_refresh_account()
{
    if (!user_ || !user_->has_valid_session()) return false;

    auto result = user_->refresh_current_user();
    if (result["code"] == 0 && result.contains("data")) {
        QJsonObject data = QJsonDocument::fromJson(
            QByteArray::fromStdString(result["data"].dump())).object();
        update_user_display(data);
        status_bar_->setText("账户信息已更新");
        return true;
    }
    return false;
}

void BiliDock::refresh_account_info()
{
    do_refresh_account();   // 自动刷新：失败静默降级（保持旧缓存数据）
}

// ── Partitions ──

void BiliDock::load_partitions()
{
    if (!live_) return;
    auto result = live_->get_partitions();
    partition_cache_.clear();

    auto data = result["data"];
    parent_combo_->blockSignals(true);
    parent_combo_->clear();
    parent_combo_->addItem("");

    for (auto it = data.begin(); it != data.end(); ++it) {
        std::string parent = it.key();
        parent_combo_->addItem(QString::fromStdString(parent));
        std::vector<std::string> subs;
        for (auto &s : it.value())
            subs.push_back(s.get<std::string>());
        partition_cache_[parent] = subs;
    }
    parent_combo_->blockSignals(false);
}

void BiliDock::on_parent_area_changed(const QString &name)
{
    sub_combo_->blockSignals(true);
    sub_combo_->clear();
    if (!name.isEmpty()) {
        auto it = partition_cache_.find(name.toStdString());
        if (it != partition_cache_.end()) {
            sub_combo_->addItem("");
            for (auto &s : it->second)
                sub_combo_->addItem(QString::fromStdString(s));
        }
    }
    sub_combo_->blockSignals(false);
}

void BiliDock::on_sub_area_changed(const QString &name)
{
    if (restoring_ || name.isEmpty() || !live_) return;
    auto parent = parent_combo_->currentText();
    if (parent.isEmpty()) return;

    auto result = live_->update_area(parent.toStdString(), name.toStdString());
    if (result["code"] == 0)
        status_bar_->setText(QString("分区已更新: %1 / %2").arg(parent, name));
    else
        status_bar_->setText(
            QString("分区更新失败: %1").arg(QString::fromStdString(result.value("msg", ""))));
}

void BiliDock::on_title_edited()
{
    if (restoring_ || !live_) return;
    auto title = title_edit_->text();
    if (title.isEmpty()) return;

    auto result = live_->update_title(title.toStdString());
    if (result["code"] == 0)
        status_bar_->setText("标题已更新");
    else
        status_bar_->setText(
            QString("标题更新失败: %1").arg(QString::fromStdString(result.value("msg", ""))));
}

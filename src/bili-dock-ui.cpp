#include "bili-dock.h"

#include <QHBoxLayout>
#include <QImage>
#include <QPixmap>
#include <QSplitter>

#include <qrencode.h>

// ── QR pixmap generator (local, no network) ──

static QPixmap qr_pixmap(const QString &text, int size = 200)
{
    QPixmap pix;
    QRcode *qr = QRcode_encodeString(text.toUtf8().constData(), 0, QR_ECLEVEL_M, QR_MODE_8, 1);
    if (!qr) return pix;

    int margin = 4;
    int qr_size = qr->width;
    int pixel_size = (size - 2 * margin) / qr_size;
    int img_size = qr_size * pixel_size + 2 * margin;

    QImage img(img_size, img_size, QImage::Format_Mono);
    img.fill(1);

    for (int y = 0; y < qr_size; y++) {
        for (int x = 0; x < qr_size; x++) {
            if (qr->data[y * qr_size + x] & 1) {
                for (int py = 0; py < pixel_size; py++)
                    for (int px = 0; px < pixel_size; px++)
                        img.setPixel(margin + x * pixel_size + px, margin + y * pixel_size + py, 0);
            }
        }
    }
    QRcode_free(qr);
    pix = QPixmap::fromImage(img.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    return pix;
}

void BiliDock::show_qr_in_label(QLabel *label, const QString &url)
{
    QPixmap pix = qr_pixmap(url, 200);
    if (!pix.isNull()) {
        label->setPixmap(pix);
        label->show();
    } else {
        login_status_->setText("二维码生成失败");
        login_status_->show();
    }
}

void BiliDock::init_ui()
{
    auto *main = new QVBoxLayout(this);
    main->setContentsMargins(8, 8, 8, 8);
    main->setSpacing(8);

    // 上部设置区容器：固定高度，不参与 QSplitter 拖拽
    auto *upper = new QWidget(this);
    upper_ = upper;
    auto *upper_layout = new QVBoxLayout(upper);
    upper_layout->setContentsMargins(0, 0, 0, 0);
    upper_layout->setSpacing(8);

    // ── Title row ──
    auto *title_row = new QHBoxLayout();
    auto *title_label = new QLabel("B站直播工具 - OBS 插件");
    title_label->setStyleSheet("font-size:15px;font-weight:bold;color:#fff;padding:4px");
    title_row->addWidget(title_label);
    title_row->addStretch();

    btn_header_logout_ = new QPushButton("退出登录");
    btn_header_logout_->setStyleSheet(
        "QPushButton { color:#FFB74D; background:transparent; border:1px solid #FFB74D; "
        "border-radius:4px; padding:2px 12px; font-size:12px; }"
        "QPushButton:hover { background:#FFB74D; color:#1e1e1e; }");
    btn_header_logout_->setFixedHeight(24);
    btn_header_logout_->hide();
    connect(btn_header_logout_, &QPushButton::clicked, this, &BiliDock::do_logout);
    title_row->addWidget(btn_header_logout_);
    upper_layout->addLayout(title_row);

    // ── Login section ──
    auto *login_group = new QGroupBox("账号");
    auto *login_layout = new QVBoxLayout(login_group);

    btn_login_ = new QPushButton("扫码登录");
    connect(btn_login_, &QPushButton::clicked, this, &BiliDock::start_login);
    login_layout->addWidget(btn_login_);

    login_qr_ = new QLabel();
    login_qr_->setAlignment(Qt::AlignCenter);
    login_qr_->setFixedSize(200, 200);
    login_qr_->setStyleSheet("background:white;border:2px solid #669DF6;border-radius:8px");
    login_qr_->hide();
    login_layout->addWidget(login_qr_, 0, Qt::AlignCenter);

    login_status_ = new QLabel();
    login_status_->setAlignment(Qt::AlignCenter);
    login_status_->setStyleSheet("color:#888;font-size:12px");
    login_status_->hide();
    login_layout->addWidget(login_status_);

    auto *user_row = new QHBoxLayout();
    user_face_label_ = new QLabel();
    user_face_label_->setFixedSize(48, 48);
    user_face_label_->setStyleSheet("background:#2d2d2d;border:1px solid #444;border-radius:24px");
    user_face_label_->setScaledContents(true);
    user_face_label_->hide();
    user_row->addWidget(user_face_label_);

    auto *user_col = new QVBoxLayout();
    user_info_label_ = new QLabel();
    user_info_label_->setStyleSheet("color:#FFB74D;font-size:13px;font-weight:bold");
    user_info_label_->hide();
    user_col->addWidget(user_info_label_);
    user_detail_label_ = new QLabel();
    user_detail_label_->setStyleSheet("color:#888;font-size:11px");
    user_detail_label_->hide();
    user_col->addWidget(user_detail_label_);
    level_progress_ = new QProgressBar();
    // 进度条需要容纳经验文字；10px 高度会导致文字与条块重叠。
    level_progress_->setFixedHeight(18);
    level_progress_->setStyleSheet(
        "QProgressBar {"
        "  background:#2d2d2d; border:1px solid #444; border-radius:4px;"
        "  text-align:center; color:#aaa; font-size:10px;"
        "}"
        "QProgressBar::chunk { background:#669DF6; border-radius:3px; }"
    );
    level_progress_->hide();
    user_col->addWidget(level_progress_);
    user_row->addLayout(user_col);
    user_row->addStretch();

    // 账号卡片右上角：手动刷新用户信息按钮
    btn_refresh_user_ = new QPushButton("刷新");
    btn_refresh_user_->setStyleSheet(
        "QPushButton {"
        "  background:#3a3a3a; color:#ccc; border:1px solid #555;"
        "  border-radius:3px; padding:2px 10px; font-size:11px;"
        "}"
        "QPushButton:hover { background:#4a4a4a; }"
        "QPushButton:pressed { background:#333; }"
    );
    btn_refresh_user_->hide();
    connect(btn_refresh_user_, &QPushButton::clicked, this, [this]() {
        if (!do_refresh_account()) {
            status_bar_->setText("账户信息刷新失败");
        }
    });
    user_row->addWidget(btn_refresh_user_, 0, Qt::AlignTop);
    login_layout->addLayout(user_row);
    upper_layout->addWidget(login_group);

    // ── Face verification ──
    verify_group_ = new QGroupBox("人脸验证");
    auto *verify_layout = new QVBoxLayout(verify_group_);
    verify_qr_ = new QLabel();
    verify_qr_->setAlignment(Qt::AlignCenter);
    verify_qr_->setFixedSize(200, 200);
    verify_qr_->setStyleSheet("background:white;border:2px solid #F28B82;border-radius:8px");
    verify_layout->addWidget(verify_qr_, 0, Qt::AlignCenter);
    auto *verify_hint = new QLabel("请使用 B站 App 扫描完成人脸验证");
    verify_hint->setAlignment(Qt::AlignCenter);
    verify_hint->setStyleSheet("color:#FFB74D;font-size:12px");
    verify_layout->addWidget(verify_hint);
    verify_group_->hide();
    upper_layout->addWidget(verify_group_);

    // ── Stream control ──
    auto *stream_group = new QGroupBox("直播控制");
    auto *stream_layout = new QVBoxLayout(stream_group);

    auto *title_edit_row = new QHBoxLayout();
    title_edit_row->addWidget(new QLabel("标题:"));
    title_edit_ = new QLineEdit();
    title_edit_->setPlaceholderText("输入直播标题...");
    connect(title_edit_, &QLineEdit::editingFinished, this, &BiliDock::on_title_edited);
    title_edit_row->addWidget(title_edit_);
    stream_layout->addLayout(title_edit_row);

    auto *area_row = new QHBoxLayout();
    parent_combo_ = new QComboBox();
    parent_combo_->setPlaceholderText("主分区");
    connect(parent_combo_, &QComboBox::currentTextChanged, this, &BiliDock::on_parent_area_changed);
    area_row->addWidget(parent_combo_);
    sub_combo_ = new QComboBox();
    sub_combo_->setPlaceholderText("子分区");
    connect(sub_combo_, &QComboBox::currentTextChanged, this, &BiliDock::on_sub_area_changed);
    area_row->addWidget(sub_combo_);
    stream_layout->addLayout(area_row);

    auto *btn_row = new QHBoxLayout();
    btn_start_ = new QPushButton("开始直播");
    btn_start_->setObjectName("btnStart");
    connect(btn_start_, &QPushButton::clicked, this, &BiliDock::do_start_live);
    btn_row->addWidget(btn_start_);
    btn_stop_ = new QPushButton("停止直播");
    btn_stop_->setObjectName("btnStop");
    connect(btn_stop_, &QPushButton::clicked, this, &BiliDock::do_stop_live);
    btn_stop_->hide();
    btn_row->addWidget(btn_stop_);
    stream_layout->addLayout(btn_row);

    stream_status_ = new QLabel();
    stream_status_->setAlignment(Qt::AlignCenter);
    stream_status_->setStyleSheet("color:#888;font-size:12px");
    stream_status_->hide();
    stream_layout->addWidget(stream_status_);
    upper_layout->addWidget(stream_group);

    // ── Stream route ──
    stream_route_group_ = new QGroupBox("推流线路");
    auto *route_layout = new QHBoxLayout(stream_route_group_);
    route_layout->addWidget(new QLabel("当前线路:"));
    stream_route_combo_ = new QComboBox();
    connect(stream_route_combo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &BiliDock::on_stream_route_changed);
    route_layout->addWidget(stream_route_combo_);
    stream_route_group_->hide();
    upper_layout->addWidget(stream_route_group_);

    // ── 弹幕区容器（可拖拽调整高度），开关放在底部状态栏一行 ──
    auto *danmaku_pane = new QWidget(this);
    auto *danmaku_layout = new QVBoxLayout(danmaku_pane);
    danmaku_layout->setContentsMargins(0, 0, 0, 0);
    danmaku_layout->setSpacing(0);

    // ── Danmaku display ──
    danmaku_display_ = new DanmakuDisplay();
    danmaku_display_->hide();
    danmaku_layout->addWidget(danmaku_display_);

    status_bar_ = new QLabel("就绪");
    status_bar_->setStyleSheet("color:#666;font-size:11px;padding:2px");

    // ── TTS 播报开关与设置按钮 ──
    tts_toggle_ = new QCheckBox("TTS播报");
    tts_toggle_->setChecked(false);
    tts_toggle_->setToolTip("启用弹幕/礼物/SC 实时语音朗读（需配置 Azure Key）");
    connect(tts_toggle_, &QCheckBox::toggled, this, [this](bool checked) {
        if (tts_manager_) {
            tts_manager_->set_enabled(checked);
        }
        if (cfg_) {
            cfg_->tts.enabled = checked;
            cfg_->save();
        }
    });

    auto *btn_tts_settings = new QPushButton("TTS设置");
    btn_tts_settings->setToolTip("配置 Azure TTS 密钥、音色与播报选项");
    btn_tts_settings->setStyleSheet("QPushButton { padding: 1px 5px; font-size: 11px; }");
    connect(btn_tts_settings, &QPushButton::clicked, this, &BiliDock::open_tts_settings);

    auto *btn_danmaku_settings = new QPushButton("弹幕设置");
    btn_danmaku_settings->setToolTip("配置弹幕协议模式（Open Live 官方直连 / Web）与凭据");
    btn_danmaku_settings->setStyleSheet("QPushButton { padding: 1px 5px; font-size: 11px; }");
    connect(btn_danmaku_settings, &QPushButton::clicked, this, &BiliDock::open_danmaku_settings);

    auto *bottom_row = new QHBoxLayout();
    bottom_row->setContentsMargins(0, 0, 0, 0);
    bottom_row->addWidget(status_bar_);
    bottom_row->addStretch();
    bottom_row->addWidget(tts_toggle_);
    bottom_row->addWidget(btn_tts_settings);
    bottom_row->addSpacing(6);
    bottom_row->addWidget(btn_danmaku_settings);
    // 垂直分割：上方设置区固定高度 / 弹幕区可拖拽调整高度
    auto *splitter = new QSplitter(Qt::Vertical, this);
    splitter->addWidget(upper_);
    splitter->addWidget(danmaku_pane);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setCollapsible(0, false);
    splitter->setCollapsible(1, false);
    splitter->setHandleWidth(6);
    splitter->setStyleSheet("QSplitter::handle { background:#3a3a3a; }");
    main->addWidget(splitter);
    main->addLayout(bottom_row);

    set_logged_out();

    // dock 尚未加入 OBS 主窗口时没有最终尺寸，立即测量会拿到未布局的默认值，
    // 等布局完成后再测量一次，并按“上区内容高度 / 弹幕区 320”分配；
    // 空间不足时 setSizes 按约束缩放，弹幕区（无最小高度）先被压缩，设置区不受挤压。
    QTimer::singleShot(0, this, [this, splitter]() {
        splitter->setSizes({reset_upper_height(), 320});
    });
}

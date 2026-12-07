#include "tts-settings-dialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QDialogButtonBox>
#include <QMediaDevices>
#include <QAudioDevice>
#include <algorithm>

TtsSettingsDialog::TtsSettingsDialog(const TtsConfig &initial, TtsManager *tts_mgr, QWidget *parent)
    : QDialog(parent), initial_config_(initial), tts_mgr_(tts_mgr)
{
    setWindowTitle("弹幕语音播报 (TTS) 设置与多通道分流");
    setMinimumWidth(560);

    setup_ui();
    load_values();

    // 监听系统设备热插拔
    auto *mediaDevices = new QMediaDevices(this);
    connect(mediaDevices, &QMediaDevices::audioOutputsChanged,
            this, &TtsSettingsDialog::refresh_audio_devices);
}

void TtsSettingsDialog::setup_ui()
{
    auto *main_layout = new QVBoxLayout(this);
    main_layout->setSpacing(12);

    // 1. 基础服务凭证与语音
    auto *grp_basic = new QGroupBox("Azure Speech 服务配置与音色");
    auto *form = new QFormLayout(grp_basic);

    auto *key_row = new QHBoxLayout();
    key_edit_ = new QLineEdit();
    key_edit_->setEchoMode(QLineEdit::Password);
    key_edit_->setPlaceholderText("填入 32 位 Azure Speech Key");
    auto *btn_toggle_echo = new QPushButton("👁");
    btn_toggle_echo->setFixedWidth(36);
    btn_toggle_echo->setToolTip("显示/隐藏 Key");
    connect(btn_toggle_echo, &QPushButton::clicked, [this]() {
        key_edit_->setEchoMode(key_edit_->echoMode() == QLineEdit::Password ? QLineEdit::Normal : QLineEdit::Password);
    });
    key_row->addWidget(key_edit_);
    key_row->addWidget(btn_toggle_echo);
    form->addRow("Azure Key:", key_row);

    region_combo_ = new QComboBox();
    region_combo_->setEditable(true);
    region_combo_->addItems({"eastasia", "southeastasia", "japaneast", "centralus", "eastus", "westus", "westeurope"});
    form->addRow("服务区域 (Region):", region_combo_);

    voice_combo_ = new QComboBox();
    struct VoiceItem { QString label; QString id; };
    std::vector<VoiceItem> voices = {
        {"晓晓 (活泼女声)", "zh-CN-XiaoxiaoNeural"},
        {"云希 (阳光男声)", "zh-CN-YunxiNeural"},
        {"云健 (沉稳男声)", "zh-CN-YunjianNeural"},
        {"晓伊 (温柔女声)", "zh-CN-XiaoyiNeural"},
        {"云夏 (少年男声)", "zh-CN-YunxiaNeural"},
        {"晓北 (东北话女声)", "zh-CN-liaoning-XiaobeiNeural"},
        {"晓妮 (陕西话女声)", "zh-CN-shaanxi-XiaoniNeural"},
        {"晓辰 (台湾国语)", "zh-TW-HsiaoChenNeural"},
        {"晓佳 (粤语女声)", "zh-HK-HiuGaaiNeural"}
    };
    for (const auto &v : voices) {
        voice_combo_->addItem(v.label, v.id);
    }
    form->addRow("音色选择 (Voice):", voice_combo_);

    auto *rate_layout = new QHBoxLayout();
    rate_slider_ = new QSlider(Qt::Horizontal);
    rate_slider_->setRange(-50, 50);
    rate_slider_->setSingleStep(5);
    rate_val_label_ = new QLabel("0%");
    rate_val_label_->setFixedWidth(45);
    connect(rate_slider_, &QSlider::valueChanged, [this](int val) {
        rate_val_label_->setText(QString("%1%").arg(val >= 0 ? QString("+%1").arg(val) : QString::number(val)));
    });
    rate_layout->addWidget(rate_slider_);
    rate_layout->addWidget(rate_val_label_);
    form->addRow("语速调节 (Rate):", rate_layout);

    auto *vol_layout = new QHBoxLayout();
    vol_slider_ = new QSlider(Qt::Horizontal);
    vol_slider_->setRange(0, 100);
    vol_slider_->setSingleStep(5);
    vol_val_label_ = new QLabel("100%");
    vol_val_label_->setFixedWidth(45);
    connect(vol_slider_, &QSlider::valueChanged, [this](int val) {
        vol_val_label_->setText(QString("%1%").arg(val));
    });
    vol_layout->addWidget(vol_slider_);
    vol_layout->addWidget(vol_val_label_);
    form->addRow("播报音量 (Volume):", vol_layout);
    main_layout->addWidget(grp_basic);

    // 2. 输出通道与设备设置
    auto *grp_channels = new QGroupBox("输出通道与硬件设备");
    auto *chan_layout = new QVBoxLayout(grp_channels);

    // 通道 A：本机设备
    auto *dev_row = new QHBoxLayout();
    chk_device_ = new QCheckBox("启用本机硬件播放 (主播耳机/音箱)");
    dev_row->addWidget(chk_device_);
    dev_row->addSpacing(12);
    combo_device_ = new QComboBox();
    combo_device_->setMinimumWidth(200);
    dev_row->addWidget(new QLabel("设备:"));
    dev_row->addWidget(combo_device_, 1);
    chan_layout->addLayout(dev_row);

    auto *dev_vol_row = new QHBoxLayout();
    dev_vol_row->addSpacing(24);
    dev_vol_row->addWidget(new QLabel("耳机/设备音量:"));
    dev_vol_slider_ = new QSlider(Qt::Horizontal);
    dev_vol_slider_->setRange(0, 100);
    dev_vol_slider_->setSingleStep(5);
    dev_vol_val_label_ = new QLabel("80%");
    dev_vol_val_label_->setFixedWidth(45);
    connect(dev_vol_slider_, &QSlider::valueChanged, [this](int val) {
        dev_vol_val_label_->setText(QString("%1%").arg(val));
    });
    dev_vol_row->addWidget(dev_vol_slider_);
    dev_vol_row->addWidget(dev_vol_val_label_);
    chan_layout->addLayout(dev_vol_row);

    // 通道 B：OBS 混音推流源
    auto *obs_row = new QHBoxLayout();
    chk_obs_ = new QCheckBox("启用 OBS 混音推流源 (独立推子，观众听到)");
    obs_status_label_ = new QLabel();
    bool has_active = tts_mgr_ && tts_mgr_->has_active_obs_source();
    if (has_active) {
        obs_status_label_->setText("<font color='green'>● OBS 源已在当前场景就绪</font>");
    } else {
        obs_status_label_->setText("<font color='gray'>提示: 请在 OBS 来源中添加“B站弹幕机语音”源</font>");
    }
    obs_row->addWidget(chk_obs_);
    obs_row->addSpacing(12);
    obs_row->addWidget(obs_status_label_, 1);
    chan_layout->addLayout(obs_row);

    main_layout->addWidget(grp_channels);

    // 3. 播报分流路由矩阵
    auto *grp_matrix = new QGroupBox("播报内容分流路由矩阵");
    auto *matrix_layout = new QGridLayout(grp_matrix);
    matrix_layout->setColumnStretch(0, 2);
    matrix_layout->setColumnStretch(1, 2);
    matrix_layout->setColumnStretch(2, 2);

    matrix_layout->addWidget(new QLabel("<b>事件类型</b>"), 0, 0);
    matrix_layout->addWidget(new QLabel("<b>本机设备播放 (主播)</b>"), 0, 1);
    matrix_layout->addWidget(new QLabel("<b>OBS 推流输出 (观众)</b>"), 0, 2);

    static const char *const row_labels[6] = {
        "普通弹幕", "礼物送礼", "SC 醒目留言", "大航海上舰/开通", "进房欢迎", "点赞感谢"
    };
    for (int i = 0; i < 6; ++i) {
        QWidget *label_widget = nullptr;
        if (i == 4) {
            auto *entry_row = new QWidget();
            auto *entry_layout = new QHBoxLayout(entry_row);
            entry_layout->setContentsMargins(0, 0, 0, 0);
            entry_layout->addWidget(new QLabel(row_labels[i]));
            entry_filter_combo_ = new QComboBox();
            entry_filter_combo_->addItem("全部观众", 0);
            entry_filter_combo_->addItem("仅佩戴粉丝勋章", 1);
            entry_filter_combo_->addItem("仅大航海(舰长等)", 2);
            entry_layout->addWidget(entry_filter_combo_);
            label_widget = entry_row;
        } else {
            label_widget = new QLabel(row_labels[i]);
        }
        matrix_layout->addWidget(label_widget, i + 1, 0);

        dev_checks_.boxes[i] = new QCheckBox("本机播放");
        obs_checks_.boxes[i] = new QCheckBox("OBS 推流");
        matrix_layout->addWidget(dev_checks_.boxes[i], i + 1, 1);
        matrix_layout->addWidget(obs_checks_.boxes[i], i + 1, 2);
    }

    // 智能合并
    chk_merge_ = new QCheckBox("智能合并连续短弹幕/进房/点赞 (节省 Azure 额度与提升播报连贯度)");
    matrix_layout->addWidget(chk_merge_, 7, 0, 1, 3);

    main_layout->addWidget(grp_matrix);

    // 联动逻辑
    connect(chk_device_, &QCheckBox::toggled, [this](bool on) {
        combo_device_->setEnabled(on);
        dev_vol_slider_->setEnabled(on);
        dev_checks_.set_enabled(on);
    });
    connect(chk_obs_, &QCheckBox::toggled, [this](bool on) {
        obs_checks_.set_enabled(on);
    });

    // 4. 操作与测试按钮
    auto *act_row = new QHBoxLayout();
    auto *btn_test = new QPushButton("试听测试");
    auto *btn_clear = new QPushButton("停止并清空队列");
    connect(btn_test, &QPushButton::clicked, this, &TtsSettingsDialog::on_test_speak);
    connect(btn_clear, &QPushButton::clicked, this, &TtsSettingsDialog::on_clear_queue);
    act_row->addWidget(btn_test);
    act_row->addWidget(btn_clear);
    act_row->addStretch();
    main_layout->addLayout(act_row);

    auto *btn_box = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    connect(btn_box, &QDialogButtonBox::accepted, this, &TtsSettingsDialog::on_save);
    connect(btn_box, &QDialogButtonBox::rejected, this, &TtsSettingsDialog::reject);
    main_layout->addWidget(btn_box);
}

void TtsSettingsDialog::refresh_audio_devices()
{
    QString current_selected = combo_device_->currentData().toString();
    combo_device_->clear();
    combo_device_->addItem("系统默认输出设备", "");

    const auto devices = QMediaDevices::audioOutputs();
    int target_idx = 0;
    int idx = 1;
    for (const auto &dev : devices) {
        QString dev_id = QString::fromUtf8(dev.id());
        QString desc = dev.description();
        if (dev.isDefault()) {
            desc += " (系统默认)";
        }
        combo_device_->addItem(desc, dev_id);
        if (!current_selected.isEmpty() && dev_id == current_selected) {
            target_idx = idx;
        }
        idx++;
    }
    combo_device_->setCurrentIndex(target_idx);
}

void TtsSettingsDialog::load_values()
{
    key_edit_->setText(initial_config_.key);

    int reg_idx = region_combo_->findText(initial_config_.region);
    if (reg_idx >= 0) region_combo_->setCurrentIndex(reg_idx);
    else region_combo_->setEditText(initial_config_.region);

    int voice_idx = voice_combo_->findData(initial_config_.voice);
    if (voice_idx >= 0) voice_combo_->setCurrentIndex(voice_idx);

    QString rate_text = initial_config_.rate;
    rate_text.remove('%');
    int cur_rate = rate_text.toInt();
    rate_slider_->setValue(cur_rate);
    rate_val_label_->setText(QString("%1%").arg(cur_rate >= 0 ? QString("+%1").arg(cur_rate) : QString::number(cur_rate)));

    vol_slider_->setValue(initial_config_.volume);
    vol_val_label_->setText(QString("%1%").arg(initial_config_.volume));

    // 通道状态
    chk_device_->setChecked(initial_config_.device_enabled);
    refresh_audio_devices();
    int dev_idx = combo_device_->findData(initial_config_.audio_device_id);
    if (dev_idx >= 0) combo_device_->setCurrentIndex(dev_idx);
    combo_device_->setEnabled(initial_config_.device_enabled);

    dev_vol_slider_->setValue(initial_config_.device_volume);
    dev_vol_val_label_->setText(QString("%1%").arg(initial_config_.device_volume));
    dev_vol_slider_->setEnabled(initial_config_.device_enabled);

    chk_obs_->setChecked(initial_config_.obs_enabled);

    dev_checks_.set(initial_config_.to_device);
    obs_checks_.set(initial_config_.to_obs);

    entry_filter_combo_->setCurrentIndex(
        std::clamp(static_cast<int>(initial_config_.entry_filter), 0, 2));
    chk_merge_->setChecked(initial_config_.merge_enabled);

    // 触发联动状态
    combo_device_->setEnabled(chk_device_->isChecked());
    dev_checks_.set_enabled(chk_device_->isChecked());
    obs_checks_.set_enabled(chk_obs_->isChecked());
}

TtsConfig TtsSettingsDialog::build_config() const
{
    TtsConfig c = initial_config_;
    c.key = key_edit_->text().trimmed();
    c.region = region_combo_->currentText().trimmed();
    c.voice = voice_combo_->currentData().toString();
    int r = rate_slider_->value();
    c.rate = QString("%1%").arg(r >= 0 ? QString("+%1").arg(r) : QString::number(r));
    c.volume = vol_slider_->value();

    c.device_enabled = chk_device_->isChecked();
    c.audio_device_id = combo_device_->currentData().toString();
    c.device_volume = dev_vol_slider_->value();
    c.to_device = dev_checks_.rules();

    c.obs_enabled = chk_obs_->isChecked();
    c.to_obs = obs_checks_.rules();

    c.entry_filter = static_cast<TtsEntryFilter>(entry_filter_combo_->currentData().toInt());
    c.merge_enabled = chk_merge_->isChecked();
    return c;
}

void TtsSettingsDialog::on_save()
{
    result_config_ = build_config();
    accept();
}

void TtsSettingsDialog::reject()
{
    // 试听会临时替换运行时配置；取消/关闭时必须整体回滚。
    if (tts_mgr_) {
        tts_mgr_->update_config(initial_config_);
    }
    QDialog::reject();
}

void TtsSettingsDialog::on_test_speak()
{
    if (!tts_mgr_) return;

    TtsConfig preview = build_config();
    preview.enabled = true; // 试听需要绕过 TTS 总开关
    tts_mgr_->update_config(preview);
    tts_mgr_->test_speak("感谢关注哔哩哔哩直播间，祝主播开播大吉！");
}

TtsRoutingRules TtsSettingsDialog::RoutingCheckBoxGroup::rules() const
{
    return {
        boxes[0]->isChecked(), // 普通弹幕
        boxes[1]->isChecked(), // 礼物
        boxes[2]->isChecked(), // SC
        boxes[3]->isChecked(), // 上舰
        boxes[4]->isChecked(), // 进房
        boxes[5]->isChecked(), // 点赞
    };
}

void TtsSettingsDialog::RoutingCheckBoxGroup::set(const TtsRoutingRules &rules)
{
    boxes[0]->setChecked(rules.danmaku);
    boxes[1]->setChecked(rules.gift);
    boxes[2]->setChecked(rules.sc);
    boxes[3]->setChecked(rules.guard);
    boxes[4]->setChecked(rules.entry);
    boxes[5]->setChecked(rules.like);
}

void TtsSettingsDialog::RoutingCheckBoxGroup::set_enabled(bool enabled)
{
    for (auto *box : boxes) {
        box->setEnabled(enabled);
    }
}

void TtsSettingsDialog::on_clear_queue()
{
    if (tts_mgr_) {
        tts_mgr_->stop_and_clear();
    }
}

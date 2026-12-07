#pragma once

#include <QDialog>
#include <QLineEdit>
#include <QComboBox>
#include <QSlider>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <array>

#include "tts-manager.h"
#include "tts-types.h"

class TtsSettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit TtsSettingsDialog(const TtsConfig &initial, TtsManager *tts_mgr, QWidget *parent = nullptr);
    ~TtsSettingsDialog() override = default;

    [[nodiscard]] TtsConfig result_config() const { return result_config_; }

public slots:
    void reject() override;

private slots:
    void on_save();
    void on_test_speak();
    void on_clear_queue();
    void refresh_audio_devices();

private:
    // 路由矩阵的一组复选框，避免 12 个并列成员与逐字段重复读写
    struct RoutingCheckBoxGroup {
        std::array<QCheckBox *, 6> boxes{};

        [[nodiscard]] TtsRoutingRules rules() const;
        void set(const TtsRoutingRules &rules);
        void set_enabled(bool enabled);
    };

    void setup_ui();
    void load_values();
    [[nodiscard]] TtsConfig build_config() const;

    TtsConfig initial_config_;
    TtsConfig result_config_;
    TtsManager *tts_mgr_ = nullptr;

    // 凭证与语音
    QLineEdit *key_edit_ = nullptr;
    QComboBox *region_combo_ = nullptr;
    QComboBox *voice_combo_ = nullptr;
    QSlider *rate_slider_ = nullptr;
    QLabel *rate_val_label_ = nullptr;
    QSlider *vol_slider_ = nullptr;
    QLabel *vol_val_label_ = nullptr;

    // 输出通道
    QCheckBox *chk_device_ = nullptr;
    QComboBox *combo_device_ = nullptr;
    QSlider *dev_vol_slider_ = nullptr;
    QLabel *dev_vol_val_label_ = nullptr;
    QCheckBox *chk_obs_ = nullptr;
    QLabel *obs_status_label_ = nullptr;

    // 路由矩阵 - 本机设备 / OBS 推流
    RoutingCheckBoxGroup dev_checks_;
    RoutingCheckBoxGroup obs_checks_;

    // 过滤与合并
    QComboBox *entry_filter_combo_ = nullptr;
    QCheckBox *chk_merge_ = nullptr;
};

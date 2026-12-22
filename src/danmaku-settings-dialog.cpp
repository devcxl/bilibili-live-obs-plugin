#include "danmaku-settings-dialog.h"
#include "config-manager.h"

#include <QDialog>
#include <QObject>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QCheckBox>
#include <QSpinBox>
#include <QDialogButtonBox>

bool open_danmaku_settings_dialog(QWidget *parent, ConfigManager *cfg)
{
    if (!cfg) return false;

    QDialog dlg(parent);
    dlg.setWindowTitle("B站开放平台 (Open Live) 弹幕设置");
    dlg.setMinimumWidth(400);

    auto *layout = new QVBoxLayout(&dlg);

    // 1. 开放平台凭证 GroupBox
    auto *grp_open_live = new QGroupBox("开放平台开发者凭据 (官方直连，100%不丢包)");
    auto *form_open = new QFormLayout(grp_open_live);

    auto *app_id_edit = new QLineEdit();
    if (cfg->danmaku.open_live_app_id > 0) {
        app_id_edit->setText(QString::number(cfg->danmaku.open_live_app_id));
    }
    app_id_edit->setPlaceholderText("项目 App ID（例如: 1681234567890）");
    form_open->addRow("项目 App ID:", app_id_edit);

    auto *ak_edit = new QLineEdit(QString::fromStdString(cfg->danmaku.open_live_access_key));
    ak_edit->setPlaceholderText("Access Key ID");
    form_open->addRow("Access Key ID:", ak_edit);

    auto *sk_row = new QHBoxLayout();
    auto *sk_edit = new QLineEdit(QString::fromStdString(cfg->danmaku.open_live_secret));
    sk_edit->setEchoMode(QLineEdit::Password);
    sk_edit->setPlaceholderText("Access Key Secret");
    auto *btn_toggle_sk = new QPushButton("显示");
    btn_toggle_sk->setFixedWidth(44);
    QObject::connect(btn_toggle_sk, &QPushButton::clicked, &dlg, [sk_edit, btn_toggle_sk]() {
        bool is_pwd = (sk_edit->echoMode() == QLineEdit::Password);
        sk_edit->setEchoMode(is_pwd ? QLineEdit::Normal : QLineEdit::Password);
        btn_toggle_sk->setText(is_pwd ? "隐藏" : "显示");
    });
    sk_row->addWidget(sk_edit);
    sk_row->addWidget(btn_toggle_sk);
    form_open->addRow("Access Key Secret:", sk_row);

    auto *code_edit = new QLineEdit(QString::fromStdString(cfg->danmaku.open_live_code));
    code_edit->setPlaceholderText("主播身份码 (从开始直播或互动应用中心获取)");
    form_open->addRow("主播身份码 (Code):", code_edit);

    layout->addWidget(grp_open_live);

    // 2. 显示与过滤设置
    auto *grp_display = new QGroupBox("弹幕列表展示与过滤");
    auto *form_disp = new QFormLayout(grp_display);

    auto *chk_medal = new QCheckBox("展示粉丝勋章名称与等级");
    chk_medal->setChecked(cfg->danmaku.show_fans_medal);
    form_disp->addRow(chk_medal);

    auto *chk_guard = new QCheckBox("展示大航海身份图标 (舰长/提督/总督)");
    chk_guard->setChecked(cfg->danmaku.show_guard_badge);
    form_disp->addRow(chk_guard);

    auto *spin_max = new QSpinBox();
    spin_max->setRange(100, 5000);
    spin_max->setSingleStep(100);
    spin_max->setValue(cfg->danmaku.max_display_count > 0 ? cfg->danmaku.max_display_count : 1000);
    form_disp->addRow("最大保留历史条数:", spin_max);

    layout->addWidget(grp_display);

    // 3. 对话框底部按钮
    auto *btn_box = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    QObject::connect(btn_box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(btn_box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(btn_box);

    if (dlg.exec() != QDialog::Accepted) return false;

    cfg->danmaku.open_live_app_id = app_id_edit->text().trimmed().toLongLong();
    cfg->danmaku.open_live_access_key = ak_edit->text().trimmed().toStdString();
    cfg->danmaku.open_live_secret = sk_edit->text().trimmed().toStdString();
    cfg->danmaku.open_live_code = code_edit->text().trimmed().toStdString();
    cfg->danmaku.show_fans_medal = chk_medal->isChecked();
    cfg->danmaku.show_guard_badge = chk_guard->isChecked();
    cfg->danmaku.max_display_count = spin_max->value();
    cfg->save();
    return true;
}

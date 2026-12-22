#pragma once

class QWidget;
class ConfigManager;

// 弹出开放平台（Open Live）弹幕设置对话框；用户保存配置时返回 true。
bool open_danmaku_settings_dialog(QWidget *parent, ConfigManager *cfg);

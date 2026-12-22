#pragma once

#include <string>
#include <obs.h>

// 管理 B站开播期间对 OBS 推流服务的临时覆盖：
// 首次配置时保存 OBS 原有推流服务，停播或销毁时恢复。
class ObsStreamService {
public:
    ObsStreamService() = default;
    ~ObsStreamService();

    bool configure(const std::string &server, const std::string &key);
    void restore();
    bool overridden() const { return overridden_; }

private:
    obs_service_t *previous_service_ = nullptr;
    bool overridden_ = false;
};

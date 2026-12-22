#include "obs-stream-service.h"

#include <obs-frontend-api.h>

ObsStreamService::~ObsStreamService()
{
    restore();
}

bool ObsStreamService::configure(const std::string &server, const std::string &key)
{
    if (server.empty() || key.empty()) return false;

    bool first_override = !overridden_;
    if (first_override) {
        obs_service_t *current = obs_frontend_get_streaming_service();
        previous_service_ = current ? obs_service_get_ref(current) : nullptr;
    }

    obs_data_t *settings = obs_data_create();
    obs_data_set_string(settings, "server", server.c_str());
    obs_data_set_string(settings, "key", key.c_str());

    obs_service_t *service = obs_service_create(
        "rtmp_custom", "bilibili-live-obs-service", settings, nullptr);
    obs_data_release(settings);
    if (!service) {
        if (first_override) {
            obs_service_release(previous_service_);
            previous_service_ = nullptr;
        }
        return false;
    }

    obs_frontend_set_streaming_service(service);
    obs_frontend_save_streaming_service();
    obs_service_release(service);
    overridden_ = true;
    return true;
}

void ObsStreamService::restore()
{
    if (!overridden_) return;

    if (previous_service_) {
        obs_frontend_set_streaming_service(previous_service_);
        obs_frontend_save_streaming_service();
    }
    obs_service_release(previous_service_);
    previous_service_ = nullptr;
    overridden_ = false;
}

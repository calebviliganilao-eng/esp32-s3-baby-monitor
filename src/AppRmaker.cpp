#include "AppRmaker.hpp"

#include "app_network.h"
#include "esp_log.h"
#include "esp_rmaker_core.h"
#include "esp_rmaker_standard_params.h"
#include "esp_rmaker_standard_types.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {
constexpr auto tag = "app-rmaker";
esp_rmaker_param_t *cryParam;
}

void AppRmaker::init()
{
    app_network_init();
    esp_rmaker_config_t config{};
    config.enable_time_sync = true;

    const auto *node = esp_rmaker_node_init(&config, "Baby node", "esp.node.sensor");
    const auto *device = esp_rmaker_device_create("Cry sensor", "esp.device.motion-sensor", nullptr);
    const auto *name = esp_rmaker_name_param_create(ESP_RMAKER_DEF_NAME_PARAM, "Cry sensor");
    cryParam = esp_rmaker_param_create("Baby crying", "esp.param.motion-detection-state",
                                      esp_rmaker_bool(false), PROP_FLAG_READ);
    ESP_ERROR_CHECK((node && device && name && cryParam) ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(esp_rmaker_device_add_param(device, name));
    ESP_ERROR_CHECK(esp_rmaker_param_add_ui_type(cryParam, ESP_RMAKER_UI_TOGGLE));
    ESP_ERROR_CHECK(esp_rmaker_device_add_param(device, cryParam));
    ESP_ERROR_CHECK(esp_rmaker_device_assign_primary_param(device, cryParam));
    ESP_ERROR_CHECK(esp_rmaker_node_add_device(node, device));
    ESP_ERROR_CHECK(esp_rmaker_start());
}

void AppRmaker::startProvisioning(void *)
{
    const auto err = app_network_start(POP_TYPE_RANDOM);
    if (err != ESP_OK) {
        ESP_LOGE(tag, "RainMaker provisioning failed: %s", esp_err_to_name(err));
    }
    vTaskDelete(nullptr);
}

void AppRmaker::update(bool crying)
{
    ESP_LOGI(tag, "Baby crying: %s", crying ? "detected" : "clear");
    const auto state = esp_rmaker_param_update_and_report(cryParam, esp_rmaker_bool(crying));
    if (state != ESP_OK) {
        ESP_LOGW(tag, "RainMaker report failed: %s", esp_err_to_name(state));
    }
    if (crying) {
        const auto alert = esp_rmaker_raise_alert("Baby crying detected");
        if (alert != ESP_OK) {
            ESP_LOGW(tag, "RainMaker alert failed: %s", esp_err_to_name(alert));
        }
    }
}

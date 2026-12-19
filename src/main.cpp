#include "AppAudio.hpp"
#include "AppMem.hpp"
#include "AppRmaker.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

extern "C" void app_main()
{
    AppMem::print(nullptr);
    ESP_ERROR_CHECK(nvs_flash_init());
    AppRmaker::init();
    ESP_ERROR_CHECK(AppAudio::start(AppRmaker::update));
    AppMem::print(nullptr);
    AppMem::monitor();
    ESP_ERROR_CHECK(xTaskCreate(AppRmaker::startProvisioning, "provision", 6144, nullptr,
                                4, nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}

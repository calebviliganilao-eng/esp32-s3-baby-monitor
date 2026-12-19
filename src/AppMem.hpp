#pragma once

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"

namespace AppMem {
inline void print(void *)
{
    ESP_LOGI("app-mem", "internal %u / %u bytes free, PSRAM %u / %u bytes free",
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_total_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
             static_cast<unsigned>(heap_caps_get_total_size(MALLOC_CAP_SPIRAM)));
}

inline void monitor()
{
    esp_timer_create_args_t args{};
    args.callback = print;
    args.name = "app-mem";
    esp_timer_handle_t timer = nullptr;
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer, 5000000));
}
}

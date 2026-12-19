#include "AppAudio.hpp"
#include "AudioFormat.hpp"

#include <algorithm>
#include <cstring>

#include "driver/i2s_std.h"
#include "edge-impulse-sdk/classifier/ei_run_classifier.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

namespace {
constexpr auto tag = "app-audio";
constexpr size_t frameSamples = EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE;
static_assert(EI_CLASSIFIER_SENSOR == EI_CLASSIFIER_SENSOR_MICROPHONE);
static_assert(EI_CLASSIFIER_RAW_SAMPLES_PER_FRAME == 1);
static_assert(EI_CLASSIFIER_LABEL_COUNT == 2);

i2s_chan_handle_t microphone;
QueueHandle_t freeFrames;
QueueHandle_t readyFrames;
void (*reportCryState)(bool);
int cryLabel = -1;
int noiseLabel = -1;

void capture(void *)
{
    int32_t input[256 * 2];
    int16_t *frame = nullptr;
    size_t filled = 0;
    for (;;) {
        size_t received = 0;
        const auto err = i2s_channel_read(microphone, input, sizeof(input), &received, 250);
        if (err != ESP_OK || received != sizeof(input)) {
            ESP_LOGW(tag, "I2S frame dropped: %s (%u bytes)", esp_err_to_name(err),
                     static_cast<unsigned>(received));
            filled = 0;
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }
        for (size_t i = 0; i < sizeof(input) / sizeof(input[0]); i += 2) {
            if (!frame && xQueueReceive(freeFrames, &frame, 0) != pdTRUE) {
                break;
            }
            frame[filled++] = micPcm16(input[i]);
            if (filled == frameSamples) {
                xQueueSend(readyFrames, &frame, portMAX_DELAY);
                frame = nullptr;
                filled = 0;
            }
        }
    }
}

void classify(void *)
{
    bool crying = false;
    for (;;) {
        int16_t *frame = nullptr;
        if (xQueueReceive(readyFrames, &frame, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        const auto [lowest, highest] = std::minmax_element(frame, frame + frameSamples);
        const int low = *lowest;
        const int high = *highest;
        if (!hasMicSignal(*lowest, *highest)) {
            xQueueSend(freeFrames, &frame, portMAX_DELAY);
            ESP_LOGW(tag, "Microphone signal too low on left I2S (PCM min %d, max %d)", low, high);
            continue;
        }
        const int peak = std::max(-low, high);
        signal_t signal{};
        signal.total_length = frameSamples;
        signal.get_data = [frame](size_t offset, size_t length, float *out) {
            for (size_t i = 0; i < length; ++i) {
                out[i] = frame[offset + i];
            }
            return 0;
        };

        ei_impulse_result_t result{};
        const auto error = run_classifier(&signal, &result, false);
        xQueueSend(freeFrames, &frame, portMAX_DELAY);
        if (error != EI_IMPULSE_OK) {
            ESP_LOGE(tag, "Edge Impulse inference failed: %d", static_cast<int>(error));
            continue;
        }
        const float cry = result.classification[cryLabel].value;
        const float noise = result.classification[noiseLabel].value;
        ESP_LOGI(tag, "crying %.3f, noise %.3f (PCM peak %d, DSP %d ms, classification %d ms)",
                 cry, noise, peak, result.timing.dsp, result.timing.classification);
        const bool detected = isCrying(cry, noise);
        if (crying != detected) {
            crying = detected;
            reportCryState(crying);
        }
    }
}
}

esp_err_t AppAudio::start(void (*onCryState)(bool))
{
    for (int i = 0; i < EI_CLASSIFIER_LABEL_COUNT; ++i) {
        if (std::strcmp(ei_classifier_inferencing_categories[i], "crying") == 0) {
            cryLabel = i;
        }
        if (std::strcmp(ei_classifier_inferencing_categories[i], "noise") == 0) {
            noiseLabel = i;
        }
    }
    ESP_RETURN_ON_FALSE(cryLabel >= 0 && noiseLabel >= 0, ESP_ERR_INVALID_ARG, tag,
                        "Model must provide crying and noise labels");

    // Match the microphone's 64 BCLK cycles per stereo frame. L/R is wired low.
    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    i2s_std_config_t format{};
    format.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(EI_CLASSIFIER_FREQUENCY);
    format.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,
                                                         I2S_SLOT_MODE_STEREO);
    format.gpio_cfg.mclk = I2S_GPIO_UNUSED;
    format.gpio_cfg.bclk = static_cast<gpio_num_t>(micSck);
    format.gpio_cfg.ws = static_cast<gpio_num_t>(micWs);
    format.gpio_cfg.dout = I2S_GPIO_UNUSED;
    format.gpio_cfg.din = static_cast<gpio_num_t>(micSd);
    ESP_RETURN_ON_ERROR(i2s_new_channel(&channel, nullptr, &microphone), tag, "I2S channel");
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(microphone, &format), tag, "I2S configuration");

    constexpr size_t frameCount = 2;
    freeFrames = xQueueCreate(frameCount, sizeof(int16_t *));
    readyFrames = xQueueCreate(frameCount, sizeof(int16_t *));
    auto *samples = static_cast<int16_t *>(heap_caps_malloc_prefer(
        frameCount * frameSamples * sizeof(int16_t), 2,
        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    ESP_RETURN_ON_FALSE(freeFrames && readyFrames && samples, ESP_ERR_NO_MEM, tag, "Audio frames");
    for (size_t i = 0; i < frameCount; ++i) {
        auto *frame = samples + i * frameSamples;
        xQueueSend(freeFrames, &frame, 0);
    }

    reportCryState = onCryState;
    ESP_RETURN_ON_ERROR(i2s_channel_enable(microphone), tag, "I2S enable");
    ESP_RETURN_ON_FALSE(xTaskCreatePinnedToCore(classify, "cry_detect", 8192, nullptr,
                                               4, nullptr, 1) == pdPASS,
                        ESP_ERR_NO_MEM, tag, "Classifier task");
    ESP_RETURN_ON_FALSE(xTaskCreatePinnedToCore(capture, "mic_capture", 4096, nullptr,
                                               5, nullptr, 1) == pdPASS,
                        ESP_ERR_NO_MEM, tag, "Capture task");
    return ESP_OK;
}

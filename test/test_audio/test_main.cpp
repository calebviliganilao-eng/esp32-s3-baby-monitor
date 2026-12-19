#include "AudioFormat.hpp"
#include "unity.h"

#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

void setUp() {}
void tearDown() {}

static void pcm_keeps_sign_and_drops_low_bits()
{
    TEST_ASSERT_EQUAL_INT16(32767, micPcm16(0x7FFFFF00));
    TEST_ASSERT_EQUAL_INT16(-32768, micPcm16(INT32_MIN));
    TEST_ASSERT_EQUAL_INT16(-1, micPcm16(-256));
    TEST_ASSERT_EQUAL_INT16(0, micPcm16(0x0000FF00));
}

static void crying_must_beat_noise()
{
    TEST_ASSERT_TRUE(isCrying(0.9f, 0.1f));
    TEST_ASSERT_FALSE(isCrying(0.1f, 0.9f));
    TEST_ASSERT_FALSE(isCrying(0.5f, 0.5f));
}

static void reject_constant_and_near_zero_audio()
{
    TEST_ASSERT_FALSE(hasMicSignal(256, 256));
    TEST_ASSERT_FALSE(hasMicSignal(-1, 1));
    TEST_ASSERT_FALSE(hasMicSignal(-7, 8));
    TEST_ASSERT_TRUE(hasMicSignal(-8, 8));
    TEST_ASSERT_TRUE(hasMicSignal(INT16_MIN, INT16_MAX));
}

static int runTests()
{
    UNITY_BEGIN();
    RUN_TEST(pcm_keeps_sign_and_drops_low_bits);
    RUN_TEST(crying_must_beat_noise);
    RUN_TEST(reject_constant_and_near_zero_audio);
    return UNITY_END();
}

#ifdef ESP_PLATFORM
extern "C" void app_main()
{
    // Give the USB console time to reconnect after flashing the test firmware.
    vTaskDelay(pdMS_TO_TICKS(2000));
    runTests();
}
#else
int main()
{
    return runTests();
}
#endif

# Documentation — Baby Monitor (ESP32-S3, Edge Impulse & ESP RainMaker)

## 1. Project Overview

This project implements an edge machine learning (**TinyML**) **Baby Monitor** on the **ESP32-S3-Box Lite**. Using only the board's two integrated microphones, the firmware captures and pre-processes audio via **ESP-SkaiNet**, classifies it on-device using a quantized (`int8`) **Edge Impulse** neural network (`crying` vs. `noise`), and reports cry events to **ESP RainMaker** to trigger mobile push notifications and optional **Amazon Alexa** routines.

### Reference Resources

* Project repository: `https://github.com/PacktPublishing/Developing-IoT-Projects-with-ESP32-2nd-edition/tree/main/ch12/baby_monitor`
* Edge Impulse project search: `https://edgeimpulse.com/projects/` (`baby-cry-detector`)
* ESP-SR Audio Front-End (AFE) docs: `https://docs.espressif.com/projects/esp-sr/en/latest/esp32s3/audio_front_end/README.html`
* ESP32-S3 External RAM restrictions: `https://docs.espressif.com/projects/esp-idf/en/v4.4.6/esp32s3/api-guides/external-ram.html#restrictions`
* ESP-IDF RAM usage guide: `https://docs.espressif.com/projects/esp-idf/en/v4.4.6/esp32s3/api-guides/performance/ram-usage.html`
* ESP RainMaker platform: `https://rainmaker.espressif.com/`

---

## 2. System Architecture

```text
+-----------------------------------+          +-------------------+          +-------------------+
|        ESP32-S3-Box Lite          |          |                   |<-------->| ESP RainMaker App |
| [2x Mics] -> [ESP-SkaiNet AFE]    |   MQTT   |   ESP RainMaker   |   Push   | (Push Alerts &    |
|    -> [Edge Impulse int8 Model]   |<-------->|   Cloud Platform  |  Alerts  |  Notifications)   |
|    -> [AppRmaker / AppMem]        |          |                   |<-------->|   Amazon Alexa    |
+-----------------------------------+          +-------------------+          |    (Routines)     |
                                                                              +-------------------+
```

### Application Classes

* **`AppAudio` (`main/AppAudio.hpp`):** Interfaces with the ESP-SkaiNet AFE (`ESP_AFE_VC_HANDLE`) to capture and normalize audio from the dual microphones, stores samples in a circular buffer, flattens them into a time-ordered feature buffer, and runs Edge Impulse inference every second. Invokes a callback when the detected class transitions between `crying` and `noise`.
* **`AppRmaker` (`main/AppRmaker.hpp`):** Creates the ESP RainMaker node (`Baby node`), device (`Cry sensor`), and read-only toggle parameter (`Baby crying`). Publishes state updates and raises mobile alerts via `esp_rmaker_raise_alert("crying")`.
* **`AppMem` (`main/AppMem.hpp`):** Monitors free vs. total internal RAM (`MALLOC_CAP_INTERNAL`) and external PSRAM (`MALLOC_CAP_SPIRAM`) via a 5-second `esp_timer`.
* **`AppDriver` (`ch9_common`):** Shared helper from Chapter 9 that initializes NVS flash and Wi-Fi provisioning.

---

## 3. Edge Impulse Model Generation

1. Search for **`baby-cry-detector`** at [Edge Impulse Projects](https://edgeimpulse.com/projects/) and select **`mandymadongyi / Baby-cry-detector Mandy Madongyi`**.
2. Click **Clone this project** into your Edge Impulse account (Developer tier).
3. Under **Project info**, set **Target device** to **`Espressif ESP-EYE`**.
4. Open **Deployment**, select **C++ library**, and enable:
   * **EON™ Compiler** (reduces memory up to 50% with the same accuracy)
   * **Quantized (`int8`)**
   * *(Estimated footprint: \~279 ms total latency, \~30.7 KB RAM, \~62.2 KB NN Flash)*
5. Click **Build**, download the generated ZIP file, and extract it into the project root (without overwriting the project's root `CMakeLists.txt`).
6. Delete `edge-impulse-sdk/porting/espressif` and replace it with the ESP32-S3-Box Lite port from the book repository (`ch12/baby_monitor/edge-impulse-sdk/porting/espressif`).

---

## 4. ESP-IDF Project Configuration

### Custom Partition Table (`partitions.csv`)

The combined firmware and ML model exceed the default 1 MB factory partition:

```csv
nvs,      data, nvs,     0x9000,  24K,
phy_init, data, phy,     0xf000,  4K,
factory,  app,  factory, 0x10000, 2M,
fctry,    data, nvs,     ,        0x6000
```

### Key `sdkconfig` / `menuconfig` Settings (PSRAM Optimization)

Combining ESP-SkaiNet, Edge Impulse, and ESP RainMaker exceeds internal RAM, so the following options are enabled under **`Component config → ESP32S3-Specific → Support for external, SPI-connected RAM → SPI RAM config`**:

* **Mode of SPI RAM:** `Octal Mode PSRAM` (`80 MHz`)
* **Initialize SPI RAM during startup:** Enabled
* **Allow external memory as an argument to `xTaskCreateStatic`:** Enabled (saves \~8 KB of internal heap from `detect` and `action` task stacks)
* **SPI RAM access method:** `Make RAM allocatable using malloc() as well`
* **Maximum `malloc()` size, in bytes, to always put in internal memory:** `1024` (forces large allocations like the two 64 KB audio/feature buffers into PSRAM)
* **Try to allocate memories of WiFi and LWIP in SPIRAM firstly:** Enabled
* **Reserved internal/DMA pool:** `16384` bytes

### Root `CMakeLists.txt` Highlights

* Includes `esp_codec_dev`, `esp-dsp`, `esp-sr`, `hardware_driver`, `sr_ringbuf` (from ESP-SkaiNet), `ch9_common`, and `esp-rainmaker` / `esp-insights` components via `EXTRA_COMPONENT_DIRS`.
* Appends `-DEI_PORTING_ESPRESSIF=1` and warning-suppression compile options.

---

## 5. Software Modules & API Reference

### 5.1 `AppAudio` (`main/AppAudio.hpp`)

* **Class Indices:** `CRYING_IDX = 0`, `NOISE_IDX = 1`
* **Buffers:** `AUDIO_BUFFER_SIZE = 16000` (`float *m_audio_buffer`, `float *m_features` — 64 KB each, allocated in PSRAM).
* **Static FreeRTOS Tasks:**

  | Task | Core | Priority | Stack Size | Stack Location | Purpose |
  | :--- | :---: | :---: | :---: | :--- | :--- |
  | `feed` | `0` | `5` | `8 KB` | **Internal RAM** | Calls `esp_get_feed_data()` and `m_afe_handle->feed()` (must stay in internal RAM to prevent crashes). |
  | `detect` | `1` | `5` | `4 KB` | **PSRAM** | Calls `m_afe_handle->fetch()`, writes to circular `m_audio_buffer`, and flattens into `m_features` under `m_features_mutex`. |
  | `action` | `1` | `5` | `4 KB` | **PSRAM** | Runs `run_classifier()` every `1000 ms` and triggers `m_crying_fn(true/false)` on state change. |
* **`defaultAfeConfig()`:** Uses `ESP_AFE_VC_HANDLE` (voice communication, no WakeNet), `AFE_MEMORY_ALLOC_MORE_PSRAM`, `SR_MODE_LOW_COST`, and `pcm_config = {3, 2, 1, 16000}` (2 mics + 1 reference channel @ 16 kHz).

### 5.2 `AppRmaker` (`main/AppRmaker.hpp`)

* `init()`: Configures timezone (`CONFIG_ESP_RMAKER_DEF_TIMEZONE`) and SNTP sync, creates node `"Baby node"` (`"esp.node.sensor"`), device `"Cry sensor"` (`"esp.device.sensor"`), and primary read-only parameter `"Baby crying"` (`"esp.param.toggle"`, `ESP_RMAKER_UI_TOGGLE`, `PROP_FLAG_READ`).
* `start()`: Calls `esp_rmaker_start()`.
* `update(bool state)`: Calls `esp_rmaker_param_update_and_report()` and, when `state == true`, calls `esp_rmaker_raise_alert("crying")`.

### 5.3 `AppMem` (`main/AppMem.hpp`)

* `monitor()`: Creates a 5-second periodic `esp_timer` (`5000000u` µs) logging free/total internal RAM and SPIRAM.
* `print()`: Prints an immediate memory snapshot.

### 5.4 `main/main.cpp`

Calls `app_mem.print()`, initializes `app_driver`, `app_rmaker`, and `app_audio` (linking `[](bool crying) { app_rmaker.update(crying); }`), prints heap usage again, starts all subsystems, and calls `app_mem.monitor()`.

---

## 6. Build, Provisioning & Memory Profile

### Commands

* Build & check size: `idf.py build && idf.py size`
* Flash & monitor: `idf.py erase-flash flash monitor`
* Clean rebuild: `idf.py erase-flash fullclean flash monitor`

### Observed Memory Profile (`idf.py size` & Runtime Logs)

* **Static D/IRAM:** `139,839` bytes used (`206,017` bytes remaining, `40.4%`)
* **Flash Image:** `1,277,240` bytes total (`1,166,081` bytes reported used)
* **Runtime Heap Progression:**

  | Stage | Internal Free / Total (bytes) | SPIRAM Free / Total (bytes) |
  | :--- | :---: | :---: |
  | Boot (before `init`) | `265,135` / `306,147` | `8,386,307` / `8,388,607` |
  | After `init()` | `171,159` / `306,147` | `8,106,951` / `8,388,607` |
  | Running (steady state) | `161,619` / `306,147` | `8,062,803` / `8,388,607` |

---

## 7. Troubleshooting

* **Framework Integration Issues:** Verify ESP-RainMaker, ESP-SkaiNet, Edge Impulse SDK, and the BSP compile individually before integrating.
* **Configuration Mismatches:** Use `idf.py menuconfig` to confirm all PSRAM, static task, and partition settings match `sdkconfig`.
* **Clean Provisioning State:** Remove any prior device registration from the RainMaker app and run `idf.py erase-flash fullclean flash monitor`.
* **Crash Analysis:** `idf.py monitor` automatically decodes backtraces using `xtensa-esp32s3-elf-addr2line`.

---

## 8. Suggested Enhancements

* **Enable RainMaker OTA:** Allow remote firmware and ML model upgrades.
* **Companion Alert Node:** Add an `ESP32-C3-DevKitM-1` RainMaker node with an LED triggered via RainMaker automation when crying is detected.
* **On-Screen LVGL UI:** Use the ESP32-S3-Box Lite LCD to show provisioning QR codes, connection status, and live crying alerts.
* **Standalone Alexa Skill:** Build a custom smart home skill to trigger Alexa routines directly from cry events.
* **Model Retraining:** Collect additional training data in Edge Impulse to reduce false positives.
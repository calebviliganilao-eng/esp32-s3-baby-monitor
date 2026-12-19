# Baby Monitor — ESP32-S3, Edge Impulse & ESP RainMaker

An edge machine learning (TinyML) baby-cry detector built with **ESP32-S3-Box Lite**, **ESP-SkaiNet**, **Edge Impulse**, and **ESP RainMaker**. It continuously captures audio using the devkit's dual microphones, runs real-time `int8` quantized inference on-device using external **PSRAM (SPIRAM)**, sends push alerts to your phone via **ESP RainMaker**, and integrates with **Amazon Alexa**.

> For detailed architecture, Edge Impulse model export steps, SPIRAM/memory optimization, C++ APIs, runtime heap stats, and troubleshooting, see [Documentation](docs/DOCUMENTATION.md).

---

## Features

- **On-Device Baby-Cry Detection:** Uses **ESP-SkaiNet** Audio Front-End (`ESP_AFE_VC_HANDLE`) with the built-in dual microphones and an **Edge Impulse** C++ SDK model (`crying` vs. `noise`).
- **PSRAM Memory Optimization:** Places large audio/feature buffers and static FreeRTOS task stacks in **8 MB Octal PSRAM (SPIRAM)** to preserve internal RAM.
- **Cloud Alerts & Notifications:** Connects to **ESP RainMaker** as a `Cry sensor` device (`esp.device.sensor`) and raises mobile push alerts (`esp_rmaker_raise_alert("crying")`) when a cry is detected.
- **Runtime Heap Monitoring:** Logs internal and SPIRAM heap usage every 5 seconds via `AppMem`.
- **Alexa Integration:** Compatible with Amazon Alexa routines through ESP RainMaker Voice Services.

---

## Hardware & Software Requirements

### Hardware
- **1× ESP32-S3-Box Lite** (uses the 2 integrated microphones — no external sensors required)

### Software & Platforms
- **ESP-IDF** command-line tools (`idf.py`)
- **Edge Impulse** account (to clone/export the `baby-cry-detector` C++ library)
- **ESP RainMaker** mobile app (iOS / Android)
- **Amazon Alexa** mobile app (iOS / Android, optional)
- Reference repository: `https://github.com/PacktPublishing/Developing-IoT-Projects-with-ESP32-2nd-edition/tree/main/ch12/baby_monitor`

---

## Repository Structure

```text
.
├── README.md
├── docs/
│   └── DOCUMENTATION.md
├── CMakeLists.txt            # Links ESP-SkaiNet, ESP RainMaker, ch9_common & EI port
├── partitions.csv            # 2 MB factory app partition + NVS/fctry
├── sdkconfig                 # Octal PSRAM, malloc threshold (1024B), static task ext mem
├── edge-impulse-sdk/         # Extracted Edge Impulse SDK (with ESP32-S3 Box Lite port)
├── model-parameters/         # Edge Impulse model parameters (crying / noise labels)
├── tflite-model/             # Quantized (int8) EON-compiled TFLite model
└── main/
    ├── CMakeLists.txt
    ├── main.cpp              # app_main entry point
    ├── AppAudio.hpp          # ESP-SkaiNet AFE + Edge Impulse inference tasks
    ├── AppRmaker.hpp         # RainMaker node, Cry sensor device & alerts
    └── AppMem.hpp            # Periodic internal/SPIRAM heap monitor
```

---

## Quick Start

1. **Activate ESP-IDF:**
   
```bash
   source ~/esp/esp-idf/export.sh
   
```
2. **Prepare the Edge Impulse SDK:**
   - Clone `mandymadongyi / Baby-cry-detector Mandy Madongyi` on [Edge Impulse](https://edgeimpulse.com/projects/), select target **Espressif ESP-EYE**, deploy as **C++ library** with **EON Compiler** + **Quantized (`int8`)** enabled, and extract into the project root.
   - Replace `edge-impulse-sdk/porting/espressif` with the ESP32-S3-Box Lite port from the [reference repository](https://github.com/PacktPublishing/Developing-IoT-Projects-with-ESP32-2nd-edition/tree/main/ch12/baby_monitor/edge-impulse-sdk/porting/espressif).
3. **Build, Flash & Monitor:**
   
```bash
   idf.py erase-flash flash monitor
   
```
   *(If you hit config or provisioning issues, run `idf.py erase-flash fullclean flash monitor`.)*
4. **Provision in ESP RainMaker:**
   - Remove the devkit from the RainMaker app if it was previously registered.
   - Scan the QR code printed in the serial monitor using **Add Device** in the **ESP RainMaker** app.
   - Confirm **`Cry sensor`** appears on the dashboard.

---

## Testing

1. Play a baby-crying audio clip near the **ESP32-S3-Box Lite** microphones.
2. Confirm the crying event is logged on the serial console and a **push notification** appears on your phone (and under **Settings → Notifications** in the RainMaker app).
3. Observe the periodic **`app-mem`** logs every 5 seconds to verify stable internal and SPIRAM heap usage.

---

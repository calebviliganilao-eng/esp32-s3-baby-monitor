# Chapter 12 Baby Monitor Lab

This project adapts the **Project – Baby Monitor** chapter of *Developing IoT Projects with ESP32, Second Edition* to PlatformIO and an external six-pin I²S microphone.

## Chapter requirements

| Chapter item | Implementation |
| --- | --- |
| Generate a cry-detection model | Clone the public Edge Impulse audio project, test the held-out set, and build an int8 EON C++ library. |
| Capture audio and run inference | [AppAudio.cpp](../src/AppAudio.cpp) collects one-second, 16 kHz mono windows via ESP-IDF I²S, runs the model on the ESP32-S3, and reports changes in cry state. |
| Provision and report a RainMaker node | [AppRmaker.cpp](../src/AppRmaker.cpp) initializes **Baby node**, provisions over Bluetooth, exposes **Cry sensor**, and raises an alert on the transition to crying. |
| Support Alexa routines | **Cry sensor** uses RainMaker's standard motion-sensor type and exposes a read-only state that Alexa can use to trigger a routine. |
| Observe runtime memory | [AppMem.hpp](../src/AppMem.hpp) prints free and total internal RAM and PSRAM at boot and every five seconds. |
| Allocate enough flash for the app | [partitions.csv](../partitions.csv) defines the chapter's 2 MB factory app partition and RainMaker factory NVS. |

Direct 3.3 V I²S input replaces the Box Lite codec and its two-microphone front end. The tested ESP32-S3 crashed during its PSRAM boot test, so this build uses internal RAM and the board's native USB serial console. [Chapter source](https://github.com/PacktPublishing/Developing-IoT-Projects-with-ESP32-2nd-edition/tree/3154dfb211a6b2e991d1bb5507613e78b7f42f7c/ch12/baby_monitor)

## Verification

The repository pins Espressif 32 platform 6.13.0 with ESP-IDF 5.5.3. Verification used PlatformIO Core 6.2.0.

| Check | Result |
| --- | --- |
| Firmware build (`pio run`) and flash | Built from a fresh clone after importing the Edge Impulse deployment. Flashed and booted on the connected ESP32-S3. |
| Host unit tests (`pio test -e native`) | Three passed locally and in GitHub Actions. Checks cover PCM conversion, near-zero signal rejection, and the cry-versus-noise decision. |
| Board unit tests (`pio test`) | The same three tests passed on the connected ESP32-S3 over native USB. |
| Static analysis | Cppcheck reported zero defects in the application source. |
| Studio held-out test, float32 | 173/186 correct (93.01%). Crying 46/54 and noise 127/132. |
| Exported model on Windows, int8 | 175/186 correct (94.09%). Crying 47/54 and noise 128/132. |
| Exported model on ESP32-S3, int8 | Three directly supplied recordings classified as noise, crying, and noise. The crying frame scored 0.996. |
| BLE provisioning | Verified that the connected board booted and generated a RainMaker QR after resetting its saved provisioning. |
| Acoustic and cloud tests | Speaker playback produced zeros in both I²S slots. A working mic signal is required to verify live detection. RainMaker phone alerts and Alexa routines still need end-to-end verification. |

Studio used its uncertainty rule. The Windows and ESP32-S3 tests used the highest-score rule from the chapter. [Public hold-out dataset](https://studio.edgeimpulse.com/public/92154/latest/acquisition/testing)

### Espressif 32 platform 7.1.3

A separate build passed with Espressif 32 platform 7.1.3, ESP-IDF 6.1.0, and the Xtensa 15.2.0 compiler. The Windows download for the RISC-V 15.2.0 package stalled, so the build used the cached 14.2.0 RISC-V package. To reproduce this configuration, change these two settings in `[env:esp32s3]` in a separate checkout, then run `pio run` after importing the Edge Impulse deployment.

```ini
platform = espressif32@7.1.3
platform_packages = platformio/toolchain-riscv32-esp@14.2.0+20251107
```

Board tests and flashing used the repository's pinned Espressif 32 platform 6.13.0.

## Lab demonstration

Follow the [setup guide](../README.md), then play a cry sample near the wired mic and observe `Baby crying: detected` in serial output. Verify the cry state and notification on the phone. Play background audio and confirm the state clears. Trigger an Alexa routine from the RainMaker sensor and record the observed result. Check the memory readings during capture and inference.

If the monitor reports **Microphone signal too low**, check all six connections and the 3.3 V supply. Verify that the mic selects the left slot. Check **Cry sensor** in RainMaker after the board has joined the network and claimed its node.

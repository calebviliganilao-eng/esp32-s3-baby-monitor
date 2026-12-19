# ESP32-S3 Baby Monitor

The ESP32-S3 classifies one-second audio windows at 16 kHz using an Edge Impulse model. It reports cry state changes to ESP RainMaker, raises a phone alert when crying starts, and prints memory use every five seconds. Audio stays on the board.

This is a cry-detection prototype. Use direct supervision or a reliable baby monitor for safety.

## Documentation

- [Chapter 12 requirements, implementation, and verification](docs/lab.md)
- [Wire the six-pin microphone](#wire-the-six-pin-i2s-microphone)
- [Get the Edge Impulse deployment](#get-the-edge-impulse-deployment)
- [Build and test](#build-and-test)
- [Connect ESP RainMaker and Alexa](#connect-esp-rainmaker-and-alexa)
- [Third-party notices](THIRD_PARTY_NOTICES.md)

## Wire the six-pin I2S microphone

Disconnect USB before wiring. This pinout assumes a 3.3 V INMP441-style microphone and a carrier with GPIO4, GPIO5, and GPIO6 available.

| Microphone | ESP32-S3 |
| --- | --- |
| SCK | GPIO4 |
| WS | GPIO5 |
| SD | GPIO6 |
| L/R | GND (left slot) |
| VDD | 3V3 |
| GRD or GND | GND |

The pin definitions are in [include/AudioFormat.hpp](include/AudioFormat.hpp). The microphone uses Philips I²S with two 32-bit slots. Firmware takes the upper 16 bits of the left slot. For an INMP441 breakout without an SD pull-down, use 100 kΩ from SD to GND per its datasheet.

The firmware skips audio windows spanning fewer than 16 PCM counts to prevent false alerts from a flat or disconnected microphone input. **Microphone signal too low** in the serial monitor means that window was skipped.

The PlatformIO board profile is ESP32-S3 DevKitC-1 with 16 MB flash. The firmware uses internal RAM because the connected board crashed during the PSRAM startup test. The factory app uses the chapter's 2 MB partition. [Espressif pinout](https://documentation.espressif.com/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) · [INMP441 datasheet](https://invensense.tdk.com/wp-content/uploads/2015/02/INMP441.pdf#page=11)

## Get the Edge Impulse deployment

1. Clone the chapter's [public baby-cry detector](https://studio.edgeimpulse.com/public/92154/latest) in Edge Impulse Studio. The labels are `crying` and `noise`.
2. In Studio, choose **Espressif ESP-EYE** as the performance target. Run **Model testing → Classify all** on the held-out set. In **Deployment**, build as **C++ library**, **EON Compiler**, **Quantized (int8)**.
3. From the repository root, extract your deployment archive with the following command.

```console
python -m zipfile -e "/path/to/your-edge-impulse-export.zip" model
```

The build expects `model/edge-impulse-sdk/`, `model/model-parameters/`, and `model/tflite-model/`. Edge Impulse distributes the deployment under its own terms. Keep the archive and extracted files locally. [Edge Impulse developer terms](https://www.edgeimpulse.com/legal/terms-of-service)

## Build and test

Install [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html) and run these from this folder. The project pins the Espressif platform version in [platformio.ini](platformio.ini).

```console
pio run
pio test -e native
pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high
```

Native tests use a host C++ compiler such as MSYS2 GCC on Windows and run without the Edge Impulse archive. GitHub Actions runs them on each push and pull request.

For the same tests on an ESP32-S3, close the serial monitor, connect the board's native USB port, and run the following. `pio test` temporarily flashes the test firmware. The upload command restores the baby monitor application.

```console
pio test
pio run -t upload
pio device monitor --baud 115200 --dtr 0 --rts 0
```

## Connect ESP RainMaker and Alexa

1. Sign in to ESP RainMaker on your phone. Turn on Bluetooth and connect your phone to 2.4 GHz Wi-Fi. Open the PlatformIO monitor on the ESP32-S3's native USB port and tap the board's RESET or EN button to display the provisioning QR.
2. In RainMaker, tap **+** → **Scan QR code**. Scan the QR on the PC, select your 2.4 GHz network, and enter the Wi-Fi password on your phone.
3. In the app, open **Cry sensor**. Play a baby-cry sample near the wired microphone and check **Baby crying**, the phone alert, and serial scores. Play background audio to check the clear state.
4. For Alexa, enable the **ESP RainMaker** skill, link the same account, and discover devices. **Cry sensor** uses RainMaker's Alexa motion-sensor type. Use its detected state as a routine trigger. [RainMaker voice assistants](https://docs.rainmaker.espressif.com/docs/clouddev_section/firmware/fw_usage_guides/voice-assistant-usage/) · [Supported device types](https://docs.rainmaker.espressif.com/docs/clouddev_section/firmware/fw_usage_guides/custom-types-standard-types/)

For a broken ESP board, open its entry in RainMaker, tap the settings gear, and tap **Remove Device**. If you replaced your phone, sign in with the same RainMaker account to access your devices from the new phone. [RainMaker device setup and removal](https://docs.rainmaker.espressif.com/docs/dev/phone-app/home-app/home-app-device-setup/)

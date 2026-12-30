
# CARDwalker

### A small Pokewalker-inspired project for the M5Stack Cardputer Adv.

CARDwalker is a pocket-sized companion project that connects a browser-based virtual pet experience with the M5Stack Cardputer Adv. It includes pets, an inventory, a small arcade game, local profiles, and an experimental USB serial connection to the device.

The idea is simple: move around, collect things, look after a virtual pet, and occasionally wonder why a small hobby project now has firmware.

This is a work in progress, not a finished product. The firmware still needs testing on real hardware.

## Features

- **Pets** — collect and interact with virtual creatures.
- **Inventory** — keep track of in-game items.
- **Arcade** — a small game called *Catch the Spark*.
- **Profiles** — create, switch between, and delete separate local profiles.
- **Progress** — track experience, sparks, steps, and other statistics.
- **Device connection** — communicate with the Cardputer Adv over USB Serial using the browser Web Serial API.

## Hardware

The target device is the **M5Stack Cardputer Adv**, based on the ESP32-S3 and equipped with a BMI270 6-axis IMU.

The companion firmware currently provides:

- A basic on-device status screen.
- Step counting using the BMI270 motion sensor.
- Persistent storage of steps and sparks in flash memory.
- A USB Serial SYNC command for exchanging statistics with the web app.

Step detection is basic and needs real-world testing and calibration. A sensor reading is not automatically a reliable step count. Hardware does not become accurate just because the README sounds confident.

## Technology

| Component | Technology |
|---|---|
| Web interface | HTML, CSS, JavaScript |
| App format | Standalone index.html |
| Local data | Browser localStorage |
| Device communication | Web Serial API / local Wi-Fi access point |
| Hardware | M5Stack Cardputer Adv |
| Microcontroller | ESP32-S3 |
| Motion sensor | BMI270 |
| Firmware framework | Arduino / M5Cardputer |
| Firmware build | PlatformIO |
| Hosting | Vercel |

There is no mandatory Node.js setup for the web app. Open the page and it should run. That is the entire build system.

## Try the web app

Open **[cardwalker.vercel.app](https://cardwalker.vercel.app/)**.

You can also download index.html and open it locally. Browser storage saves profiles and progress in that browser on that device. It is not cloud sync, and clearing site data will remove it.

USB synchronization requires a Chromium-based browser with Web Serial support and a secure context, such as HTTPS or localhost.

## Firmware

Firmware source code is in firmware/src/main.cpp. The PlatformIO configuration is in platformio.ini.

Build the firmware with PlatformIO for the Cardputer Adv environment. When a firmware release is published, the compiled binary will be available in the repository Releases section. The source code remains available in this repository.

The current firmware awards one spark for every 100 counted steps. Both the step counter and the overall device integration should be treated as experimental until tested on actual hardware.

## CARDwalker Direct (local Wi-Fi)\n\nThe Cardputer starts its own temporary Wi-Fi access point at boot. Press **W** on the device to show the connection details. Connect the tablet/phone to the displayed `CARDwalker-XXXX` network (Wi-Fi password: `walkersync`), then open `http://192.168.4.1`. The six-digit device PIN is shown on the Cardputer and is required before restoring statistics to the device. The access point does not provide internet access.\n\nThe local page can display device statistics, download a JSON stats file, and restore `steps` / `sparks` from numeric values. In the web app's Device Manager, **Export stats JSON** creates a backup and **Import device stats JSON** imports a stats file into the active browser profile. To transfer current browser stats to the Cardputer, export from the web app, read the values in the JSON file, and enter them in the local page. To transfer Cardputer stats to the web app, download the stats JSON from the local page and import it in Device Manager. This first Direct release synchronizes steps and sparks only; pets, inventory, and achievements remain browser-local.\n\nThe local AP is intended for direct nearby use. It is not a general-purpose internet router. Keep the PIN private and stop using the hotspot when finished.\n\n## USB serial protocol

The web app opens the selected serial port at **115200 baud** and sends:

```text
SYNC
```

The device is expected to respond with a JSON line:

```json
{"steps": 1200, "sparks": 60}
```

The response should end with a newline. The browser reads the values and updates the active local profile.

If the device does not respond, the app reports a timeout. It has no way to guess what the firmware was trying to say.

## Project status

| Part | Status |
|---|---|
| Browser interface | Implemented |
| Pets, inventory, and arcade | Implemented |
| Local profile management | Implemented |
| Browser-side progress saving | Implemented |
| Web Serial connection | Implemented |
| JSON sync protocol | Implemented |
| Cardputer Adv firmware | Experimental; Direct AP implementation added, hardware testing pending |\n| CARDwalker Direct AP | Implemented in source; hardware testing pending |\n| JSON stats import/export | Implemented |
| BMI270 step counting | Needs real-world calibration |
| Full hardware testing | Pending |

## Notes

CARDwalker is developed as a personal hobby project that made with AI. Features may change, bugs are possible, and some parts may behave differently on real hardware than they do in a browser. Expect critical errors

Issues and practical feedback are welcome. Bug reports are especially useful; compliments are also accepted, but they are harder to debug.

---

**CARDwalker** — a pocket project with a surprisingly physical dependency.

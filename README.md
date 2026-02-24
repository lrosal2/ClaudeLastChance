# ESP32-C6 Matter Light Bulb

A learning project for Matter over Thread on the ESP32-C6.

The ESP32-C6 is ideal for Matter because it has a **native IEEE 802.15.4 radio**
(Thread) and BLE 5.0 built in — no external radio chip needed.

## What You Will Learn

- How a Matter device is structured (node → endpoint → cluster → attribute)
- How the ESP-IDF + esp-matter SDK fit together
- How BLE commissioning works (phone → device)
- How Thread connectivity is established after commissioning

## Hardware Required

| Item | Notes |
|------|-------|
| ESP32-C6 DevKit | Any variant with 4 MB flash |
| USB cable | For flashing and serial output |
| LED + 330Ω resistor | Connected to GPIO 8, or use the onboard LED if your board has one |

> **GPIO 8** is the default in `main/app_driver.cpp`.
> Change `LED_GPIO` if your hardware differs.

## Prerequisites

### 1. ESP-IDF v5.1 or later

```bash
git clone --recursive https://github.com/espressif/esp-idf.git ~/esp/esp-idf
cd ~/esp/esp-idf
git checkout v5.1.4   # or latest stable
./install.sh esp32c6
source ./export.sh
```

### 2. esp-matter SDK

```bash
git clone --recursive https://github.com/espressif/esp-matter.git ~/esp/esp-matter
cd ~/esp/esp-matter
./install.sh
source ./export.sh
```

`source ./export.sh` sets `ESP_MATTER_PATH` and `IDF_PATH`.
Run it every time you open a new terminal.

## Build and Flash

```bash
# 1. Set target
idf.py set-target esp32c6

# 2. Build
idf.py build

# 3. Flash (replace /dev/ttyUSB0 with your port)
idf.py -p /dev/ttyUSB0 flash monitor
```

On macOS the port is typically `/dev/cu.usbserial-*`.

## Commissioning (Pairing the Device)

After flashing, the device starts advertising over BLE and waits to be
commissioned into a Matter fabric.

You need a Matter controller. The easiest for learning:

- **Apple Home** (iPhone/iPad, requires Apple TV or HomePod as border router)
- **Google Home** (requires a Thread-capable Google Nest device)
- **chip-tool** (command-line controller included with esp-matter)

The device prints a QR code URL and the setup PIN to the serial console:

```
I (1234) chip[DIS]: Advertise commission parameter vendorID=0xFFF1 ...
I (1234) chip[SVR]: SetupQRCode: MT:...
I (1234) chip[SVR]: ManualPairingCode: 3497-006-2092
```

Scan the QR code with your Matter controller app to commission.

## Project Structure

```
ClaudeLastChance/
├── CLAUDE.md               # Workflow rules for Claude
├── README.md               # This file
├── CMakeLists.txt          # Root build file — points at esp-matter components
├── sdkconfig.defaults      # Kconfig defaults for ESP32-C6 + Matter + Thread
├── partitions.csv          # 4 MB flash partition layout (with OTA slots)
└── main/
    ├── CMakeLists.txt      # Registers the app as an IDF component
    ├── app_driver.h        # LED driver API
    ├── app_driver.cpp      # GPIO LED driver (maps OnOff attribute → GPIO)
    └── app_main.cpp        # Entry point: builds the Matter data model & starts stack
```

## Key Concepts

### Matter Data Model

```
Node (the physical device)
└── Endpoint 0  — Root Node (mandatory, has commissioning clusters)
└── Endpoint 1  — OnOff Light  ← we create this
    ├── Identify cluster
    ├── Groups cluster
    ├── OnOff cluster   ← the attribute we care about (on_off = true/false)
    └── ... other mandatory clusters
```

`esp-matter` creates all of this for you when you call
`on_off_light::create(node, &config, ...)`.

### Attribute Update Flow

```
Matter Controller (phone/hub)
    │  sends OnOff command over Thread
    ▼
esp-matter stack updates the OnOff attribute in its data model
    │  calls app_attribute_update_cb()
    ▼
app_driver_attribute_update()
    │  reads the new boolean value
    ▼
gpio_set_level(LED_GPIO, ...)   ← LED turns on or off
```

## Factory Reset

Hold the BOOT button (GPIO 9) for 10 seconds to erase the Matter fabric and
return the device to an unprovisioned state. (This uses `app_reset` from
esp-matter which monitors the button automatically.)

## Troubleshooting

| Symptom | Fix |
|---------|-----|
| `ESP_MATTER_PATH` not found | Run `source ~/esp/esp-matter/export.sh` |
| Flash too small errors | Confirm 4 MB flash; check `partitions.csv` |
| Commissioning fails | Make sure Thread border router is reachable |
| LED doesn't react | Check wiring and `LED_GPIO` define in `app_driver.cpp` |

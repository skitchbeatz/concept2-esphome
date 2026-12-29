# Concept2 PM5 ESPHome Integration

[![Validate](https://github.com/skitchbeatz/concept2-esphome/actions/workflows/validate.yaml/badge.svg)](https://github.com/skitchbeatz/concept2-esphome/actions/workflows/validate.yaml)
[![Release](https://img.shields.io/github/v/release/skitchbeatz/concept2-esphome)](https://github.com/skitchbeatz/concept2-esphome/releases)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

A native, high-fidelity Bluetooth integration for **Concept2 PM5** monitors (**RowErg**, **SkiErg**, and **BikeErg**) via ESPHome. It uses Concept2's proprietary BLE Rowing (`0x0030`), Device Information (`0x0010`), and CSAFE Control (`0x0020`) services — bypassing the limited generic FTMS protocol.

## Why ESPHome Native?

Compared to host-side Home Assistant integrations running over Bluetooth Proxy, running directly on an ESP32 next to your erg gives you:

- **Edge autonomy & `<20 ms` local reactions**: Drive a gym fan, LED power-zone strip, or interval buzzer directly from the ESP32 even if Home Assistant restarts or Wi-Fi drops (see [`examples/gym_edge.yaml`](examples/gym_edge.yaml)).
- **Bluetooth Proxy slot isolation**: Dedicated ESP32 handles keep high-frequency PM5 telemetry off your shared HA Bluetooth Proxy slots and let you apply ESPHome `throttle`/`delta` filters on-device.
- **Native Multi-Erg support**: Connect RowErg, SkiErg, and BikeErg machines on one ESP32 with auto-detected machine types from the PM5.
- **Zero HACS / Python dependency churn**: Self-contained C++ component validated against modern ESPHome (`esp-idf`).

## Recommended Setup: C++ `external_component`

Requires ESPHome with the **ESP-IDF** framework (the default for ESP32 in ESPHome 2026+).

```yaml
esp32:
  board: esp32dev
  framework:
    type: esp-idf

external_components:
  - source: github://skitchbeatz/concept2-esphome@main
    components: [concept2_pm5]

time:
  - platform: homeassistant
    id: ha_time

esp32_ble_tracker:

ble_client:
  - mac_address: "EE:40:42:FC:96:C8"
    id: pm5_ble

switch:
  - platform: concept2_pm5
    concept2_pm5_id: row_erg
    ble_connection:
      name: "RowErg BLE Connection"
    persistent_connection:
      name: "RowErg Persistent Connection"

concept2_pm5:
  id: row_erg
  ble_client_id: pm5_ble
  time_id: ha_time
  sync_time: true
  direct_characteristics: true   # Subscribes to 0x33/0x35/0x39/0x3A to avoid 0x0080 truncation
  clear_on_disconnect: true      # Clears live metrics on disconnect; preserves EOW & diagnostics
  persistent_connection: false   # Default OFF (Auto-Sleep); toggle live in HA via switch above
  idle_terminate_timeout: 15min  # Ends abandoned workouts so EOW summary is captured (0s disables)
  idle_disconnect_timeout: 15min # Drops BLE when not persistent; accepts 3d/7d or 0s
  idle_cooldown: 90s
  battery_poll_interval: 60s
  odometer_poll_interval: 300s
  hrm_poll_interval: 30s
```

See full configurations in [`examples/`](examples/):
- [`examples/basic.yaml`](examples/basic.yaml) — Full single-PM5 config with all sensors, diagnostics, and buttons
- [`examples/multi_erg.yaml`](examples/multi_erg.yaml) — RowErg + SkiErg + BikeErg on a single ESP32 (`direct_characteristics: false`)
- [`examples/gym_edge.yaml`](examples/gym_edge.yaml) — Local PWM fan + WS2812 power-zone LED strip automation

### Supported Entities (`external_component`)

All numeric sensors include proper Home Assistant `device_class`, `state_class`, and units (`kcal` for Concept2 calories).

| Group | Keys |
| :--- | :--- |
| **Live Status (`0x31`/`0x32`)** | `elapsed_time`, `distance`, `drag_factor`, `total_work_distance`, `workout_duration`, `speed`, `stroke_rate`, `heart_rate`, `pace_500m`, `avg_pace_500m`, `rest_distance`, `rest_time` |
| **Power & Calories (`0x32`/`0x33`/`0x36`)** | `power` (instantaneous stroke power), `avg_power` (workout avg), `split_avg_power`, `split_avg_pace_500m`, `split_avg_calories`, `total_calories`, `calories_per_hour`, `interval_count` |
| **Stroke Biomechanics (`0x35`/`0x36`)** | `stroke_count`, `drive_length`, `drive_time`, `recovery_time`, `stroke_distance`, `peak_drive_force`, `avg_drive_force`, `force_ratio` (avg ÷ peak), `work_per_stroke`, `projected_work_time`, `projected_work_distance` |
| **Splits (`0x37`/`0x38`)** | `last_split_time`, `last_split_distance`, `last_split_number`, `last_split_avg_pace_500m`, `last_split_avg_power`, `last_split_avg_stroke_rate`, `last_split_work_heart_rate`, `last_split_rest_heart_rate`, `last_split_calories`, `last_split_avg_drag_factor` |
| **End-of-Workout (`0x39`/`0x3A`)** | `eow_elapsed_time`, `eow_distance`, `eow_avg_stroke_rate`, `eow_avg_pace_500m`, `eow_avg_power`, `eow_total_calories`, `eow_avg_calories_per_hour`, `eow_avg_drag_factor`, `eow_ending_heart_rate`, `eow_avg_heart_rate`, `eow_min_heart_rate`, `eow_max_heart_rate`, `eow_recovery_heart_rate`, `eow_split_count` |
| **CSAFE Diagnostics (`0x0021`/`0x0022`)** | `battery_level` (%), `odometer` (lifetime meters, `total_increasing`), `hrm_manufacturer_id`, `hrm_belt_id` |
| **Text Sensors** | `workout_state`, `rowing_state`, `stroke_state`, `workout_type`, `interval_type`, `erg_machine_type`, `pace_formatted` (`m:ss.s`), `avg_pace_formatted`, `eow_workout_type`, `eow_avg_pace_formatted`, `hrm_device_type`, `model_number`, `serial_number`, `hardware_revision`, `firmware_revision` |
| **Binary Sensors** | `connected`, `active` |
| **Switches** | `ble_connection` (stays synced across idle sleep & cooldown re-enable), `persistent_connection` (`config`, defaults **OFF** / `RESTORE_DEFAULT_OFF`) |
| **Buttons (CSAFE)** | `terminate_workout`, `sync_time`, `start_just_row`, `start_2000m`, `start_5000m`, `start_30min` |

### Connection Modes: Auto-Sleep vs. Persistent Connection

Concept2 PM5 firmware only advertises over Bluetooth when you open **Menu → Connect**. Once the monitor sleeps or disconnects, you have to press **Connect** again to start a new BLE session. This integration supports both workflows:

- **Auto-Sleep Mode (default — `persistent_connection: false`)**: Terminates any abandoned workout after `idle_terminate_timeout` (`15min`), then disconnects after `idle_disconnect_timeout` (`15min`) + `90s` cooldown so the PM5 can fully sleep and release BLE for ErgData/Zwift/EXR.
- **Persistent Connection Mode (`persistent_connection` switch ON)**: Keeps the BLE link alive across sessions so you can sit down, pull the handle, and start tracking immediately without pressing **Connect** again (until the next ESP32 reboot). Abandoned workouts are still terminated after `idle_terminate_timeout` so End-of-Workout summaries are captured. To protect D-cell battery life during long idle periods, periodic CSAFE polling (battery, odometer, HRM) automatically pauses 5 minutes after you stop rowing and resumes on the next workout. *(In real-world testing on a Model D PM5, a persistent silent connection lasted ~9 months on a set of D-cells — though battery life will vary.)*
- **Multi-Day Timeout Alternative**: Leave `persistent_connection` OFF and set `idle_disconnect_timeout: 3d` (or `7d`) with `idle_terminate_timeout: 15min`. That stays connected through daily workouts and only drops BLE after extended inactivity.

> **Note:** Toggle `ble_connection` off anytime to release the PM5 for ErgData, Zwift, or EXR. If your Home Assistant instance uses US Imperial units, it may auto-convert newly created distance sensors (e.g., Lifetime Meters, EOW Distance) to feet — open the entity's settings in HA to switch its display unit back to `m`.

## Alternative: Standalone YAML Package (`0x0080` Multiplexed Only)

If you prefer a single YAML package without C++ external components (read-only `0x0080` telemetry, no CSAFE battery/clock/buttons), use ESPHome's parameterized `files:` + `vars:` syntax (this also supports importing multiple ergs on one ESP32):

```yaml
esp32_ble_tracker:

packages:
  concept2:
    url: https://github.com/skitchbeatz/concept2-esphome
    ref: main
    files:
      - path: components/concept2_pm5.yaml
        vars:
          c2_mac: "EE:40:42:FC:96:C8"
          c2_name: "RowErg"
          c2_id: "row_erg"
          c2_icon_device: "mdi:rowing"
```

## Tested Hardware & Compatibility

- **ESP32 boards**: Olimex `ESP32-POE-ISO` (Ethernet), `ESP32-WROOM` (`esp32dev`, Wi-Fi)
- **Monitors**: Verified live on a **Concept2 PM5 Model D** (HW `634`, FW `8200-000372-168.000`); protocol-compatible with **RowErg**, **SkiErg**, and **BikeErg**
- **Software**: Verified live on **ESPHome `2026.12.2`** with **ESP-IDF `6.1.1`**, running concurrently alongside a second active BLE client (LifeSmart FTMS treadmill)

## Protocol Notes

Concept2 exposes its proprietary services under base UUID `CE06xxxx-43E5-11E4-916C-0800200C9A66`:

- **`0x0010` Device Information**: Read-only strings (`0x0011` model, `0x0012` serial, `0x0013` hardware rev, `0x0014` firmware rev, `0x0016` erg machine type).
- **`0x0020` CSAFE Control**: Bidirectional command channel (`0x0021` RX write, `0x0022` TX notify). Frames are delimited by `0xF1`…`0xF2`, XOR-checksummed, byte-stuffed with `0xF3` for `0xF0`–`0xF3`, and written in `≤20`-byte BLE chunks. Workout durations use **big-endian** 32-bit values, whereas telemetry and odometer (`0x9B`) values are **little-endian**.
- **`0x0030` Rowing Telemetry (`0x0031`–`0x003A` & `0x0080`)**: When subscribed only to the multiplexed `0x0080` stream, the PM5 enforces a 19-byte payload limit by rearranging and dropping fields:
  - `0x32` (19 bytes mux) carries workout **`avg_power`** at bytes `16..17` (moved out of `0x33`).
  - `0x36` (17 bytes mux) carries **`work_per_stroke`** at bytes `15..16` (moved out of `0x35`), while instantaneous stroke power is at bytes `3..4`.
  - `0x39` and `0x3A` (18 bytes mux) drop `avg_pace` and `split_type`, respectively — which is why `direct_characteristics: true` subscribes directly to `0x33`/`0x35`/`0x39`/`0x3A` and deduplicates overlapping fields.

## Development & Tests

Run the native C++20 unit tests for the BLE packet parsers and CSAFE codec:

```bash
g++ -std=c++20 -Wall -Wextra -Werror \
  -Icomponents/concept2_pm5 \
  components/concept2_pm5/pm5_protocol.cpp \
  tests/test_protocol.cpp \
  -o tests/test_protocol
./tests/test_protocol
```

Validate all example configurations with ESPHome:

```bash
esphome config examples/basic.yaml
esphome config examples/multi_erg.yaml
esphome config examples/gym_edge.yaml
esphome config examples/package_ci.yaml
```

## License

MIT License — see [`LICENSE`](LICENSE).

---

*This project is not affiliated with Concept2, Inc. All product names, logos, and brands are property of their respective owners.*

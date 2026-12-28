# Concept2 PM5 ESPHome Integration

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

concept2_pm5:
  id: row_erg
  ble_client_id: pm5_ble
  time_id: ha_time
  sync_time: true
  direct_characteristics: true   # Subscribes to 0x33/0x35/0x39/0x3A to avoid 0x0080 truncation
  clear_on_disconnect: true      # Clears live metrics on disconnect; preserves EOW & diagnostics
  idle_disconnect_timeout: 15min # Ends workout & disconnects so PM5 can sleep (0s disables)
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
| **Switches** | `ble_connection` (stays synced across idle sleep & cooldown re-enable) |
| **Buttons (CSAFE)** | `terminate_workout`, `sync_time`, `start_just_row`, `start_2000m`, `start_5000m`, `start_30min` |

> **Note:** Turning on the PM5's Bluetooth **Connect** screen allows the ESP32 to pair and connect automatically. Toggle `ble_connection` off when you want to release the PM5 for ErgData, Zwift, or EXR. If your Home Assistant instance uses US Imperial units, it may auto-convert newly created distance sensors (e.g., Lifetime Meters, EOW Distance) to feet — open the entity's settings in HA to switch its display unit back to `m`.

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

# Concept2 ESPHome Integration 🚣‍♂️

A high-performance, direct Bluetooth integration for Concept2 PM5 monitors into Home Assistant via ESPHome. Supports **RowErg**, **SkiErg**, and **BikeErg**.

## ✨ Why this integration?

Most Home Assistant Concept2 integrations rely on the generic Bluetooth **FTMS (Fitness Machine Service)** protocol. While functional, FTMS is a "lowest common denominator" standard that omits significant amounts of data available from the PM5.

This integration is fundamentally different:

-   **ESPHome Native**: Runs directly on an ESP32. This offloads Bluetooth processing from your Home Assistant host, eliminates "Bluetooth Proxy" latency, and provides near-instant auto-reconnection as soon as you turn on the PM5.
-   **Proprietary PM5 Protocol**: Bypasses the generic FTMS channel. It taps directly into Concept2’s proprietary CSAFE multiplexed characteristic (`0x0080`), mirroring the robust connection used by official Concept2 apps.
-   **Unrivaled Data Depth**: Exposes 16+ metrics that standard integrations miss:
    -   **Stroke Biomechanics**: Peak Drive Force (lbf), Drive Length (m), Drive Time (s).
    -   **Advanced Power**: Work per Stroke (Joules), Split/Interval Average Power.
    -   **Technique**: Real-time Drag Factor (calibrate your damper without looking down!).
    -   **Session Data**: Precise Stroke Count, Distance (0.1m precision), and Workout State.

## 🚀 Quick Start

This integration is packaged as a reusable ESPHome module. You don't need to copy-paste the complex parser logic—just import it.

1.  **Add the following to your ESPHome configuration:**

```yaml
substitutions:
  c2_mac: "EE:40:42:FC:96:C8"  # Your PM5 Bluetooth MAC Address
  c2_name: "RowErg"            # Friendly name for your machine
  c2_id: "row_erg"             # Internal ID prefix (lowercase, no spaces)

packages:
  concept2:
    url: github://skitchbeatz/concept2-esphome/components/concept2_pm5.yaml@main
```

2.  **Flash your ESP32.**
3.  **Turn on your PM5** and select "Connect" from the Bluetooth menu.

## 🎿 Hardware & Capacity

-   **Tested Hardware**: ESP32-POE-ISO, ESP32-WROOM series.
-   **Multi-Machine Support**: A single ESP32 can typically handle up to **3 active Bluetooth connections**. Because this integration is highly efficient (subscribing to only one characteristic per machine), you can track a RowErg, SkiErg, and BikeErg simultaneously on one device by importing the package multiple times with different substitutions.

---

*This project is not affiliated with Concept2, Inc. All product names, logos, and brands are property of their respective owners.*

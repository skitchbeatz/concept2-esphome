# Concept2 ESPHome Deep Integration 🚣‍♂️

> A high-fidelity, direct Bluetooth integration for Concept2 PM5 monitors (RowErg, SkiErg, BikeErg) into Home Assistant via ESPHome.

---

## 🌟 1. Market This As Different

Most fitness machine integrations rely on generic Bluetooth **FTMS (Fitness Machine Service)** protocol via a Home Assistant Bluetooth proxy. While functional, they leave a ton of data on the table.

This is fundamentally different and **better**:
1. **ESPHome Native & Offloaded**: Runs entirely on the ESP32. No Home Assistant Bluetooth stack overhead, no dropouts. It instantly auto-reconnects as soon as you turn on the PM5.
2. **Proprietary PM5 Protocol**: Bypasses the generic FTMS channel. It taps directly into Concept2’s proprietary CSAFE multiplexed characteristic (`0x0080`), mirroring how Concept2's official apps connect via Bluetooth.
3. **Unmatched Data Depth (16+ Metrics)**: Serious training data directly into Home Assistant:
   - Work per Stroke (Joules)
   - Peak Drive Force (lbs)
   - Drive Length & Time
   - Drag Factor (Crucial for damper calibration without bending down!)
   - Real-time Split Average Power & Pace

---

## 📦 2. Package and Distribute (Safely)

You can use ESPHome’s **Packages** feature to separate your code from your secrets (Wi-Fi, MAC address, passwords, etc.).
I've created a template file below (`components/concept2_pm5.yaml`) that turns your complex code into a neat reusable module using `substitutions`.

If you publish this repository on GitHub, users don't even need to download the file. They can simply add this to their ESP32 configuration:

```yaml
substitutions:
  c2_mac: "EE:40:42:FC:96:C8"  # Replace with their PM5 MAC address
  c2_name: "RowErg"            # Name prefix for the HA sensors
  c2_id: "row_erg"             # Internal ID prefix

packages:
  concept2:
    url: github://reganmccullough/concept2-homeassistant/components/concept2_pm5.yaml
    # Users can also use a local file:
    # file: components/concept2_pm5.yaml
```

---

## 🎿 3. Extending to SkiErg & BikeErg

### Do the others work?
**Yes!** The SkiErg and BikeErg use the exact same PM5 monitor and the exact same multiplexed BLE protocol. The raw parser we just built will parse data from a SkiErg or BikeErg **out of the box**. (The only minor difference is the PM5 automatically scales "Pace" differently for BikeErg vs RowErg).

### Do we have ESP32 capacity for this?
**Absolutely.** 
A standard ESP32 (like your ESP32-POE or WROOM) supports **3 active BLE client connections simultaneously** in its radio stack. 

Because we engineered this integration to use exactly *one* connection and subscribe to just *one* multiplexed characteristic per machine, you could have a RowErg, SkiErg, and BikeErg **all connected to the exact same ESP32 at the same time**.

You would literally just declare the `concept2_pm5.yaml` package three times with three different MAC addresses and names!

#pragma once

#ifdef USE_ESP32

#include "esphome/components/ble_client/ble_client.h"
#include "esphome/components/esp32_ble_tracker/esp32_ble_tracker.h"
#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#include "esphome/core/helpers.h"
#include "pm5_protocol.h"

#include <deque>
#include <set>
#include <string>
#include <vector>

#ifdef USE_SENSOR
#include "esphome/components/sensor/sensor.h"
#endif
#ifdef USE_TEXT_SENSOR
#include "esphome/components/text_sensor/text_sensor.h"
#endif
#ifdef USE_BINARY_SENSOR
#include "esphome/components/binary_sensor/binary_sensor.h"
#endif
#ifdef USE_BUTTON
#include "esphome/components/button/button.h"
#endif
#ifdef USE_SWITCH
#include "esphome/components/switch/switch.h"
#endif
#ifdef USE_TIME
#include "esphome/components/time/real_time_clock.h"
#endif

#include <esp_gattc_api.h>

namespace esphome::concept2_pm5 {

namespace espbt = esphome::esp32_ble_tracker;

// Concept2 PM5 BLE UUIDs (CE06xxxx-43E5-11E4-916C-0800200C9A66)
static const espbt::ESPBTUUID C2_DEVINFO_SERVICE_UUID =
    espbt::ESPBTUUID::from_raw("CE060010-43E5-11E4-916C-0800200C9A66");
static const espbt::ESPBTUUID C2_MODEL_CHAR_UUID =
    espbt::ESPBTUUID::from_raw("CE060011-43E5-11E4-916C-0800200C9A66");
static const espbt::ESPBTUUID C2_SERIAL_CHAR_UUID =
    espbt::ESPBTUUID::from_raw("CE060012-43E5-11E4-916C-0800200C9A66");
static const espbt::ESPBTUUID C2_HW_REV_CHAR_UUID =
    espbt::ESPBTUUID::from_raw("CE060013-43E5-11E4-916C-0800200C9A66");
static const espbt::ESPBTUUID C2_FW_REV_CHAR_UUID =
    espbt::ESPBTUUID::from_raw("CE060014-43E5-11E4-916C-0800200C9A66");
static const espbt::ESPBTUUID C2_ERG_TYPE_CHAR_UUID =
    espbt::ESPBTUUID::from_raw("CE060016-43E5-11E4-916C-0800200C9A66");

static const espbt::ESPBTUUID C2_CONTROL_SERVICE_UUID =
    espbt::ESPBTUUID::from_raw("CE060020-43E5-11E4-916C-0800200C9A66");
static const espbt::ESPBTUUID C2_CSAFE_RX_CHAR_UUID =
    espbt::ESPBTUUID::from_raw("CE060021-43E5-11E4-916C-0800200C9A66");
static const espbt::ESPBTUUID C2_CSAFE_TX_CHAR_UUID =
    espbt::ESPBTUUID::from_raw("CE060022-43E5-11E4-916C-0800200C9A66");

static const espbt::ESPBTUUID C2_ROWING_SERVICE_UUID =
    espbt::ESPBTUUID::from_raw("CE060030-43E5-11E4-916C-0800200C9A66");
static const espbt::ESPBTUUID C2_CHAR_0033_UUID =
    espbt::ESPBTUUID::from_raw("CE060033-43E5-11E4-916C-0800200C9A66");
static const espbt::ESPBTUUID C2_CHAR_0035_UUID =
    espbt::ESPBTUUID::from_raw("CE060035-43E5-11E4-916C-0800200C9A66");
static const espbt::ESPBTUUID C2_CHAR_0039_UUID =
    espbt::ESPBTUUID::from_raw("CE060039-43E5-11E4-916C-0800200C9A66");
static const espbt::ESPBTUUID C2_CHAR_003A_UUID =
    espbt::ESPBTUUID::from_raw("CE06003A-43E5-11E4-916C-0800200C9A66");
static const espbt::ESPBTUUID C2_CHAR_0080_UUID =
    espbt::ESPBTUUID::from_raw("CE060080-43E5-11E4-916C-0800200C9A66");

class Concept2PM5;

#ifdef USE_BUTTON
enum class Concept2PM5ButtonAction : uint8_t {
  TERMINATE_WORKOUT,
  SYNC_TIME,
  START_JUST_ROW,
  START_2000M,
  START_5000M,
  START_30MIN,
};

class Concept2PM5Button : public button::Button, public Parented<Concept2PM5> {
 public:
  void set_action(Concept2PM5ButtonAction action) { this->action_ = action; }

 protected:
  void press_action() override;
  Concept2PM5ButtonAction action_{Concept2PM5ButtonAction::TERMINATE_WORKOUT};
};
#endif

#ifdef USE_SWITCH
class Concept2PM5BleSwitch : public switch_::Switch, public Parented<Concept2PM5> {
 protected:
  void write_state(bool state) override;
};

class Concept2PM5PersistentSwitch : public switch_::Switch, public Component, public Parented<Concept2PM5> {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::AFTER_BLUETOOTH - 2.0f; }

 protected:
  void write_state(bool state) override;
};
#endif

class Concept2PM5 final : public ble_client::BLEClientNode, public PollingComponent {
 public:
  void setup() override;
  void update() override;
  void dump_config() override;
  // Run strictly after BLEClient::setup() so parent()->enabled is initialized
  float get_setup_priority() const override { return setup_priority::AFTER_BLUETOOTH - 1.0f; }

  void gattc_event_handler(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if,
                           esp_ble_gattc_cb_param_t *param) override;

  // Configuration setters
  void set_direct_characteristics(bool v) { this->direct_characteristics_ = v; }
  void set_clear_on_disconnect(bool v) { this->clear_on_disconnect_ = v; }
  void set_sync_time_enabled(bool v) { this->sync_time_enabled_ = v; }
  void set_persistent_connection(bool enabled);
  bool is_persistent_connection() const { return this->persistent_connection_; }
  void set_idle_terminate_timeout(uint32_t ms) { this->idle_terminate_timeout_ms_ = ms; }
  void set_idle_disconnect_timeout(uint32_t ms) { this->idle_disconnect_timeout_ms_ = ms; }
  void set_idle_cooldown(uint32_t ms) { this->idle_cooldown_ms_ = ms; }
  void set_battery_poll_interval(uint32_t ms) { this->battery_poll_interval_ms_ = ms; }
  void set_odometer_poll_interval(uint32_t ms) { this->odometer_poll_interval_ms_ = ms; }
  void set_hrm_poll_interval(uint32_t ms) { this->hrm_poll_interval_ms_ = ms; }

#ifdef USE_TIME
  void set_time_id(time::RealTimeClock *time_id) { this->time_id_ = time_id; }
#endif

  // Public CSAFE actions (also callable from ESPHome lambdas!)
  void terminate_workout();
  void sync_time(bool force = false);
  void start_just_row(bool splits = true);
  void start_fixed_distance(uint32_t meters, uint32_t split_meters = 500);
  void start_fixed_time(uint32_t seconds, uint32_t split_seconds = 300);
  void set_hrbelt_info(uint8_t mfg_id, uint8_t dev_type, uint32_t belt_id, uint8_t user_num = 0);
  void poll_battery();
  void poll_odometer();
  void poll_hrbelt_info();

  void set_ble_enabled(bool enabled);
  bool is_connected() const { return this->connected_; }

#ifdef USE_SWITCH
  void set_ble_connection_switch(switch_::Switch *sw) { this->ble_connection_switch_ = sw; }
#endif

#ifdef USE_SENSOR
  // Live 0x0031
  SUB_SENSOR(elapsed_time)
  SUB_SENSOR(distance)
  SUB_SENSOR(drag_factor)
  SUB_SENSOR(total_work_distance)
  SUB_SENSOR(workout_duration)
  // Live 0x0032
  SUB_SENSOR(speed)
  SUB_SENSOR(stroke_rate)
  SUB_SENSOR(heart_rate)
  SUB_SENSOR(pace_500m)
  SUB_SENSOR(avg_pace_500m)
  SUB_SENSOR(rest_distance)
  SUB_SENSOR(rest_time)
  // Power & Calories (0x0032 / 0x0033 / 0x0036)
  SUB_SENSOR(power)
  SUB_SENSOR(avg_power)
  SUB_SENSOR(split_avg_power)
  SUB_SENSOR(split_avg_pace_500m)
  SUB_SENSOR(split_avg_calories)
  SUB_SENSOR(total_calories)
  SUB_SENSOR(calories_per_hour)
  SUB_SENSOR(interval_count)
  // Stroke biomechanics (0x0035 / 0x0036)
  SUB_SENSOR(stroke_count)
  SUB_SENSOR(drive_length)
  SUB_SENSOR(drive_time)
  SUB_SENSOR(recovery_time)
  SUB_SENSOR(stroke_distance)
  SUB_SENSOR(peak_drive_force)
  SUB_SENSOR(avg_drive_force)
  SUB_SENSOR(force_ratio)
  SUB_SENSOR(work_per_stroke)
  SUB_SENSOR(projected_work_time)
  SUB_SENSOR(projected_work_distance)
  // Splits (0x0037 / 0x0038)
  SUB_SENSOR(last_split_time)
  SUB_SENSOR(last_split_distance)
  SUB_SENSOR(last_split_number)
  SUB_SENSOR(last_split_avg_pace_500m)
  SUB_SENSOR(last_split_avg_power)
  SUB_SENSOR(last_split_avg_stroke_rate)
  SUB_SENSOR(last_split_work_heart_rate)
  SUB_SENSOR(last_split_rest_heart_rate)
  SUB_SENSOR(last_split_calories)
  SUB_SENSOR(last_split_avg_drag_factor)
  // End-of-workout summary (0x0039 / 0x003A)
  SUB_SENSOR(eow_elapsed_time)
  SUB_SENSOR(eow_distance)
  SUB_SENSOR(eow_avg_stroke_rate)
  SUB_SENSOR(eow_avg_pace_500m)
  SUB_SENSOR(eow_avg_power)
  SUB_SENSOR(eow_total_calories)
  SUB_SENSOR(eow_avg_calories_per_hour)
  SUB_SENSOR(eow_avg_drag_factor)
  SUB_SENSOR(eow_ending_heart_rate)
  SUB_SENSOR(eow_avg_heart_rate)
  SUB_SENSOR(eow_min_heart_rate)
  SUB_SENSOR(eow_max_heart_rate)
  SUB_SENSOR(eow_recovery_heart_rate)
  SUB_SENSOR(eow_split_count)
  // CSAFE diagnostics
  SUB_SENSOR(battery_level)
  SUB_SENSOR(odometer)
  SUB_SENSOR(hrm_manufacturer_id)
  SUB_SENSOR(hrm_belt_id)
#endif

#ifdef USE_TEXT_SENSOR
  SUB_TEXT_SENSOR(workout_state)
  SUB_TEXT_SENSOR(rowing_state)
  SUB_TEXT_SENSOR(stroke_state)
  SUB_TEXT_SENSOR(workout_type)
  SUB_TEXT_SENSOR(interval_type)
  SUB_TEXT_SENSOR(erg_machine_type)
  SUB_TEXT_SENSOR(pace_formatted)
  SUB_TEXT_SENSOR(avg_pace_formatted)
  SUB_TEXT_SENSOR(eow_workout_type)
  SUB_TEXT_SENSOR(eow_avg_pace_formatted)
  SUB_TEXT_SENSOR(hrm_device_type)
  SUB_TEXT_SENSOR(model_number)
  SUB_TEXT_SENSOR(serial_number)
  SUB_TEXT_SENSOR(hardware_revision)
  SUB_TEXT_SENSOR(firmware_revision)
#endif

#ifdef USE_BINARY_SENSOR
  SUB_BINARY_SENSOR(connected)
  SUB_BINARY_SENSOR(active)
#endif

 protected:
  bool discover_characteristics_();
  void finish_connection_setup_();
  void handle_disconnect_();
  void clear_live_sensors_();

  void handle_0080_(const uint8_t *data, uint16_t len);
  void handle_0031_(const uint8_t *data, uint16_t len);
  void handle_0032_(const uint8_t *data, uint16_t len);
  void handle_0033_(const uint8_t *data, uint16_t len);
  void handle_0035_(const uint8_t *data, uint16_t len);
  void handle_0036_(const uint8_t *data, uint16_t len);
  void handle_0037_(const uint8_t *data, uint16_t len);
  void handle_0038_(const uint8_t *data, uint16_t len);
  void handle_0039_(const uint8_t *data, uint16_t len);
  void handle_003A_(const uint8_t *data, uint16_t len);
  void handle_csafe_tx_(const uint8_t *data, uint16_t len);
  void handle_devinfo_read_(uint16_t handle, const uint8_t *value, uint16_t len);

  void queue_devinfo_reads_();
  void pump_devinfo_reads_();
  void queue_csafe_frame_(const std::vector<uint8_t> &frame);
  void pump_csafe_tx_();

  void register_notify_handle_(uint16_t handle);

  // Configuration
  bool direct_characteristics_{true};
  bool clear_on_disconnect_{true};
  bool sync_time_enabled_{true};
  bool persistent_connection_{false};
  uint32_t idle_terminate_timeout_ms_{15U * 60U * 1000U};
  uint32_t idle_disconnect_timeout_ms_{15U * 60U * 1000U};
  uint32_t idle_cooldown_ms_{90U * 1000U};
  uint32_t battery_poll_interval_ms_{60U * 1000U};
  uint32_t odometer_poll_interval_ms_{300U * 1000U};
  uint32_t hrm_poll_interval_ms_{30U * 1000U};

#ifdef USE_TIME
  time::RealTimeClock *time_id_{nullptr};
#endif
#ifdef USE_SWITCH
  switch_::Switch *ble_connection_switch_{nullptr};
#endif

  // GATT handles
  uint16_t char_handle_0080_{0};
  uint16_t char_handle_0033_{0};
  uint16_t char_handle_0035_{0};
  uint16_t char_handle_0039_{0};
  uint16_t char_handle_003A_{0};
  uint16_t char_handle_csafe_rx_{0};
  uint16_t char_handle_csafe_tx_{0};
  uint16_t char_handle_model_{0};
  uint16_t char_handle_serial_{0};
  uint16_t char_handle_hw_rev_{0};
  uint16_t char_handle_fw_rev_{0};
  uint16_t char_handle_erg_type_{0};

  // Async BLE state
  std::set<uint16_t> pending_notify_regs_;
  std::deque<uint16_t> read_queue_;
  bool read_in_flight_{false};
  std::deque<std::vector<uint8_t>> tx_queue_;
  bool tx_in_flight_{false};
  uint32_t tx_started_ms_{0};
  std::vector<uint8_t> csafe_rx_buf_;

  // Session state
  bool connected_{false};
  bool idle_sleeping_{false};
  uint32_t connected_at_ms_{0};
  uint32_t last_active_ms_{0};
  uint32_t last_csafe_activity_ms_{0};
  uint32_t idle_sleep_started_ms_{0};
  uint32_t terminating_at_ms_{0};
  bool terminated_this_idle_{false};
  uint32_t last_time_sync_ms_{0};
  bool time_synced_this_conn_{false};
  uint32_t last_battery_poll_ms_{0};
  uint32_t last_odometer_poll_ms_{0};
  uint32_t last_hrm_poll_ms_{0};
  int16_t last_workout_state_{-1};
};

}  // namespace esphome::concept2_pm5

#endif  // USE_ESP32

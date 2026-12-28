#ifdef USE_ESP32

#include "concept2_pm5.h"
#include "esphome/core/log.h"

#include <algorithm>
#include <cinttypes>
#include <cmath>

namespace esphome::concept2_pm5 {

static const char *const TAG = "concept2_pm5";
static constexpr size_t MAX_BLE_WRITE_CHUNK = 20;
static constexpr size_t MAX_CSAFE_RX_BUF = 128;
static constexpr uint32_t TX_TIMEOUT_MS = 1500;
static constexpr uint32_t TIME_SYNC_GRACE_MS = 1500;
static constexpr uint32_t TIME_SYNC_RATE_LIMIT_MS = 6U * 60U * 60U * 1000U;
static constexpr uint32_t TERMINATE_GRACE_MS = 10U * 1000U;
static constexpr uint32_t CSAFE_IDLE_POLL_WINDOW_MS = 5U * 60U * 1000U;

#ifdef USE_BUTTON
void Concept2PM5Button::press_action() {
  if (this->parent_ == nullptr)
    return;
  switch (this->action_) {
    case Concept2PM5ButtonAction::TERMINATE_WORKOUT:
      this->parent_->terminate_workout();
      break;
    case Concept2PM5ButtonAction::SYNC_TIME:
      this->parent_->sync_time(true);
      break;
    case Concept2PM5ButtonAction::START_JUST_ROW:
      this->parent_->start_just_row(true);
      break;
    case Concept2PM5ButtonAction::START_2000M:
      this->parent_->start_fixed_distance(2000, 500);
      break;
    case Concept2PM5ButtonAction::START_5000M:
      this->parent_->start_fixed_distance(5000, 1000);
      break;
    case Concept2PM5ButtonAction::START_30MIN:
      this->parent_->start_fixed_time(30U * 60U, 5U * 60U);
      break;
  }
}
#endif

#ifdef USE_SWITCH
void Concept2PM5BleSwitch::write_state(bool state) {
  if (this->parent_ != nullptr) {
    this->parent_->set_ble_enabled(state);
  }
  this->publish_state(state);
}

void Concept2PM5PersistentSwitch::setup() {
  auto initial = this->get_initial_state_with_restore_mode();
  bool val = initial.value_or(this->parent_ != nullptr && this->parent_->is_persistent_connection());
  if (val) {
    this->turn_on();
  } else {
    this->turn_off();
  }
}

void Concept2PM5PersistentSwitch::write_state(bool state) {
  if (this->parent_ != nullptr) {
    this->parent_->set_persistent_connection(state);
  }
  this->publish_state(state);
}
#endif

void Concept2PM5::set_persistent_connection(bool enabled) {
  this->persistent_connection_ = enabled;
  if (enabled && this->idle_sleeping_) {
    ESP_LOGI(TAG, "[%s] Persistent mode enabled; canceling idle sleep cooldown", this->parent()->address_str());
    this->idle_sleeping_ = false;
    this->parent()->set_enabled(true);
#ifdef USE_SWITCH
    if (this->ble_connection_switch_ != nullptr) {
      this->ble_connection_switch_->publish_state(true);
    }
#endif
  }
}

void Concept2PM5::set_ble_enabled(bool enabled) {
  // Manual control overrides any pending idle sleep or termination grace period
  this->idle_sleeping_ = false;
  this->terminating_at_ms_ = 0;
  this->parent()->set_enabled(enabled);
}

void Concept2PM5::setup() {
#ifdef USE_SWITCH
  if (this->ble_connection_switch_ != nullptr) {
    this->ble_connection_switch_->publish_state(this->parent()->enabled);
  }
#endif
#ifdef USE_BINARY_SENSOR
  if (this->connected_binary_sensor_ != nullptr) {
    this->connected_binary_sensor_->publish_state(false);
  }
  if (this->active_binary_sensor_ != nullptr) {
    this->active_binary_sensor_->publish_state(false);
  }
#endif
#ifdef USE_TEXT_SENSOR
  if (this->workout_state_text_sensor_ != nullptr) {
    this->workout_state_text_sensor_->publish_state("Disconnected");
  }
  if (this->rowing_state_text_sensor_ != nullptr) {
    this->rowing_state_text_sensor_->publish_state("Disconnected");
  }
  if (this->stroke_state_text_sensor_ != nullptr) {
    this->stroke_state_text_sensor_->publish_state("Disconnected");
  }
#endif
}

void Concept2PM5::dump_config() {
  ESP_LOGCONFIG(TAG, "Concept2 PM5:");
  ESP_LOGCONFIG(TAG, "  Direct Characteristics: %s", YESNO(this->direct_characteristics_));
  ESP_LOGCONFIG(TAG, "  Clear on Disconnect: %s", YESNO(this->clear_on_disconnect_));
  ESP_LOGCONFIG(TAG, "  Clock Auto-Sync: %s", YESNO(this->sync_time_enabled_));
  ESP_LOGCONFIG(TAG, "  Persistent Connection: %s", YESNO(this->persistent_connection_));
  ESP_LOGCONFIG(TAG, "  Idle Terminate Timeout: %" PRIu32 " s", this->idle_terminate_timeout_ms_ / 1000U);
  ESP_LOGCONFIG(TAG, "  Idle Disconnect Timeout: %" PRIu32 " s", this->idle_disconnect_timeout_ms_ / 1000U);
  ESP_LOGCONFIG(TAG, "  Idle Sleep Cooldown: %" PRIu32 " s", this->idle_cooldown_ms_ / 1000U);
  ESP_LOGCONFIG(TAG, "  Battery Poll Interval: %" PRIu32 " s", this->battery_poll_interval_ms_ / 1000U);
  ESP_LOGCONFIG(TAG, "  Odometer Poll Interval: %" PRIu32 " s", this->odometer_poll_interval_ms_ / 1000U);
  ESP_LOGCONFIG(TAG, "  HRM Poll Interval: %" PRIu32 " s", this->hrm_poll_interval_ms_ / 1000U);
}

void Concept2PM5::update() {
  const uint32_t now = millis();

  // Handle post-idle sleep cooldown
  if (this->idle_sleeping_) {
    if ((now - this->idle_sleep_started_ms_) >= this->idle_cooldown_ms_) {
      ESP_LOGI(TAG, "[%s] Idle sleep cooldown complete; re-enabling BLE client", this->parent()->address_str());
      this->idle_sleeping_ = false;
      this->parent()->set_enabled(true);
#ifdef USE_SWITCH
      if (this->ble_connection_switch_ != nullptr) {
        this->ble_connection_switch_->publish_state(true);
      }
#endif
    }
    return;
  }

  if (!this->connected_)
    return;

  // Recover stalled CSAFE write queue if a WRITE_CHAR_EVT was dropped
  if (this->tx_in_flight_ && (now - this->tx_started_ms_) > TX_TIMEOUT_MS) {
    ESP_LOGW(TAG, "[%s] CSAFE write timed out; resetting TX state", this->parent()->address_str());
    this->tx_in_flight_ = false;
    this->pump_csafe_tx_();
  }

  const uint32_t idle_for = now - this->last_active_ms_;
  const bool workout_active = (this->last_workout_state_ >= 1 && this->last_workout_state_ <= 9) ||
                              this->last_workout_state_ == 13;

  // Idle workout termination (runs in both persistent and auto-sleep modes)
  if (this->idle_terminate_timeout_ms_ > 0 && !this->terminated_this_idle_ &&
      idle_for >= this->idle_terminate_timeout_ms_) {
    this->terminated_this_idle_ = true;
    if (workout_active && this->char_handle_csafe_tx_ != 0 && this->char_handle_csafe_rx_ != 0) {
      ESP_LOGI(TAG, "[%s] PM5 idle for %" PRIu32 " s; terminating active workout", this->parent()->address_str(),
               idle_for / 1000U);
      this->terminate_workout();
      this->terminating_at_ms_ = now;
    }
  }

  // Idle BLE disconnect (only when persistent mode is OFF and disconnect timeout > 0)
  if (!this->persistent_connection_ && this->idle_disconnect_timeout_ms_ > 0 &&
      idle_for >= this->idle_disconnect_timeout_ms_) {
    if (!this->terminated_this_idle_) {
      this->terminated_this_idle_ = true;
      if (workout_active && this->char_handle_csafe_tx_ != 0 && this->char_handle_csafe_rx_ != 0) {
        this->terminate_workout();
        this->terminating_at_ms_ = now;
        return;
      }
    }
    if (this->terminating_at_ms_ != 0 && (now - this->terminating_at_ms_) < TERMINATE_GRACE_MS) {
      return;
    }
    ESP_LOGW(TAG, "[%s] PM5 idle for %" PRIu32 " s; disconnecting to allow sleep", this->parent()->address_str(),
             idle_for / 1000U);
    this->terminating_at_ms_ = 0;
    this->idle_sleeping_ = true;
    this->idle_sleep_started_ms_ = now;
    this->parent()->set_enabled(false);
#ifdef USE_SWITCH
    if (this->ble_connection_switch_ != nullptr) {
      this->ble_connection_switch_->publish_state(false);
    }
#endif
    return;
  }

  // Initial + periodic CSAFE tasks (only if control service is available)
  if (this->char_handle_csafe_rx_ == 0 || this->char_handle_csafe_tx_ == 0)
    return;

#ifdef USE_TIME
  if (this->sync_time_enabled_ && !this->time_synced_this_conn_ &&
      (now - this->connected_at_ms_) >= TIME_SYNC_GRACE_MS) {
    this->sync_time(false);
  }
#endif

  // Keep CSAFE polling silent after CSAFE_IDLE_POLL_WINDOW_MS of inactivity to save D-cell batteries
  const bool csafe_active_window = (now - this->last_csafe_activity_ms_) <= CSAFE_IDLE_POLL_WINDOW_MS;

  if (this->battery_poll_interval_ms_ > 0 && (now - this->connected_at_ms_) >= 2000U &&
      (this->last_battery_poll_ms_ == 0 ||
       (csafe_active_window && (now - this->last_battery_poll_ms_) >= this->battery_poll_interval_ms_))) {
    this->last_battery_poll_ms_ = now;
    this->poll_battery();
  }

  if (this->odometer_poll_interval_ms_ > 0 && (now - this->connected_at_ms_) >= 3000U &&
      (this->last_odometer_poll_ms_ == 0 ||
       (csafe_active_window && (now - this->last_odometer_poll_ms_) >= this->odometer_poll_interval_ms_))) {
    this->last_odometer_poll_ms_ = now;
    this->poll_odometer();
  }

  if (this->hrm_poll_interval_ms_ > 0 && (now - this->connected_at_ms_) >= 4000U &&
      (this->last_hrm_poll_ms_ == 0 ||
       (csafe_active_window && (now - this->last_hrm_poll_ms_) >= this->hrm_poll_interval_ms_))) {
    this->last_hrm_poll_ms_ = now;
    this->poll_hrbelt_info();
  }
}

void Concept2PM5::register_notify_handle_(uint16_t handle) {
  if (handle == 0)
    return;
  esp_err_t err = this->parent()->register_for_notify(handle);
  if (err == ESP_OK) {
    this->pending_notify_regs_.insert(handle);
  } else {
    ESP_LOGW(TAG, "[%s] register_for_notify failed for handle 0x%04X, err=%d",
             this->parent()->address_str(), handle, err);
  }
}

bool Concept2PM5::discover_characteristics_() {
  this->char_handle_0080_ = 0;
  this->char_handle_0033_ = 0;
  this->char_handle_0035_ = 0;
  this->char_handle_0039_ = 0;
  this->char_handle_003A_ = 0;
  this->char_handle_csafe_rx_ = 0;
  this->char_handle_csafe_tx_ = 0;
  this->char_handle_model_ = 0;
  this->char_handle_serial_ = 0;
  this->char_handle_hw_rev_ = 0;
  this->char_handle_fw_rev_ = 0;
  this->char_handle_erg_type_ = 0;
  this->pending_notify_regs_.clear();
  this->read_queue_.clear();
  this->read_in_flight_ = false;
  this->tx_queue_.clear();
  this->tx_in_flight_ = false;
  this->csafe_rx_buf_.clear();

  auto *c80 = this->parent()->get_characteristic(C2_ROWING_SERVICE_UUID, C2_CHAR_0080_UUID);
  if (c80 == nullptr) {
    ESP_LOGW(TAG, "[%s] Missing required PM5 multiplexed characteristic 0x0080", this->parent()->address_str());
    return false;
  }
  this->char_handle_0080_ = c80->handle;

  if (this->direct_characteristics_) {
    if (auto *c = this->parent()->get_characteristic(C2_ROWING_SERVICE_UUID, C2_CHAR_0033_UUID))
      this->char_handle_0033_ = c->handle;
    if (auto *c = this->parent()->get_characteristic(C2_ROWING_SERVICE_UUID, C2_CHAR_0035_UUID))
      this->char_handle_0035_ = c->handle;
    if (auto *c = this->parent()->get_characteristic(C2_ROWING_SERVICE_UUID, C2_CHAR_0039_UUID))
      this->char_handle_0039_ = c->handle;
    if (auto *c = this->parent()->get_characteristic(C2_ROWING_SERVICE_UUID, C2_CHAR_003A_UUID))
      this->char_handle_003A_ = c->handle;
  }

  if (auto *c = this->parent()->get_characteristic(C2_CONTROL_SERVICE_UUID, C2_CSAFE_RX_CHAR_UUID))
    this->char_handle_csafe_rx_ = c->handle;
  if (auto *c = this->parent()->get_characteristic(C2_CONTROL_SERVICE_UUID, C2_CSAFE_TX_CHAR_UUID))
    this->char_handle_csafe_tx_ = c->handle;

#ifdef USE_TEXT_SENSOR
  if (this->model_number_text_sensor_ != nullptr) {
    if (auto *c = this->parent()->get_characteristic(C2_DEVINFO_SERVICE_UUID, C2_MODEL_CHAR_UUID))
      this->char_handle_model_ = c->handle;
  }
  if (this->serial_number_text_sensor_ != nullptr) {
    if (auto *c = this->parent()->get_characteristic(C2_DEVINFO_SERVICE_UUID, C2_SERIAL_CHAR_UUID))
      this->char_handle_serial_ = c->handle;
  }
  if (this->hardware_revision_text_sensor_ != nullptr) {
    if (auto *c = this->parent()->get_characteristic(C2_DEVINFO_SERVICE_UUID, C2_HW_REV_CHAR_UUID))
      this->char_handle_hw_rev_ = c->handle;
  }
  if (this->firmware_revision_text_sensor_ != nullptr) {
    if (auto *c = this->parent()->get_characteristic(C2_DEVINFO_SERVICE_UUID, C2_FW_REV_CHAR_UUID))
      this->char_handle_fw_rev_ = c->handle;
  }
  if (this->erg_machine_type_text_sensor_ != nullptr) {
    if (auto *c = this->parent()->get_characteristic(C2_DEVINFO_SERVICE_UUID, C2_ERG_TYPE_CHAR_UUID))
      this->char_handle_erg_type_ = c->handle;
  }
#endif

  // Subscribe to notifications (register_for_notify holds service cache release)
  this->register_notify_handle_(this->char_handle_0080_);
  this->register_notify_handle_(this->char_handle_0033_);
  this->register_notify_handle_(this->char_handle_0035_);
  this->register_notify_handle_(this->char_handle_0039_);
  this->register_notify_handle_(this->char_handle_003A_);
  this->register_notify_handle_(this->char_handle_csafe_tx_);

  if (this->pending_notify_regs_.empty()) {
    this->finish_connection_setup_();
  }
  return true;
}

void Concept2PM5::finish_connection_setup_() {
  this->node_state = espbt::ClientState::ESTABLISHED;
  this->connected_ = true;
  const uint32_t now = millis();
  this->connected_at_ms_ = now;
  this->last_active_ms_ = now;
  this->last_csafe_activity_ms_ = now;
  this->terminating_at_ms_ = 0;
  this->terminated_this_idle_ = false;
  this->time_synced_this_conn_ = false;
  this->last_battery_poll_ms_ = 0;
  this->last_odometer_poll_ms_ = 0;
  this->last_hrm_poll_ms_ = 0;
  this->last_workout_state_ = -1;

  ESP_LOGI(TAG, "[%s] Concept2 PM5 ready (mux=0x%04X, direct=%s, csafe=%s)",
           this->parent()->address_str(), this->char_handle_0080_, YESNO(this->char_handle_0035_ != 0),
           YESNO(this->char_handle_csafe_rx_ != 0 && this->char_handle_csafe_tx_ != 0));

#ifdef USE_SWITCH
  if (this->ble_connection_switch_ != nullptr) {
    this->ble_connection_switch_->publish_state(true);
  }
#endif
#ifdef USE_BINARY_SENSOR
  if (this->connected_binary_sensor_ != nullptr) {
    this->connected_binary_sensor_->publish_state(true);
  }
#endif

  this->queue_devinfo_reads_();
}

void Concept2PM5::queue_devinfo_reads_() {
  this->read_queue_.clear();
  for (uint16_t h : {this->char_handle_model_, this->char_handle_serial_, this->char_handle_hw_rev_,
                     this->char_handle_fw_rev_, this->char_handle_erg_type_}) {
    if (h != 0)
      this->read_queue_.push_back(h);
  }
  this->pump_devinfo_reads_();
}

void Concept2PM5::pump_devinfo_reads_() {
  if (!this->connected_ || this->read_in_flight_ || this->read_queue_.empty())
    return;
  uint16_t handle = this->read_queue_.front();
  this->read_queue_.pop_front();
  esp_err_t err = esp_ble_gattc_read_char(this->parent()->get_gattc_if(), this->parent()->get_conn_id(),
                                          handle, ESP_GATT_AUTH_REQ_NONE);
  if (err == ESP_OK) {
    this->read_in_flight_ = true;
  } else {
    ESP_LOGW(TAG, "[%s] Device info read failed for handle 0x%04X, err=%d",
             this->parent()->address_str(), handle, err);
    this->pump_devinfo_reads_();
  }
}

void Concept2PM5::handle_devinfo_read_(uint16_t handle, const uint8_t *value, uint16_t len) {
#ifdef USE_TEXT_SENSOR
  if (handle == this->char_handle_erg_type_) {
    if (len >= 1 && this->erg_machine_type_text_sensor_ != nullptr) {
      this->erg_machine_type_text_sensor_->publish_state(erg_machine_type_to_str(value[0]));
    }
    return;
  }
  std::string str(reinterpret_cast<const char *>(value), len);
  // Trim trailing null bytes
  while (!str.empty() && str.back() == '\0')
    str.pop_back();
  if (handle == this->char_handle_model_ && this->model_number_text_sensor_ != nullptr) {
    this->model_number_text_sensor_->publish_state(str);
  } else if (handle == this->char_handle_serial_ && this->serial_number_text_sensor_ != nullptr) {
    this->serial_number_text_sensor_->publish_state(str);
  } else if (handle == this->char_handle_hw_rev_ && this->hardware_revision_text_sensor_ != nullptr) {
    this->hardware_revision_text_sensor_->publish_state(str);
  } else if (handle == this->char_handle_fw_rev_ && this->firmware_revision_text_sensor_ != nullptr) {
    this->firmware_revision_text_sensor_->publish_state(str);
  }
#endif
}

void Concept2PM5::handle_disconnect_() {
  this->pending_notify_regs_.clear();
  this->read_queue_.clear();
  this->read_in_flight_ = false;
  this->tx_queue_.clear();
  this->tx_in_flight_ = false;
  this->csafe_rx_buf_.clear();
  this->terminating_at_ms_ = 0;

  if (!this->connected_)
    return;
  this->connected_ = false;
  ESP_LOGI(TAG, "[%s] Disconnected from Concept2 PM5", this->parent()->address_str());

#ifdef USE_BINARY_SENSOR
  if (this->connected_binary_sensor_ != nullptr) {
    this->connected_binary_sensor_->publish_state(false);
  }
  if (this->active_binary_sensor_ != nullptr) {
    this->active_binary_sensor_->publish_state(false);
  }
#endif
  if (this->clear_on_disconnect_) {
    this->clear_live_sensors_();
  }
}

void Concept2PM5::clear_live_sensors_() {
#ifdef USE_SENSOR
  auto clr = [](sensor::Sensor *s) {
    if (s != nullptr)
      s->publish_state(NAN);
  };
  clr(this->elapsed_time_sensor_);
  clr(this->distance_sensor_);
  clr(this->drag_factor_sensor_);
  clr(this->total_work_distance_sensor_);
  clr(this->workout_duration_sensor_);
  clr(this->speed_sensor_);
  clr(this->stroke_rate_sensor_);
  clr(this->heart_rate_sensor_);
  clr(this->pace_500m_sensor_);
  clr(this->avg_pace_500m_sensor_);
  clr(this->rest_distance_sensor_);
  clr(this->rest_time_sensor_);
  clr(this->power_sensor_);
  clr(this->avg_power_sensor_);
  clr(this->split_avg_power_sensor_);
  clr(this->split_avg_pace_500m_sensor_);
  clr(this->split_avg_calories_sensor_);
  clr(this->total_calories_sensor_);
  clr(this->calories_per_hour_sensor_);
  clr(this->interval_count_sensor_);
  clr(this->stroke_count_sensor_);
  clr(this->drive_length_sensor_);
  clr(this->drive_time_sensor_);
  clr(this->recovery_time_sensor_);
  clr(this->stroke_distance_sensor_);
  clr(this->peak_drive_force_sensor_);
  clr(this->avg_drive_force_sensor_);
  clr(this->force_ratio_sensor_);
  clr(this->work_per_stroke_sensor_);
  clr(this->projected_work_time_sensor_);
  clr(this->projected_work_distance_sensor_);
#endif
#ifdef USE_TEXT_SENSOR
  if (this->workout_state_text_sensor_ != nullptr) {
    this->workout_state_text_sensor_->publish_state("Disconnected");
  }
  if (this->rowing_state_text_sensor_ != nullptr) {
    this->rowing_state_text_sensor_->publish_state("Disconnected");
  }
  if (this->stroke_state_text_sensor_ != nullptr) {
    this->stroke_state_text_sensor_->publish_state("Disconnected");
  }
  if (this->pace_formatted_text_sensor_ != nullptr) {
    this->pace_formatted_text_sensor_->publish_state("--:--.-");
  }
  if (this->avg_pace_formatted_text_sensor_ != nullptr) {
    this->avg_pace_formatted_text_sensor_->publish_state("--:--.-");
  }
#endif
}

void Concept2PM5::gattc_event_handler(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if,
                                      esp_ble_gattc_cb_param_t *param) {
  switch (event) {
    case ESP_GATTC_SEARCH_CMPL_EVT: {
      if (!this->discover_characteristics_()) {
        this->status_set_warning();
      } else {
        this->status_clear_warning();
      }
      break;
    }
    case ESP_GATTC_REG_FOR_NOTIFY_EVT: {
      auto it = this->pending_notify_regs_.find(param->reg_for_notify.handle);
      if (it == this->pending_notify_regs_.end())
        break;
      this->pending_notify_regs_.erase(it);
      if (param->reg_for_notify.status != ESP_GATT_OK) {
        ESP_LOGW(TAG, "[%s] Notify registration failed for handle 0x%04X, status=%d",
                 this->parent()->address_str(), param->reg_for_notify.handle, param->reg_for_notify.status);
      }
      if (this->pending_notify_regs_.empty() && !this->connected_) {
        this->finish_connection_setup_();
      }
      break;
    }
    case ESP_GATTC_READ_CHAR_EVT: {
      this->read_in_flight_ = false;
      if (param->read.status == ESP_GATT_OK) {
        this->handle_devinfo_read_(param->read.handle, param->read.value, param->read.value_len);
      } else {
        ESP_LOGW(TAG, "[%s] Read failed for handle 0x%04X, status=%d", this->parent()->address_str(),
                 param->read.handle, param->read.status);
      }
      this->pump_devinfo_reads_();
      break;
    }
    case ESP_GATTC_WRITE_CHAR_EVT: {
      if (param->write.handle == this->char_handle_csafe_rx_) {
        if (param->write.status != ESP_GATT_OK) {
          ESP_LOGW(TAG, "[%s] CSAFE write failed, status=%d", this->parent()->address_str(), param->write.status);
        }
        this->tx_in_flight_ = false;
        this->pump_csafe_tx_();
      }
      break;
    }
    case ESP_GATTC_NOTIFY_EVT: {
      if (param->notify.value_len == 0)
        break;
      const uint16_t h = param->notify.handle;
      if (h == this->char_handle_0080_) {
        this->handle_0080_(param->notify.value, param->notify.value_len);
      } else if (h == this->char_handle_0033_) {
        this->handle_0033_(param->notify.value, param->notify.value_len);
      } else if (h == this->char_handle_0035_) {
        this->handle_0035_(param->notify.value, param->notify.value_len);
      } else if (h == this->char_handle_0039_) {
        this->handle_0039_(param->notify.value, param->notify.value_len);
      } else if (h == this->char_handle_003A_) {
        this->handle_003A_(param->notify.value, param->notify.value_len);
      } else if (h == this->char_handle_csafe_tx_) {
        this->handle_csafe_tx_(param->notify.value, param->notify.value_len);
      }
      break;
    }
    case ESP_GATTC_DISCONNECT_EVT:
    case ESP_GATTC_CLOSE_EVT: {
      this->handle_disconnect_();
      break;
    }
    default:
      break;
  }
}

// =============================================================================
// Notification handlers
// =============================================================================

void Concept2PM5::handle_0080_(const uint8_t *data, uint16_t len) {
  if (len < 2)
    return;
  const uint8_t char_id = data[0];
  const uint8_t *payload = data + 1;
  const uint16_t plen = len - 1;
  switch (char_id) {
    case 0x31:
      this->handle_0031_(payload, plen);
      break;
    case 0x32:
      this->handle_0032_(payload, plen);
      break;
    case 0x33:
      this->handle_0033_(payload, plen);
      break;
    case 0x35:
      this->handle_0035_(payload, plen);
      break;
    case 0x36:
      this->handle_0036_(payload, plen);
      break;
    case 0x37:
      this->handle_0037_(payload, plen);
      break;
    case 0x38:
      this->handle_0038_(payload, plen);
      break;
    case 0x39:
      this->handle_0039_(payload, plen);
      break;
    case 0x3A:
      this->handle_003A_(payload, plen);
      break;
    default:
      ESP_LOGV(TAG, "[%s] Unhandled mux char 0x%02X (%u bytes)", this->parent()->address_str(), char_id, plen);
      break;
  }
}

void Concept2PM5::handle_0031_(const uint8_t *data, uint16_t len) {
  Status0031 s{};
  if (!parse_0031(data, len, s))
    return;
  this->last_workout_state_ = s.workout_state_raw;
  if (s.rowing_state_raw == 1) {
    const uint32_t now = millis();
    this->last_active_ms_ = now;
    this->last_csafe_activity_ms_ = now;
    this->terminated_this_idle_ = false;
  }
#ifdef USE_SENSOR
  if (this->elapsed_time_sensor_ != nullptr)
    this->elapsed_time_sensor_->publish_state(s.elapsed_time_s);
  if (this->distance_sensor_ != nullptr)
    this->distance_sensor_->publish_state(s.distance_m);
  if (this->drag_factor_sensor_ != nullptr)
    this->drag_factor_sensor_->publish_state(s.drag_factor);
  if (this->total_work_distance_sensor_ != nullptr)
    this->total_work_distance_sensor_->publish_state(s.total_work_distance_m);
  if (this->workout_duration_sensor_ != nullptr)
    this->workout_duration_sensor_->publish_state(s.workout_duration);
#endif
#ifdef USE_TEXT_SENSOR
  if (this->workout_type_text_sensor_ != nullptr)
    this->workout_type_text_sensor_->publish_state(workout_type_to_str(s.workout_type_raw));
  if (this->interval_type_text_sensor_ != nullptr)
    this->interval_type_text_sensor_->publish_state(interval_type_to_str(s.interval_type_raw));
  if (this->workout_state_text_sensor_ != nullptr)
    this->workout_state_text_sensor_->publish_state(workout_state_to_str(s.workout_state_raw));
  if (this->rowing_state_text_sensor_ != nullptr)
    this->rowing_state_text_sensor_->publish_state(rowing_state_to_str(s.rowing_state_raw));
  if (this->stroke_state_text_sensor_ != nullptr)
    this->stroke_state_text_sensor_->publish_state(stroke_state_to_str(s.stroke_state_raw));
#endif
#ifdef USE_BINARY_SENSOR
  if (this->active_binary_sensor_ != nullptr)
    this->active_binary_sensor_->publish_state(s.rowing_state_raw == 1);
#endif
}

void Concept2PM5::handle_0032_(const uint8_t *data, uint16_t len) {
  Status0032 s{};
  if (!parse_0032(data, len, s))
    return;
#ifdef USE_SENSOR
  if (this->speed_sensor_ != nullptr)
    this->speed_sensor_->publish_state(s.speed_m_s);
  if (this->stroke_rate_sensor_ != nullptr)
    this->stroke_rate_sensor_->publish_state(s.stroke_rate);
  if (this->heart_rate_sensor_ != nullptr)
    this->heart_rate_sensor_->publish_state(s.heart_rate >= 0 ? static_cast<float>(s.heart_rate) : NAN);
  if (this->pace_500m_sensor_ != nullptr)
    this->pace_500m_sensor_->publish_state(s.current_pace_500m);
  if (this->avg_pace_500m_sensor_ != nullptr)
    this->avg_pace_500m_sensor_->publish_state(s.avg_pace_500m);
  if (this->rest_distance_sensor_ != nullptr)
    this->rest_distance_sensor_->publish_state(s.rest_distance_m);
  if (this->rest_time_sensor_ != nullptr)
    this->rest_time_sensor_->publish_state(s.rest_time_s);
  if (s.has_avg_power && this->char_handle_0033_ == 0 && this->avg_power_sensor_ != nullptr)
    this->avg_power_sensor_->publish_state(s.avg_power_w);
#endif
#ifdef USE_TEXT_SENSOR
  if (this->pace_formatted_text_sensor_ != nullptr)
    this->pace_formatted_text_sensor_->publish_state(format_pace_500m(s.current_pace_500m));
  if (this->avg_pace_formatted_text_sensor_ != nullptr)
    this->avg_pace_formatted_text_sensor_->publish_state(format_pace_500m(s.avg_pace_500m));
  if (this->erg_machine_type_text_sensor_ != nullptr)
    this->erg_machine_type_text_sensor_->publish_state(erg_machine_type_to_str(s.erg_machine_type_raw));
#endif
}

void Concept2PM5::handle_0033_(const uint8_t *data, uint16_t len) {
  Status0033 s{};
  if (!parse_0033(data, len, s))
    return;
#ifdef USE_SENSOR
  if (this->interval_count_sensor_ != nullptr)
    this->interval_count_sensor_->publish_state(s.interval_count);
  if (s.has_avg_power && this->avg_power_sensor_ != nullptr)
    this->avg_power_sensor_->publish_state(s.avg_power_w);
  if (this->total_calories_sensor_ != nullptr)
    this->total_calories_sensor_->publish_state(s.total_calories);
  if (this->split_avg_pace_500m_sensor_ != nullptr)
    this->split_avg_pace_500m_sensor_->publish_state(s.split_avg_pace_500m);
  if (this->split_avg_power_sensor_ != nullptr)
    this->split_avg_power_sensor_->publish_state(s.split_avg_power_w);
  if (this->split_avg_calories_sensor_ != nullptr)
    this->split_avg_calories_sensor_->publish_state(s.split_avg_calories);
#endif
}

void Concept2PM5::handle_0035_(const uint8_t *data, uint16_t len) {
  Stroke0035 s{};
  if (!parse_0035(data, len, s))
    return;
#ifdef USE_SENSOR
  if (this->drive_length_sensor_ != nullptr)
    this->drive_length_sensor_->publish_state(s.drive_length_m);
  if (this->drive_time_sensor_ != nullptr)
    this->drive_time_sensor_->publish_state(s.drive_time_s);
  if (this->recovery_time_sensor_ != nullptr)
    this->recovery_time_sensor_->publish_state(s.recovery_time_s);
  if (this->stroke_distance_sensor_ != nullptr)
    this->stroke_distance_sensor_->publish_state(s.stroke_distance_m);
  if (this->peak_drive_force_sensor_ != nullptr)
    this->peak_drive_force_sensor_->publish_state(s.peak_drive_force_lbf);
  if (this->avg_drive_force_sensor_ != nullptr)
    this->avg_drive_force_sensor_->publish_state(s.avg_drive_force_lbf);
  if (this->force_ratio_sensor_ != nullptr) {
    float ratio = (s.peak_drive_force_lbf > 0.0f) ? (s.avg_drive_force_lbf / s.peak_drive_force_lbf) : NAN;
    this->force_ratio_sensor_->publish_state(ratio);
  }
  if (s.has_work_per_stroke && this->work_per_stroke_sensor_ != nullptr)
    this->work_per_stroke_sensor_->publish_state(s.work_per_stroke_j);
  if (this->stroke_count_sensor_ != nullptr)
    this->stroke_count_sensor_->publish_state(s.stroke_count);
#endif
}

void Concept2PM5::handle_0036_(const uint8_t *data, uint16_t len) {
  Stroke0036 s{};
  if (!parse_0036(data, len, s))
    return;
#ifdef USE_SENSOR
  if (this->power_sensor_ != nullptr)
    this->power_sensor_->publish_state(s.stroke_power_w);
  if (this->calories_per_hour_sensor_ != nullptr)
    this->calories_per_hour_sensor_->publish_state(s.calories_per_hr);
  if (this->projected_work_time_sensor_ != nullptr)
    this->projected_work_time_sensor_->publish_state(s.projected_work_time_s > 0 ? s.projected_work_time_s : NAN);
  if (this->projected_work_distance_sensor_ != nullptr)
    this->projected_work_distance_sensor_->publish_state(
        s.projected_work_distance_m > 0 ? s.projected_work_distance_m : NAN);
  if (s.has_work_per_stroke && this->char_handle_0035_ == 0 && this->work_per_stroke_sensor_ != nullptr)
    this->work_per_stroke_sensor_->publish_state(s.work_per_stroke_j);
#endif
}

void Concept2PM5::handle_0037_(const uint8_t *data, uint16_t len) {
  Split0037 s{};
  if (!parse_0037(data, len, s))
    return;
#ifdef USE_SENSOR
  if (this->last_split_time_sensor_ != nullptr)
    this->last_split_time_sensor_->publish_state(s.split_time_s);
  if (this->last_split_distance_sensor_ != nullptr)
    this->last_split_distance_sensor_->publish_state(s.split_distance_m);
  if (this->last_split_number_sensor_ != nullptr)
    this->last_split_number_sensor_->publish_state(s.split_number);
#endif
}

void Concept2PM5::handle_0038_(const uint8_t *data, uint16_t len) {
  Split0038 s{};
  if (!parse_0038(data, len, s))
    return;
#ifdef USE_SENSOR
  if (this->last_split_avg_stroke_rate_sensor_ != nullptr)
    this->last_split_avg_stroke_rate_sensor_->publish_state(s.avg_stroke_rate);
  if (this->last_split_work_heart_rate_sensor_ != nullptr)
    this->last_split_work_heart_rate_sensor_->publish_state(s.work_hr >= 0 ? static_cast<float>(s.work_hr) : NAN);
  if (this->last_split_rest_heart_rate_sensor_ != nullptr)
    this->last_split_rest_heart_rate_sensor_->publish_state(s.rest_hr >= 0 ? static_cast<float>(s.rest_hr) : NAN);
  if (this->last_split_avg_pace_500m_sensor_ != nullptr)
    this->last_split_avg_pace_500m_sensor_->publish_state(s.avg_pace_500m);
  if (this->last_split_calories_sensor_ != nullptr)
    this->last_split_calories_sensor_->publish_state(s.total_calories);
  if (this->last_split_avg_power_sensor_ != nullptr)
    this->last_split_avg_power_sensor_->publish_state(s.power_w);
  if (this->last_split_avg_drag_factor_sensor_ != nullptr)
    this->last_split_avg_drag_factor_sensor_->publish_state(s.avg_drag_factor);
#endif
}

void Concept2PM5::handle_0039_(const uint8_t *data, uint16_t len) {
  Summary0039 s{};
  if (!parse_0039(data, len, s))
    return;
  const uint32_t now = millis();
  this->last_csafe_activity_ms_ = now;
  if (this->odometer_poll_interval_ms_ > 0 && this->char_handle_csafe_rx_ != 0 && this->char_handle_csafe_tx_ != 0) {
    this->poll_odometer();
    this->last_odometer_poll_ms_ = now;
  }
#ifdef USE_SENSOR
  if (this->eow_elapsed_time_sensor_ != nullptr)
    this->eow_elapsed_time_sensor_->publish_state(s.elapsed_time_s);
  if (this->eow_distance_sensor_ != nullptr)
    this->eow_distance_sensor_->publish_state(s.distance_m);
  if (this->eow_avg_stroke_rate_sensor_ != nullptr)
    this->eow_avg_stroke_rate_sensor_->publish_state(s.avg_stroke_rate);
  if (this->eow_ending_heart_rate_sensor_ != nullptr)
    this->eow_ending_heart_rate_sensor_->publish_state(s.ending_hr >= 0 ? static_cast<float>(s.ending_hr) : NAN);
  if (this->eow_avg_heart_rate_sensor_ != nullptr)
    this->eow_avg_heart_rate_sensor_->publish_state(s.avg_hr >= 0 ? static_cast<float>(s.avg_hr) : NAN);
  if (this->eow_min_heart_rate_sensor_ != nullptr)
    this->eow_min_heart_rate_sensor_->publish_state(s.min_hr >= 0 ? static_cast<float>(s.min_hr) : NAN);
  if (this->eow_max_heart_rate_sensor_ != nullptr)
    this->eow_max_heart_rate_sensor_->publish_state(s.max_hr >= 0 ? static_cast<float>(s.max_hr) : NAN);
  if (this->eow_avg_drag_factor_sensor_ != nullptr)
    this->eow_avg_drag_factor_sensor_->publish_state(s.avg_drag_factor);
  if (this->eow_recovery_heart_rate_sensor_ != nullptr)
    this->eow_recovery_heart_rate_sensor_->publish_state(
        s.recovery_hr >= 0 ? static_cast<float>(s.recovery_hr) : NAN);
  if (s.has_avg_pace && this->eow_avg_pace_500m_sensor_ != nullptr)
    this->eow_avg_pace_500m_sensor_->publish_state(s.avg_pace_500m);
#endif
#ifdef USE_TEXT_SENSOR
  if (this->eow_workout_type_text_sensor_ != nullptr)
    this->eow_workout_type_text_sensor_->publish_state(workout_type_to_str(s.workout_type_raw));
  if (s.has_avg_pace && this->eow_avg_pace_formatted_text_sensor_ != nullptr)
    this->eow_avg_pace_formatted_text_sensor_->publish_state(format_pace_500m(s.avg_pace_500m));
#endif
}

void Concept2PM5::handle_003A_(const uint8_t *data, uint16_t len) {
  Summary003A s{};
  if (!parse_003A(data, len, s))
    return;
#ifdef USE_SENSOR
  if (this->eow_split_count_sensor_ != nullptr)
    this->eow_split_count_sensor_->publish_state(s.split_count);
  if (this->eow_total_calories_sensor_ != nullptr)
    this->eow_total_calories_sensor_->publish_state(s.total_calories);
  if (this->eow_avg_power_sensor_ != nullptr)
    this->eow_avg_power_sensor_->publish_state(s.avg_power_w);
  if (this->eow_avg_calories_per_hour_sensor_ != nullptr)
    this->eow_avg_calories_per_hour_sensor_->publish_state(s.avg_calories_hr);
#endif
}

// =============================================================================
// CSAFE RX/TX
// =============================================================================

void Concept2PM5::handle_csafe_tx_(const uint8_t *data, uint16_t len) {
  for (uint16_t i = 0; i < len; i++) {
    uint8_t byte = data[i];
    if (byte == CSAFE_STD_START) {
      this->csafe_rx_buf_.clear();
      this->csafe_rx_buf_.push_back(byte);
      continue;
    }
    if (this->csafe_rx_buf_.empty())
      continue;
    if (this->csafe_rx_buf_.size() >= MAX_CSAFE_RX_BUF) {
      this->csafe_rx_buf_.clear();
      continue;
    }
    this->csafe_rx_buf_.push_back(byte);
    if (byte == CSAFE_STOP) {
      std::vector<uint8_t> contents;
      if (csafe_parse_frame(this->csafe_rx_buf_.data(), this->csafe_rx_buf_.size(), contents)) {
        uint8_t status = 0;
        std::vector<CsafeResponseItem> items;
        if (csafe_extract_responses(contents, status, items)) {
          for (const auto &item : items) {
            if (item.wrapper == CSAFE_WRAPPER_GETPMDATA && item.cmd == CSAFE_PM_GET_BATTERYLEVELPERCENT) {
              uint8_t pct = 0;
              if (csafe_parse_battery(item.data, pct)) {
#ifdef USE_SENSOR
                if (this->battery_level_sensor_ != nullptr)
                  this->battery_level_sensor_->publish_state(pct);
#endif
              }
            } else if (item.wrapper == 0 && item.cmd == CSAFE_CMD_GET_ODOMETER) {
              double meters = 0.0;
              if (csafe_parse_odometer_meters(item.data, meters)) {
#ifdef USE_SENSOR
                if (this->odometer_sensor_ != nullptr)
                  this->odometer_sensor_->publish_state(static_cast<float>(meters));
#endif
              }
            } else if (item.wrapper == CSAFE_WRAPPER_GETPMDATA && item.cmd == CSAFE_PM_GET_EXTENDED_HRBELT_INFO) {
              uint8_t mfg = 0, dtype = 0;
              uint32_t belt_id = 0;
              if (csafe_parse_hrbelt(item.data, mfg, dtype, belt_id)) {
#ifdef USE_SENSOR
                if (this->hrm_manufacturer_id_sensor_ != nullptr)
                  this->hrm_manufacturer_id_sensor_->publish_state(belt_id > 0 ? static_cast<float>(mfg) : NAN);
                if (this->hrm_belt_id_sensor_ != nullptr)
                  this->hrm_belt_id_sensor_->publish_state(belt_id > 0 ? static_cast<float>(belt_id) : NAN);
#endif
#ifdef USE_TEXT_SENSOR
                if (this->hrm_device_type_text_sensor_ != nullptr) {
                  this->hrm_device_type_text_sensor_->publish_state(belt_id > 0 ? hrm_device_type_to_str(dtype)
                                                                                : "None");
                }
#endif
              }
            }
          }
        }
      }
      this->csafe_rx_buf_.clear();
    }
  }
}

void Concept2PM5::queue_csafe_frame_(const std::vector<uint8_t> &frame) {
  if (!this->connected_ || this->char_handle_csafe_rx_ == 0) {
    ESP_LOGD(TAG, "[%s] Cannot send CSAFE frame: not connected or control service missing",
             this->parent()->address_str());
    return;
  }
  for (size_t off = 0; off < frame.size(); off += MAX_BLE_WRITE_CHUNK) {
    size_t n = std::min(MAX_BLE_WRITE_CHUNK, frame.size() - off);
    this->tx_queue_.emplace_back(frame.begin() + static_cast<std::ptrdiff_t>(off),
                                 frame.begin() + static_cast<std::ptrdiff_t>(off + n));
  }
  this->pump_csafe_tx_();
}

void Concept2PM5::pump_csafe_tx_() {
  if (!this->connected_ || this->tx_in_flight_ || this->tx_queue_.empty() || this->char_handle_csafe_rx_ == 0)
    return;
  auto chunk = std::move(this->tx_queue_.front());
  this->tx_queue_.pop_front();
  esp_err_t err = esp_ble_gattc_write_char(this->parent()->get_gattc_if(), this->parent()->get_conn_id(),
                                           this->char_handle_csafe_rx_, static_cast<uint16_t>(chunk.size()),
                                           chunk.data(), ESP_GATT_WRITE_TYPE_RSP, ESP_GATT_AUTH_REQ_NONE);
  if (err == ESP_OK) {
    this->tx_in_flight_ = true;
    this->tx_started_ms_ = millis();
  } else {
    ESP_LOGW(TAG, "[%s] esp_ble_gattc_write_char failed, err=%d", this->parent()->address_str(), err);
  }
}

// =============================================================================
// Public CSAFE commands
// =============================================================================

void Concept2PM5::terminate_workout() {
  ESP_LOGI(TAG, "[%s] Sending CSAFE terminate workout", this->parent()->address_str());
  this->queue_csafe_frame_(csafe_cmd_terminate_workout());
}

void Concept2PM5::sync_time(bool force) {
#ifdef USE_TIME
  if (this->time_id_ == nullptr)
    return;
  const uint32_t now_ms = millis();
  if (!force && this->last_time_sync_ms_ != 0 && (now_ms - this->last_time_sync_ms_) < TIME_SYNC_RATE_LIMIT_MS) {
    this->time_synced_this_conn_ = true;
    return;
  }
  auto now = this->time_id_->now();
  if (!now.is_valid())
    return;
  if (now.second >= 30) {
    now = ESPTime::from_epoch_local(now.timestamp + 60);
    if (!now.is_valid())
      return;
  }
  ESP_LOGI(TAG, "[%s] Syncing PM5 clock to %04u-%02u-%02u %02u:%02u", this->parent()->address_str(), now.year,
           now.month, now.day_of_month, now.hour, now.minute);
  this->queue_csafe_frame_(csafe_cmd_set_datetime(now.year, now.month, now.day_of_month, now.hour, now.minute));
  this->last_time_sync_ms_ = now_ms;
  this->time_synced_this_conn_ = true;
#else
  (void) force;
#endif
}

void Concept2PM5::start_just_row(bool splits) {
  ESP_LOGI(TAG, "[%s] Programming Just Row workout", this->parent()->address_str());
  this->queue_csafe_frame_(csafe_cmd_just_row(splits));
}

void Concept2PM5::start_fixed_distance(uint32_t meters, uint32_t split_meters) {
  ESP_LOGI(TAG, "[%s] Programming fixed distance workout: %" PRIu32 " m (split %" PRIu32 " m)",
           this->parent()->address_str(), meters, split_meters);
  this->queue_csafe_frame_(csafe_cmd_fixed_distance(meters, split_meters));
}

void Concept2PM5::start_fixed_time(uint32_t seconds, uint32_t split_seconds) {
  ESP_LOGI(TAG, "[%s] Programming fixed time workout: %" PRIu32 " s (split %" PRIu32 " s)",
           this->parent()->address_str(), seconds, split_seconds);
  this->queue_csafe_frame_(csafe_cmd_fixed_time(seconds, split_seconds));
}

void Concept2PM5::set_hrbelt_info(uint8_t mfg_id, uint8_t dev_type, uint32_t belt_id, uint8_t user_num) {
  ESP_LOGI(TAG, "[%s] Setting HRM belt info: mfg=%u type=%u id=%" PRIu32, this->parent()->address_str(), mfg_id,
           dev_type, belt_id);
  this->queue_csafe_frame_(csafe_cmd_set_hrbelt_info(mfg_id, dev_type, belt_id, user_num));
}

void Concept2PM5::poll_battery() { this->queue_csafe_frame_(csafe_cmd_get_battery()); }
void Concept2PM5::poll_odometer() { this->queue_csafe_frame_(csafe_cmd_get_odometer()); }
void Concept2PM5::poll_hrbelt_info() { this->queue_csafe_frame_(csafe_cmd_get_hrbelt_info(0)); }

}  // namespace esphome::concept2_pm5

#endif  // USE_ESP32

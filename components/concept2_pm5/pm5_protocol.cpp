#include "pm5_protocol.h"

#include <cmath>
#include <cstdio>

namespace esphome::concept2_pm5 {

namespace {

inline int16_t normalize_hr(uint8_t raw) {
  return (raw == 0 || raw == 255) ? -1 : static_cast<int16_t>(raw);
}

inline bool is_pm_wrapper(uint8_t cmd) {
  return cmd == CSAFE_WRAPPER_SETPMCFG || cmd == CSAFE_WRAPPER_SETPMDATA || cmd == CSAFE_WRAPPER_GETPMCFG ||
         cmd == CSAFE_WRAPPER_GETPMDATA;
}

std::vector<uint8_t> wrap_pm_cmd(uint8_t wrapper, const std::vector<uint8_t> &inner) {
  std::vector<uint8_t> contents;
  contents.reserve(inner.size() + 2);
  contents.push_back(wrapper);
  contents.push_back(static_cast<uint8_t>(inner.size()));
  contents.insert(contents.end(), inner.begin(), inner.end());
  return csafe_build_frame(contents);
}

}  // namespace

// =============================================================================
// BLE payload parsers
// =============================================================================

bool parse_0031(const uint8_t *b, size_t len, Status0031 &out) {
  if (b == nullptr || len < 19)
    return false;
  out.elapsed_time_s = u24_le(b, 0) / 100.0f;
  out.distance_m = u24_le(b, 3) / 10.0f;
  out.workout_type_raw = b[6];
  out.interval_type_raw = b[7];
  out.workout_state_raw = b[8];
  out.rowing_state_raw = b[9];
  out.stroke_state_raw = b[10];
  out.total_work_distance_m = u24_le(b, 11);
  uint32_t raw_duration = u24_le(b, 14);
  out.workout_duration_type_raw = b[17];
  out.workout_duration = (out.workout_duration_type_raw == 0) ? (raw_duration / 100.0f) : static_cast<float>(raw_duration);
  out.drag_factor = b[18];
  return true;
}

bool parse_0032(const uint8_t *b, size_t len, Status0032 &out) {
  if (b == nullptr || len < 17)
    return false;
  out.elapsed_time_s = u24_le(b, 0) / 100.0f;
  out.speed_m_s = u16_le(b, 3) / 1000.0f;
  out.stroke_rate = b[5];
  out.heart_rate = normalize_hr(b[6]);
  out.current_pace_500m = u16_le(b, 7) / 100.0f;
  out.avg_pace_500m = u16_le(b, 9) / 100.0f;
  out.rest_distance_m = u16_le(b, 11);
  out.rest_time_s = u24_le(b, 13) / 100.0f;
  if (len >= 19) {
    // Multiplexed 0x0080 layout: avg_power moved from 0x0033 into bytes 16..17
    out.has_avg_power = true;
    out.avg_power_w = u16_le(b, 16);
    out.erg_machine_type_raw = b[18];
  } else {
    // Direct 0x0032 layout (17 bytes)
    out.has_avg_power = false;
    out.avg_power_w = 0;
    out.erg_machine_type_raw = b[16];
  }
  return true;
}

bool parse_0033(const uint8_t *b, size_t len, Status0033 &out) {
  if (b == nullptr || len < 18)
    return false;
  out.elapsed_time_s = u24_le(b, 0) / 100.0f;
  out.interval_count = b[3];
  if (len >= 20) {
    // Direct 0x0033 layout (20 bytes)
    out.has_avg_power = true;
    out.avg_power_w = u16_le(b, 4);
    out.total_calories = u16_le(b, 6);
    out.split_avg_pace_500m = u16_le(b, 8) / 100.0f;
    out.split_avg_power_w = u16_le(b, 10);
    out.split_avg_calories = u16_le(b, 12);
    out.last_split_time_s = u24_le(b, 14) / 10.0f;
    out.last_split_distance_m = u24_le(b, 17);
  } else {
    // Multiplexed 0x0080 layout (18 bytes)
    out.has_avg_power = false;
    out.avg_power_w = 0;
    out.total_calories = u16_le(b, 4);
    out.split_avg_pace_500m = u16_le(b, 6) / 100.0f;
    out.split_avg_power_w = u16_le(b, 8);
    out.split_avg_calories = u16_le(b, 10);
    out.last_split_time_s = u24_le(b, 12) / 10.0f;
    out.last_split_distance_m = u24_le(b, 15);
  }
  return true;
}

bool parse_0035(const uint8_t *b, size_t len, Stroke0035 &out) {
  if (b == nullptr || len < 18)
    return false;
  out.elapsed_time_s = u24_le(b, 0) / 100.0f;
  out.distance_m = u24_le(b, 3) / 10.0f;
  out.drive_length_m = b[6] / 100.0f;
  out.drive_time_s = b[7] / 100.0f;
  out.recovery_time_s = u16_le(b, 8) / 100.0f;
  out.stroke_distance_m = u16_le(b, 10) / 100.0f;
  out.peak_drive_force_lbf = u16_le(b, 12) / 10.0f;
  out.avg_drive_force_lbf = u16_le(b, 14) / 10.0f;
  if (len >= 20) {
    // Direct 0x0035 layout (20 bytes)
    out.has_work_per_stroke = true;
    out.work_per_stroke_j = u16_le(b, 16) / 10.0f;
    out.stroke_count = u16_le(b, 18);
  } else {
    // Multiplexed 0x0080 layout (18 bytes)
    out.has_work_per_stroke = false;
    out.work_per_stroke_j = 0.0f;
    out.stroke_count = u16_le(b, 16);
  }
  return true;
}

bool parse_0036(const uint8_t *b, size_t len, Stroke0036 &out) {
  if (b == nullptr || len < 15)
    return false;
  out.elapsed_time_s = u24_le(b, 0) / 100.0f;
  out.stroke_power_w = u16_le(b, 3);
  out.calories_per_hr = u16_le(b, 5);
  out.stroke_count = u16_le(b, 7);
  out.projected_work_time_s = u24_le(b, 9);
  out.projected_work_distance_m = u24_le(b, 12);
  if (len >= 17) {
    // Multiplexed 0x0080 layout (17 bytes): work_per_stroke moved from 0x0035 into bytes 15..16
    out.has_work_per_stroke = true;
    out.work_per_stroke_j = u16_le(b, 15) / 10.0f;
  } else {
    // Direct 0x0036 layout (15 bytes)
    out.has_work_per_stroke = false;
    out.work_per_stroke_j = 0.0f;
  }
  return true;
}

bool parse_0037(const uint8_t *b, size_t len, Split0037 &out) {
  if (b == nullptr || len < 18)
    return false;
  out.elapsed_time_s = u24_le(b, 0) / 100.0f;
  out.distance_m = u24_le(b, 3) / 10.0f;
  out.split_time_s = u24_le(b, 6) / 10.0f;
  out.split_distance_m = u24_le(b, 9);
  out.rest_time_s = u16_le(b, 12);
  out.rest_distance_m = u16_le(b, 14);
  out.split_type_raw = b[16];
  out.split_number = b[17];
  return true;
}

bool parse_0038(const uint8_t *b, size_t len, Split0038 &out) {
  if (b == nullptr || len < 19)
    return false;
  out.elapsed_time_s = u24_le(b, 0) / 100.0f;
  out.avg_stroke_rate = b[3];
  out.work_hr = normalize_hr(b[4]);
  out.rest_hr = normalize_hr(b[5]);
  out.avg_pace_500m = u16_le(b, 6) / 10.0f;
  out.total_calories = u16_le(b, 8);
  out.avg_calories_hr = u16_le(b, 10);
  out.speed_m_s = u16_le(b, 12) / 1000.0f;
  out.power_w = u16_le(b, 14);
  out.avg_drag_factor = b[16];
  out.split_number = b[17];
  out.erg_machine_type_raw = b[18];
  return true;
}

bool parse_0039(const uint8_t *b, size_t len, Summary0039 &out) {
  if (b == nullptr || len < 18)
    return false;
  out.elapsed_time_s = u24_le(b, 4) / 100.0f;
  out.distance_m = u24_le(b, 7) / 10.0f;
  out.avg_stroke_rate = b[10];
  out.ending_hr = normalize_hr(b[11]);
  out.avg_hr = normalize_hr(b[12]);
  out.min_hr = normalize_hr(b[13]);
  out.max_hr = normalize_hr(b[14]);
  out.avg_drag_factor = b[15];
  out.recovery_hr = normalize_hr(b[16]);
  out.workout_type_raw = b[17];
  if (len >= 20) {
    out.has_avg_pace = true;
    out.avg_pace_500m = u16_le(b, 18) / 10.0f;
  } else {
    out.has_avg_pace = false;
    out.avg_pace_500m = 0.0f;
  }
  return true;
}

bool parse_003A(const uint8_t *b, size_t len, Summary003A &out) {
  if (b == nullptr || len < 18)
    return false;
  if (len >= 19) {
    // Direct 0x003A layout (19 bytes)
    out.has_split_type = true;
    out.split_type_raw = b[4];
    out.split_size = u16_le(b, 5);
    out.split_count = b[7];
    out.total_calories = u16_le(b, 8);
    out.avg_power_w = u16_le(b, 10);
    out.total_rest_distance_m = u24_le(b, 12);
    out.interval_rest_time_s = u16_le(b, 15);
    out.avg_calories_hr = u16_le(b, 17);
  } else {
    // Multiplexed 0x0080 layout (18 bytes)
    out.has_split_type = false;
    out.split_type_raw = 0;
    out.split_size = u16_le(b, 4);
    out.split_count = b[6];
    out.total_calories = u16_le(b, 7);
    out.avg_power_w = u16_le(b, 9);
    out.total_rest_distance_m = u24_le(b, 11);
    out.interval_rest_time_s = u16_le(b, 14);
    out.avg_calories_hr = u16_le(b, 16);
  }
  return true;
}

// =============================================================================
// Enum lookups & formatters
// =============================================================================

const char *workout_type_to_str(uint8_t v) {
  switch (v) {
    case 0:
      return "JustRow (no splits)";
    case 1:
      return "JustRow (splits)";
    case 2:
      return "Fixed distance (no splits)";
    case 3:
      return "Fixed distance (splits)";
    case 4:
      return "Fixed time (no splits)";
    case 5:
      return "Fixed time (splits)";
    case 6:
      return "Fixed time interval";
    case 7:
      return "Fixed distance interval";
    case 8:
      return "Variable interval";
    case 9:
      return "Variable interval (undefined rest)";
    case 10:
      return "Fixed calorie (splits)";
    case 11:
      return "Fixed watt-minute (splits)";
    case 12:
      return "Fixed calorie interval";
    default:
      return "Unknown";
  }
}

const char *interval_type_to_str(uint8_t v) {
  switch (v) {
    case 0:
      return "Time";
    case 1:
      return "Distance";
    case 2:
      return "Rest";
    case 3:
      return "Time + undefined rest";
    case 4:
      return "Distance + undefined rest";
    case 5:
      return "Undefined rest";
    case 6:
      return "Calorie";
    case 7:
      return "Calorie + undefined rest";
    case 8:
      return "Watt-minute";
    case 9:
      return "Watt-minute + undefined rest";
    case 255:
      return "None";
    default:
      return "Unknown";
  }
}

const char *workout_state_to_str(uint8_t v) {
  switch (v) {
    case 0:
      return "Wait to begin";
    case 1:
      return "Workout row";
    case 2:
      return "Countdown pause";
    case 3:
      return "Interval rest";
    case 4:
      return "Interval work (time)";
    case 5:
      return "Interval work (distance)";
    case 6:
      return "Interval rest -> work (time)";
    case 7:
      return "Interval rest -> work (distance)";
    case 8:
      return "Interval work (time) -> rest";
    case 9:
      return "Interval work (distance) -> rest";
    case 10:
      return "Workout end";
    case 11:
      return "Terminate";
    case 12:
      return "Logged";
    case 13:
      return "Rearm";
    default:
      return "Unknown";
  }
}

const char *rowing_state_to_str(uint8_t v) {
  switch (v) {
    case 0:
      return "Inactive";
    case 1:
      return "Active";
    default:
      return "Unknown";
  }
}

const char *stroke_state_to_str(uint8_t v) {
  switch (v) {
    case 0:
      return "Waiting for flywheel to reach min speed";
    case 1:
      return "Waiting for flywheel to accelerate";
    case 2:
      return "Driving";
    case 3:
      return "Dwelling after drive";
    case 4:
      return "Recovery";
    default:
      return "Unknown";
  }
}

const char *workout_duration_type_to_str(uint8_t v) {
  switch (v) {
    case 0:
      return "Time";
    case 64:
      return "Calories";
    case 128:
      return "Distance";
    case 192:
      return "Watt-minute";
    default:
      return "Unknown";
  }
}

const char *erg_machine_type_to_str(uint8_t v) {
  switch (v) {
    case 0:
      return "Model D (static)";
    case 1:
      return "Model C (static)";
    case 2:
      return "Model A (static)";
    case 3:
      return "Model B (static)";
    case 5:
      return "Model E (static)";
    case 7:
      return "Rower simulator";
    case 8:
      return "Dynamic (static)";
    case 16:
      return "Model A (slides)";
    case 17:
      return "Model B (slides)";
    case 18:
      return "Model C (slides)";
    case 19:
      return "Model D (slides)";
    case 20:
      return "Model E (slides)";
    case 32:
      return "Dynamic (linked)";
    case 64:
      return "Dynamometer (static)";
    case 128:
      return "SkiErg (static)";
    case 143:
      return "Ski simulator (static)";
    case 192:
      return "BikeErg (no arms)";
    case 193:
      return "BikeErg (arms)";
    case 194:
      return "BikeErg";
    case 207:
      return "Bike simulator";
    case 224:
      return "MultiErg row";
    case 225:
      return "MultiErg ski";
    case 226:
      return "MultiErg bike";
    default:
      return "Unknown";
  }
}

const char *hrm_device_type_to_str(uint8_t v) {
  switch (v) {
    case 0:
      return "Bluetooth";
    case 1:
      return "ANT+";
    default:
      return "Unknown";
  }
}

std::string format_pace_500m(float pace_s) {
  if (std::isnan(pace_s) || pace_s <= 0.0f || pace_s > 3600.0f) {
    return "--:--.-";
  }
  const int total_tenths = static_cast<int>(std::lround(pace_s * 10.0f));
  if (total_tenths <= 0) {
    return "--:--.-";
  }
  const int minutes = total_tenths / 600;
  const int rem_tenths = total_tenths % 600;
  const int seconds = rem_tenths / 10;
  const int tenths = rem_tenths % 10;
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%d:%02d.%d", minutes, seconds, tenths);
  return std::string(buf);
}

// =============================================================================
// CSAFE framing & codec
// =============================================================================

uint8_t csafe_xor_checksum(const uint8_t *data, size_t len) {
  uint8_t c = 0;
  for (size_t i = 0; i < len; i++) {
    c ^= data[i];
  }
  return c;
}

std::vector<uint8_t> csafe_build_frame(const std::vector<uint8_t> &contents) {
  std::vector<uint8_t> frame;
  frame.reserve(contents.size() * 2 + 4);
  frame.push_back(CSAFE_STD_START);

  auto push_stuffed = [&frame](uint8_t byte) {
    if (byte >= CSAFE_EXT_START && byte <= CSAFE_STUFF) {
      frame.push_back(CSAFE_STUFF);
      frame.push_back(static_cast<uint8_t>(byte & 0x03));
    } else {
      frame.push_back(byte);
    }
  };

  for (uint8_t b : contents) {
    push_stuffed(b);
  }
  push_stuffed(csafe_xor_checksum(contents.data(), contents.size()));
  frame.push_back(CSAFE_STOP);
  return frame;
}

bool csafe_parse_frame(const uint8_t *raw, size_t len, std::vector<uint8_t> &contents_out) {
  if (raw == nullptr || len < 4)
    return false;
  if (raw[0] != CSAFE_STD_START || raw[len - 1] != CSAFE_STOP)
    return false;

  std::vector<uint8_t> unstuffed;
  unstuffed.reserve(len - 2);
  for (size_t i = 1; i + 1 < len; i++) {
    uint8_t b = raw[i];
    if (b != CSAFE_STUFF) {
      unstuffed.push_back(b);
      continue;
    }
    if (i + 2 >= len) {
      return false;  // truncated escape sequence
    }
    uint8_t sel = raw[++i];
    if (sel > 0x03) {
      return false;  // invalid selector
    }
    unstuffed.push_back(static_cast<uint8_t>(CSAFE_EXT_START + sel));
  }

  if (unstuffed.size() < 2)
    return false;

  uint8_t expected = unstuffed.back();
  unstuffed.pop_back();
  if (csafe_xor_checksum(unstuffed.data(), unstuffed.size()) != expected) {
    return false;
  }

  contents_out = std::move(unstuffed);
  return true;
}

bool csafe_extract_responses(const std::vector<uint8_t> &contents, uint8_t &status_out,
                             std::vector<CsafeResponseItem> &items_out) {
  items_out.clear();
  if (contents.empty())
    return false;
  status_out = contents[0];

  size_t i = 1;
  while (i < contents.size()) {
    uint8_t cmd = contents[i++];
    if (is_pm_wrapper(cmd)) {
      if (i >= contents.size())
        break;
      uint8_t wlen = contents[i++];
      if (i + wlen > contents.size())
        return false;
      size_t end = i + wlen;
      while (i < end) {
        uint8_t sub_cmd = contents[i++];
        CsafeResponseItem item;
        item.wrapper = cmd;
        item.cmd = sub_cmd;
        if (i < end) {
          uint8_t sub_len = contents[i++];
          if (i + sub_len <= end) {
            item.data.assign(contents.begin() + static_cast<std::ptrdiff_t>(i),
                             contents.begin() + static_cast<std::ptrdiff_t>(i + sub_len));
            i += sub_len;
          } else {
            return false;
          }
        }
        items_out.push_back(std::move(item));
      }
    } else {
      CsafeResponseItem item;
      item.wrapper = 0;
      item.cmd = cmd;
      if (i < contents.size()) {
        uint8_t data_len = contents[i++];
        if (i + data_len <= contents.size()) {
          item.data.assign(contents.begin() + static_cast<std::ptrdiff_t>(i),
                           contents.begin() + static_cast<std::ptrdiff_t>(i + data_len));
          i += data_len;
        } else {
          // Treat as zero-length response if remaining bytes don't match length
          i--;
        }
      }
      items_out.push_back(std::move(item));
    }
  }
  return true;
}

// =============================================================================
// CSAFE command builders
// =============================================================================

std::vector<uint8_t> csafe_cmd_get_battery() {
  return wrap_pm_cmd(CSAFE_WRAPPER_GETPMDATA, {CSAFE_PM_GET_BATTERYLEVELPERCENT});
}

std::vector<uint8_t> csafe_cmd_get_odometer() {
  return csafe_build_frame({CSAFE_CMD_GET_ODOMETER});
}

std::vector<uint8_t> csafe_cmd_get_hrbelt_info(uint8_t user_num) {
  return wrap_pm_cmd(CSAFE_WRAPPER_GETPMDATA, {CSAFE_PM_GET_EXTENDED_HRBELT_INFO, 0x01, user_num});
}

std::vector<uint8_t> csafe_cmd_set_hrbelt_info(uint8_t mfg_id, uint8_t dev_type, uint32_t belt_id,
                                               uint8_t user_num) {
  std::vector<uint8_t> inner = {CSAFE_PM_SET_EXTENDED_HRBELT_INFO, 0x07, user_num, mfg_id, dev_type};
  append_u32_le(inner, belt_id);
  return wrap_pm_cmd(CSAFE_WRAPPER_SETPMDATA, inner);
}

std::vector<uint8_t> csafe_cmd_set_datetime(uint16_t year, uint8_t month, uint8_t day, uint8_t hour24,
                                            uint8_t minute) {
  const uint8_t xm = (hour24 >= 12) ? 1 : 0;
  uint8_t hh12 = hour24 % 12;
  if (hh12 == 0)
    hh12 = 12;
  const uint8_t y1 = static_cast<uint8_t>((year >> 8) & 0xFF);
  const uint8_t y2 = static_cast<uint8_t>(year & 0xFF);
  return wrap_pm_cmd(CSAFE_WRAPPER_SETPMCFG, {CSAFE_PM_SET_DATETIME, 0x07, hh12, minute, xm, month, day, y1, y2});
}

std::vector<uint8_t> csafe_cmd_terminate_workout() {
  return wrap_pm_cmd(CSAFE_WRAPPER_SETPMCFG, {CSAFE_PM_SET_SCREENSTATE, 0x02, 0x01, 0x02});
}

std::vector<uint8_t> csafe_cmd_just_row(bool splits) {
  const uint8_t wtype = splits ? 1 : 0;
  return wrap_pm_cmd(CSAFE_WRAPPER_SETPMCFG, {
                                                 CSAFE_PM_SET_WORKOUTTYPE,
                                                 0x01,
                                                 wtype,
                                                 CSAFE_PM_CONFIGURE_WORKOUT,
                                                 0x01,
                                                 0x01,
                                                 CSAFE_PM_SET_SCREENSTATE,
                                                 0x02,
                                                 0x01,
                                                 0x01,
                                             });
}

std::vector<uint8_t> csafe_cmd_fixed_distance(uint32_t meters, uint32_t split_meters) {
  std::vector<uint8_t> inner;
  const uint8_t wtype = (split_meters > 0) ? 3 : 2;
  inner.insert(inner.end(), {CSAFE_PM_SET_WORKOUTTYPE, 0x01, wtype});
  inner.insert(inner.end(), {CSAFE_PM_SET_WORKOUTDURATION, 0x05, 0x80});
  append_u32_be(inner, meters);
  if (split_meters > 0) {
    inner.insert(inner.end(), {CSAFE_PM_SET_SPLITDURATION, 0x05, 0x80});
    append_u32_be(inner, split_meters);
  }
  inner.insert(inner.end(), {CSAFE_PM_CONFIGURE_WORKOUT, 0x01, 0x01});
  inner.insert(inner.end(), {CSAFE_PM_SET_SCREENSTATE, 0x02, 0x01, 0x01});
  return wrap_pm_cmd(CSAFE_WRAPPER_SETPMCFG, inner);
}

std::vector<uint8_t> csafe_cmd_fixed_time(uint32_t seconds, uint32_t split_seconds) {
  std::vector<uint8_t> inner;
  const uint8_t wtype = (split_seconds > 0) ? 5 : 4;
  inner.insert(inner.end(), {CSAFE_PM_SET_WORKOUTTYPE, 0x01, wtype});
  inner.insert(inner.end(), {CSAFE_PM_SET_WORKOUTDURATION, 0x05, 0x00});
  append_u32_be(inner, seconds * 100U);
  if (split_seconds > 0) {
    inner.insert(inner.end(), {CSAFE_PM_SET_SPLITDURATION, 0x05, 0x00});
    append_u32_be(inner, split_seconds * 100U);
  }
  inner.insert(inner.end(), {CSAFE_PM_CONFIGURE_WORKOUT, 0x01, 0x01});
  inner.insert(inner.end(), {CSAFE_PM_SET_SCREENSTATE, 0x02, 0x01, 0x01});
  return wrap_pm_cmd(CSAFE_WRAPPER_SETPMCFG, inner);
}

// =============================================================================
// CSAFE response decoders
// =============================================================================

bool csafe_parse_battery(const std::vector<uint8_t> &data, uint8_t &pct_out) {
  if (data.empty() || data[0] > 100)
    return false;
  pct_out = data[0];
  return true;
}

bool csafe_parse_odometer_meters(const std::vector<uint8_t> &data, double &meters_out) {
  if (data.size() < 5)
    return false;
  const uint32_t raw = u32_le(data.data(), 0);
  const uint8_t unit = data[4];
  switch (unit) {
    case 0x21:  // km
      meters_out = static_cast<double>(raw) * 1000.0;
      break;
    case 0x22:  // 0.1 km
      meters_out = static_cast<double>(raw) * 100.0;
      break;
    case 0x23:  // 0.01 km
      meters_out = static_cast<double>(raw) * 10.0;
      break;
    case 0x24:  // meters
      meters_out = static_cast<double>(raw);
      break;
    case 0x25:  // 0.1 meters
      meters_out = static_cast<double>(raw) / 10.0;
      break;
    default:
      meters_out = static_cast<double>(raw);
      break;
  }
  return true;
}

bool csafe_parse_hrbelt(const std::vector<uint8_t> &data, uint8_t &mfg_out, uint8_t &dev_type_out,
                        uint32_t &belt_id_out) {
  if (data.size() < 7)
    return false;
  mfg_out = data[1];
  dev_type_out = data[2];
  belt_id_out = u32_le(data.data(), 3);
  return true;
}

}  // namespace esphome::concept2_pm5

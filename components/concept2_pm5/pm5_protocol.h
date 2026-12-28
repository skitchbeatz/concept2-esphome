#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace esphome::concept2_pm5 {

// =============================================================================
// Byte helpers
// =============================================================================

inline uint16_t u16_le(const uint8_t *b, size_t off) {
  return static_cast<uint16_t>(b[off] | (static_cast<uint16_t>(b[off + 1]) << 8));
}

inline uint32_t u24_le(const uint8_t *b, size_t off) {
  return static_cast<uint32_t>(b[off]) | (static_cast<uint32_t>(b[off + 1]) << 8) |
         (static_cast<uint32_t>(b[off + 2]) << 16);
}

inline uint32_t u32_le(const uint8_t *b, size_t off) {
  return static_cast<uint32_t>(b[off]) | (static_cast<uint32_t>(b[off + 1]) << 8) |
         (static_cast<uint32_t>(b[off + 2]) << 16) | (static_cast<uint32_t>(b[off + 3]) << 24);
}

inline void append_u32_be(std::vector<uint8_t> &out, uint32_t v) {
  out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
  out.push_back(static_cast<uint8_t>(v & 0xFF));
}

inline void append_u32_le(std::vector<uint8_t> &out, uint32_t v) {
  out.push_back(static_cast<uint8_t>(v & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

// =============================================================================
// Parsed BLE characteristic structs (0x0031 - 0x003A)
// =============================================================================

struct Status0031 {
  float elapsed_time_s{0.0f};
  float distance_m{0.0f};
  uint8_t workout_type_raw{0};
  uint8_t interval_type_raw{0};
  uint8_t workout_state_raw{0};
  uint8_t rowing_state_raw{0};
  uint8_t stroke_state_raw{0};
  uint32_t total_work_distance_m{0};
  float workout_duration{0.0f};
  uint8_t workout_duration_type_raw{0};
  uint8_t drag_factor{0};
};

struct Status0032 {
  float elapsed_time_s{0.0f};
  float speed_m_s{0.0f};
  uint8_t stroke_rate{0};
  int16_t heart_rate{-1};  // -1 when 0 or 255 (invalid/absent)
  float current_pace_500m{0.0f};
  float avg_pace_500m{0.0f};
  uint16_t rest_distance_m{0};
  float rest_time_s{0.0f};
  bool has_avg_power{false};
  uint16_t avg_power_w{0};
  uint8_t erg_machine_type_raw{0};
};

struct Status0033 {
  float elapsed_time_s{0.0f};
  uint8_t interval_count{0};
  bool has_avg_power{false};
  uint16_t avg_power_w{0};
  uint16_t total_calories{0};
  float split_avg_pace_500m{0.0f};
  uint16_t split_avg_power_w{0};
  uint16_t split_avg_calories{0};
  float last_split_time_s{0.0f};
  uint32_t last_split_distance_m{0};
};

struct Stroke0035 {
  float elapsed_time_s{0.0f};
  float distance_m{0.0f};
  float drive_length_m{0.0f};
  float drive_time_s{0.0f};
  float recovery_time_s{0.0f};
  float stroke_distance_m{0.0f};
  float peak_drive_force_lbf{0.0f};
  float avg_drive_force_lbf{0.0f};
  bool has_work_per_stroke{false};
  float work_per_stroke_j{0.0f};
  uint16_t stroke_count{0};
};

struct Stroke0036 {
  float elapsed_time_s{0.0f};
  uint16_t stroke_power_w{0};
  uint16_t calories_per_hr{0};
  uint16_t stroke_count{0};
  uint32_t projected_work_time_s{0};
  uint32_t projected_work_distance_m{0};
  bool has_work_per_stroke{false};
  float work_per_stroke_j{0.0f};
};

struct Split0037 {
  float elapsed_time_s{0.0f};
  float distance_m{0.0f};
  float split_time_s{0.0f};
  uint32_t split_distance_m{0};
  uint16_t rest_time_s{0};
  uint16_t rest_distance_m{0};
  uint8_t split_type_raw{0};
  uint8_t split_number{0};
};

struct Split0038 {
  float elapsed_time_s{0.0f};
  uint8_t avg_stroke_rate{0};
  int16_t work_hr{-1};
  int16_t rest_hr{-1};
  float avg_pace_500m{0.0f};
  uint16_t total_calories{0};
  uint16_t avg_calories_hr{0};
  float speed_m_s{0.0f};
  uint16_t power_w{0};
  uint8_t avg_drag_factor{0};
  uint8_t split_number{0};
  uint8_t erg_machine_type_raw{0};
};

struct Summary0039 {
  float elapsed_time_s{0.0f};
  float distance_m{0.0f};
  uint8_t avg_stroke_rate{0};
  int16_t ending_hr{-1};
  int16_t avg_hr{-1};
  int16_t min_hr{-1};
  int16_t max_hr{-1};
  uint8_t avg_drag_factor{0};
  int16_t recovery_hr{-1};
  uint8_t workout_type_raw{0};
  bool has_avg_pace{false};
  float avg_pace_500m{0.0f};
};

struct Summary003A {
  bool has_split_type{false};
  uint8_t split_type_raw{0};
  uint16_t split_size{0};
  uint8_t split_count{0};
  uint16_t total_calories{0};
  uint16_t avg_power_w{0};
  uint32_t total_rest_distance_m{0};
  uint16_t interval_rest_time_s{0};
  uint16_t avg_calories_hr{0};
};

// =============================================================================
// BLE payload parsers (support both direct and multiplexed 0x0080 lengths)
// =============================================================================

bool parse_0031(const uint8_t *b, size_t len, Status0031 &out);
bool parse_0032(const uint8_t *b, size_t len, Status0032 &out);
bool parse_0033(const uint8_t *b, size_t len, Status0033 &out);
bool parse_0035(const uint8_t *b, size_t len, Stroke0035 &out);
bool parse_0036(const uint8_t *b, size_t len, Stroke0036 &out);
bool parse_0037(const uint8_t *b, size_t len, Split0037 &out);
bool parse_0038(const uint8_t *b, size_t len, Split0038 &out);
bool parse_0039(const uint8_t *b, size_t len, Summary0039 &out);
bool parse_003A(const uint8_t *b, size_t len, Summary003A &out);

// =============================================================================
// Enum lookups & formatters (Concept2 PM5 Appendix A)
// =============================================================================

const char *workout_type_to_str(uint8_t v);
const char *interval_type_to_str(uint8_t v);
const char *workout_state_to_str(uint8_t v);
const char *rowing_state_to_str(uint8_t v);
const char *stroke_state_to_str(uint8_t v);
const char *workout_duration_type_to_str(uint8_t v);
const char *erg_machine_type_to_str(uint8_t v);
const char *hrm_device_type_to_str(uint8_t v);

std::string format_pace_500m(float pace_s);

// =============================================================================
// CSAFE framing & commands
// =============================================================================

static constexpr uint8_t CSAFE_EXT_START = 0xF0;
static constexpr uint8_t CSAFE_STD_START = 0xF1;
static constexpr uint8_t CSAFE_STOP = 0xF2;
static constexpr uint8_t CSAFE_STUFF = 0xF3;

static constexpr uint8_t CSAFE_WRAPPER_SETPMCFG = 0x76;
static constexpr uint8_t CSAFE_WRAPPER_SETPMDATA = 0x77;
static constexpr uint8_t CSAFE_WRAPPER_GETPMCFG = 0x7E;
static constexpr uint8_t CSAFE_WRAPPER_GETPMDATA = 0x7F;

static constexpr uint8_t CSAFE_CMD_GET_ODOMETER = 0x9B;
static constexpr uint8_t CSAFE_PM_GET_BATTERYLEVELPERCENT = 0x97;
static constexpr uint8_t CSAFE_PM_GET_EXTENDED_HRBELT_INFO = 0x57;
static constexpr uint8_t CSAFE_PM_SET_EXTENDED_HRBELT_INFO = 0x39;
static constexpr uint8_t CSAFE_PM_SET_DATETIME = 0x22;
static constexpr uint8_t CSAFE_PM_SET_WORKOUTTYPE = 0x01;
static constexpr uint8_t CSAFE_PM_SET_WORKOUTDURATION = 0x03;
static constexpr uint8_t CSAFE_PM_SET_SPLITDURATION = 0x05;
static constexpr uint8_t CSAFE_PM_SET_SCREENSTATE = 0x13;
static constexpr uint8_t CSAFE_PM_CONFIGURE_WORKOUT = 0x14;

struct CsafeResponseItem {
  uint8_t wrapper{0};
  uint8_t cmd{0};
  std::vector<uint8_t> data;
};

uint8_t csafe_xor_checksum(const uint8_t *data, size_t len);
std::vector<uint8_t> csafe_build_frame(const std::vector<uint8_t> &contents);
bool csafe_parse_frame(const uint8_t *raw, size_t len, std::vector<uint8_t> &contents_out);
bool csafe_extract_responses(const std::vector<uint8_t> &contents, uint8_t &status_out,
                             std::vector<CsafeResponseItem> &items_out);

// Standard command frame builders
std::vector<uint8_t> csafe_cmd_get_battery();
std::vector<uint8_t> csafe_cmd_get_odometer();
std::vector<uint8_t> csafe_cmd_get_hrbelt_info(uint8_t user_num = 0);
std::vector<uint8_t> csafe_cmd_set_hrbelt_info(uint8_t mfg_id, uint8_t dev_type, uint32_t belt_id,
                                               uint8_t user_num = 0);
std::vector<uint8_t> csafe_cmd_set_datetime(uint16_t year, uint8_t month, uint8_t day, uint8_t hour24,
                                            uint8_t minute);
std::vector<uint8_t> csafe_cmd_terminate_workout();
std::vector<uint8_t> csafe_cmd_just_row(bool splits = true);
std::vector<uint8_t> csafe_cmd_fixed_distance(uint32_t meters, uint32_t split_meters = 500);
std::vector<uint8_t> csafe_cmd_fixed_time(uint32_t seconds, uint32_t split_seconds = 300);

// Response payload decoders
bool csafe_parse_battery(const std::vector<uint8_t> &data, uint8_t &pct_out);
bool csafe_parse_odometer_meters(const std::vector<uint8_t> &data, double &meters_out);
bool csafe_parse_hrbelt(const std::vector<uint8_t> &data, uint8_t &mfg_out, uint8_t &dev_type_out,
                        uint32_t &belt_id_out);

}  // namespace esphome::concept2_pm5

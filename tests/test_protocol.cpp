#include "pm5_protocol.h"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <vector>

using namespace esphome::concept2_pm5;

static bool approx(float a, float b, float eps = 0.001f) {
  return std::fabs(a - b) <= eps;
}

static void test_0031() {
  uint8_t pkt[19] = {
      0x10, 0x27, 0x00,  // elapsed = 10000 -> 100.00s
      0x88, 0x13, 0x00,  // distance = 5000 -> 500.0m
      3,                 // workout_type: Fixed distance (splits)
      1,                 // interval_type: Distance
      8,                 // workout_state: Interval work (time) -> rest
      1,                 // rowing_state: Active
      2,                 // stroke_state: Driving
      0xD0, 0x07, 0x00,  // total_work_distance = 2000m
      0x40, 0x9C, 0x00,  // workout_duration = 40000 (400.00s if type==0)
      0,                 // workout_duration_type = Time
      125,               // drag_factor = 125
  };
  Status0031 s{};
  assert(!parse_0031(pkt, 18, s));
  assert(parse_0031(pkt, sizeof(pkt), s));
  assert(approx(s.elapsed_time_s, 100.0f));
  assert(approx(s.distance_m, 500.0f));
  assert(s.workout_type_raw == 3);
  assert(s.workout_state_raw == 8);
  assert(std::strcmp(workout_state_to_str(6), "Interval rest -> work (time)") == 0);
  assert(std::strcmp(workout_state_to_str(7), "Interval rest -> work (distance)") == 0);
  assert(std::strcmp(workout_state_to_str(8), "Interval work (time) -> rest") == 0);
  assert(std::strcmp(workout_state_to_str(9), "Interval work (distance) -> rest") == 0);
  assert(s.rowing_state_raw == 1);
  assert(std::strcmp(stroke_state_to_str(s.stroke_state_raw), "Driving") == 0);
  assert(s.total_work_distance_m == 2000);
  assert(approx(s.workout_duration, 400.0f));
  assert(s.drag_factor == 125);

  // Distance duration type (128) should NOT divide by 100
  pkt[17] = 128;
  assert(parse_0031(pkt, sizeof(pkt), s));
  assert(approx(s.workout_duration, 40000.0f));
}

static void test_0032_mux_and_direct() {
  // Multiplexed 19-byte layout
  uint8_t mux[19] = {
      0xE8, 0x03, 0x00,  // elapsed = 10.00s
      0x88, 0x13,        // speed = 5000 -> 5.000 m/s
      28,                // stroke_rate
      155,               // HR
      0x98, 0x3A,        // current pace = 15000 -> 150.00s
      0x20, 0x4E,        // avg pace = 20000 -> 200.00s
      0x32, 0x00,        // rest dist = 50m
      0xE8, 0x03, 0x00,  // rest time = 10.00s
      0xFA, 0x00,        // avg power = 250W (mux only!)
      128,               // erg machine type: SkiErg (static)
  };
  Status0032 s{};
  assert(parse_0032(mux, sizeof(mux), s));
  assert(approx(s.speed_m_s, 5.0f));
  assert(s.stroke_rate == 28);
  assert(s.heart_rate == 155);
  assert(approx(s.current_pace_500m, 150.0f));
  assert(approx(s.avg_pace_500m, 200.0f));
  assert(s.rest_distance_m == 50);
  assert(approx(s.rest_time_s, 10.0f));
  assert(s.has_avg_power);
  assert(s.avg_power_w == 250);
  assert(std::strcmp(erg_machine_type_to_str(s.erg_machine_type_raw), "SkiErg (static)") == 0);

  // HR 0 and 255 -> -1
  mux[6] = 255;
  assert(parse_0032(mux, sizeof(mux), s));
  assert(s.heart_rate == -1);
  mux[6] = 0;
  assert(parse_0032(mux, sizeof(mux), s));
  assert(s.heart_rate == -1);

  // Direct 17-byte layout
  uint8_t dir[17] = {
      0xE8, 0x03, 0x00,
      0x88, 0x13,
      24,
      142,
      0x98, 0x3A,
      0x20, 0x4E,
      0x00, 0x00,
      0x00, 0x00, 0x00,
      192,  // BikeErg (no arms)
  };
  assert(parse_0032(dir, sizeof(dir), s));
  assert(!s.has_avg_power);
  assert(s.erg_machine_type_raw == 192);
  assert(std::strcmp(erg_machine_type_to_str(192), "BikeErg (no arms)") == 0);
}

static void test_0033_mux_and_direct() {
  uint8_t mux[18] = {
      0xE8, 0x03, 0x00,  // elapsed = 10.00s
      2,                 // interval_count
      0x2C, 0x01,        // total_calories = 300
      0x20, 0x4E,        // split_avg_pace = 200.00s
      0xD2, 0x00,        // split_avg_power = 210W
      0x10, 0x00,        // split_avg_calories = 16
      0xE8, 0x03, 0x00,  // last_split_time = 100.0s
      0xF4, 0x01, 0x00,  // last_split_dist = 500m
  };
  Status0033 s{};
  assert(parse_0033(mux, sizeof(mux), s));
  assert(!s.has_avg_power);
  assert(s.interval_count == 2);
  assert(s.total_calories == 300);
  assert(approx(s.split_avg_pace_500m, 200.0f));
  assert(s.split_avg_power_w == 210);
  assert(s.split_avg_calories == 16);
  assert(approx(s.last_split_time_s, 100.0f));
  assert(s.last_split_distance_m == 500);

  uint8_t dir[20] = {
      0xE8, 0x03, 0x00,
      3,
      0xE0, 0x00,        // avg_power = 224W
      0x5E, 0x01,        // total_calories = 350
      0x98, 0x3A,        // split_avg_pace = 150.00s
      0xDC, 0x00,        // split_avg_power = 220W
      0x14, 0x00,        // split_avg_calories = 20
      0x88, 0x13, 0x00,  // last_split_time = 500.0s
      0xE8, 0x03, 0x00,  // last_split_dist = 1000m
  };
  assert(parse_0033(dir, sizeof(dir), s));
  assert(s.has_avg_power);
  assert(s.avg_power_w == 224);
  assert(s.total_calories == 350);
  assert(s.split_avg_power_w == 220);
  assert(s.last_split_distance_m == 1000);
}

static void test_0035_and_0036_regression() {
  // 0x0035 direct (20 bytes)
  uint8_t s35_dir[20] = {
      0xE8, 0x03, 0x00,  // elapsed
      0xF4, 0x01, 0x00,  // distance 50.0m
      135,               // drive length 1.35m
      78,                // drive time 0.78s
      0x96, 0x00,        // recovery time 150 -> 1.50s
      0x9A, 0x03,        // stroke distance 922 -> 9.22m
      0x68, 0x04,        // peak force 1128 -> 112.8 lbf
      0x58, 0x02,        // avg force 600 -> 60.0 lbf
      0xC8, 0x0A,        // work per stroke 2760 -> 276.0 J
      0x2A, 0x00,        // stroke count 42
  };
  Stroke0035 st{};
  assert(parse_0035(s35_dir, sizeof(s35_dir), st));
  assert(approx(st.drive_length_m, 1.35f));
  assert(approx(st.drive_time_s, 0.78f));
  assert(approx(st.recovery_time_s, 1.50f));
  assert(approx(st.stroke_distance_m, 9.22f));
  assert(approx(st.peak_drive_force_lbf, 112.8f));
  assert(approx(st.avg_drive_force_lbf, 60.0f));
  assert(st.has_work_per_stroke);
  assert(approx(st.work_per_stroke_j, 276.0f));
  assert(st.stroke_count == 42);

  // 0x0035 mux (18 bytes)
  uint8_t s35_mux[18];
  std::memcpy(s35_mux, s35_dir, 16);
  s35_mux[16] = 0x2B;
  s35_mux[17] = 0x00;  // stroke count 43
  assert(parse_0035(s35_mux, sizeof(s35_mux), st));
  assert(!st.has_work_per_stroke);
  assert(st.stroke_count == 43);

  // Regression test for old offset-6 bug in 0x0036 mux (17 bytes)!
  uint8_t s36_mux[17] = {
      0xE8, 0x03, 0x00,  // elapsed
      0x0E, 0x01,        // stroke_power = 270W (bytes 3..4)
      0xE8, 0x03,        // calories_per_hr = 1000 (bytes 5..6) -> byte 6 is 0x03
      0x2B, 0x00,        // stroke_count = 43 (bytes 7..8)    -> byte 7 is 0x2B
      0xB0, 0x04, 0x00,  // projected_work_time = 1200s
      0x88, 0x13, 0x00,  // projected_work_dist = 5000m
      0xDC, 0x0A,        // work_per_stroke = 2780 -> 278.0 J (bytes 15..16!)
  };
  Stroke0036 s6{};
  assert(parse_0036(s36_mux, sizeof(s36_mux), s6));
  assert(s6.stroke_power_w == 270);
  assert(s6.calories_per_hr == 1000);
  assert(s6.stroke_count == 43);
  assert(s6.projected_work_time_s == 1200);
  assert(s6.projected_work_distance_m == 5000);
  assert(s6.has_work_per_stroke);
  assert(approx(s6.work_per_stroke_j, 278.0f));  // Would have been 1101.1 with old offset 6!

  // Direct 0x0036 (15 bytes)
  assert(parse_0036(s36_mux, 15, s6));
  assert(!s6.has_work_per_stroke);
  assert(s6.stroke_power_w == 270);
}

static void test_0037_0038_0039_003A() {
  uint8_t b37[18] = {
      0xE8, 0x03, 0x00,
      0xF4, 0x01, 0x00,
      0xE8, 0x03, 0x00,  // split_time = 100.0s
      0xF4, 0x01, 0x00,  // split_dist = 500m
      0x3C, 0x00,        // rest_time = 60s
      0x0A, 0x00,        // rest_dist = 10m
      1,                 // Distance
      2,                 // split_number
  };
  Split0037 p37{};
  assert(parse_0037(b37, sizeof(b37), p37));
  assert(approx(p37.split_time_s, 100.0f));
  assert(p37.split_distance_m == 500);
  assert(p37.rest_time_s == 60);
  assert(p37.rest_distance_m == 10);
  assert(p37.split_type_raw == 1);
  assert(p37.split_number == 2);

  uint8_t b38[19] = {
      0xE8, 0x03, 0x00,
      26,                // avg_sr
      160,               // work_hr
      255,               // rest_hr invalid
      0xD2, 0x04,        // avg_pace = 1234 -> 123.4s
      0x64, 0x00,        // total_cal = 100
      0x84, 0x03,        // avg_cal_hr = 900
      0x88, 0x13,        // speed = 5.000 m/s
      0x00, 0x01,        // power = 256W
      120,               // avg_drag
      2,                 // split_number
      0,                 // Model D
  };
  Split0038 p38{};
  assert(parse_0038(b38, sizeof(b38), p38));
  assert(p38.work_hr == 160);
  assert(p38.rest_hr == -1);
  assert(approx(p38.avg_pace_500m, 123.4f));
  assert(p38.power_w == 256);

  uint8_t b39_dir[20] = {
      0x01, 0x02, 0x03, 0x04,  // date/time
      0x10, 0x27, 0x00,        // elapsed 100.00s
      0xD0, 0x07, 0x00,        // distance 200.0m
      28, 170, 155, 130, 180,  // avg_sr, end/avg/min/max hr
      122, 110, 3,             // drag_avg, recovery_hr, workout_type
      0xD2, 0x04,              // avg_pace 123.4s
  };
  Summary0039 p39{};
  assert(parse_0039(b39_dir, 20, p39));
  assert(p39.has_avg_pace);
  assert(approx(p39.avg_pace_500m, 123.4f));
  assert(p39.max_hr == 180);
  assert(parse_0039(b39_dir, 18, p39));
  assert(!p39.has_avg_pace);

  uint8_t b3a_dir[19] = {
      0, 0, 0, 0,
      1,                 // split_type
      0xF4, 0x01,        // split_size = 500
      4,                 // split_count
      0x2C, 0x01,        // total_cal = 300
      0xFA, 0x00,        // avg_power = 250
      0x1E, 0x00, 0x00,  // total_rest_dist = 30
      0x78, 0x00,        // interval_rest_time = 120
      0xE8, 0x03,        // avg_cal_hr = 1000
  };
  Summary003A p3a{};
  assert(parse_003A(b3a_dir, 19, p3a));
  assert(p3a.has_split_type);
  assert(p3a.split_size == 500);
  assert(p3a.total_calories == 300);
  assert(p3a.avg_power_w == 250);
  assert(p3a.interval_rest_time_s == 120);

  uint8_t b3a_mux[18] = {
      0, 0, 0, 0,
      0xF4, 0x01,        // split_size = 500
      4,                 // split_count
      0x2C, 0x01,        // total_cal = 300
      0xFA, 0x00,        // avg_power = 250
      0x1E, 0x00, 0x00,  // total_rest_dist = 30
      0x78, 0x00,        // interval_rest_time = 120
      0xE8, 0x03,        // avg_cal_hr = 1000
  };
  assert(parse_003A(b3a_mux, 18, p3a));
  assert(!p3a.has_split_type);
  assert(p3a.split_size == 500);
  assert(p3a.total_calories == 300);
  assert(p3a.avg_power_w == 250);
  assert(p3a.avg_calories_hr == 1000);
}

static void test_format_pace() {
  assert(format_pace_500m(NAN) == "--:--.-");
  assert(format_pace_500m(0.0f) == "--:--.-");
  assert(format_pace_500m(-5.0f) == "--:--.-");
  assert(format_pace_500m(125.4f) == "2:05.4");
  assert(format_pace_500m(119.96f) == "2:00.0");
  assert(format_pace_500m(95.0f) == "1:35.0");
}

static void test_csafe_framing_and_stuffing() {
  // Include all four special bytes 0xF0..0xF3 in payload
  std::vector<uint8_t> payload = {0x01, 0xF0, 0xF1, 0xF2, 0xF3, 0x42};
  auto frame = csafe_build_frame(payload);
  assert(frame.front() == CSAFE_STD_START);
  assert(frame.back() == CSAFE_STOP);

  // Ensure no unescaped 0xF0..0xF2 appear inside the frame
  for (size_t i = 1; i + 1 < frame.size(); i++) {
    assert(frame[i] != CSAFE_EXT_START && frame[i] != CSAFE_STD_START && frame[i] != CSAFE_STOP);
  }

  std::vector<uint8_t> parsed;
  assert(csafe_parse_frame(frame.data(), frame.size(), parsed));
  assert(parsed == payload);

  // Corrupt checksum -> must reject
  frame[frame.size() - 2] ^= 0xFF;
  assert(!csafe_parse_frame(frame.data(), frame.size(), parsed));
}

static void test_csafe_responses_and_commands() {
  // Wrapped battery response: status=0x81, wrapper=0x7F, len=3, cmd=0x97, dlen=1, pct=87
  auto bat_frame = csafe_build_frame({0x81, 0x7F, 0x03, 0x97, 0x01, 87});
  std::vector<uint8_t> contents;
  assert(csafe_parse_frame(bat_frame.data(), bat_frame.size(), contents));
  uint8_t status = 0;
  std::vector<CsafeResponseItem> items;
  assert(csafe_extract_responses(contents, status, items));
  assert(status == 0x81);
  assert(items.size() == 1);
  assert(items[0].wrapper == 0x7F && items[0].cmd == 0x97);
  uint8_t pct = 0;
  assert(csafe_parse_battery(items[0].data, pct));
  assert(pct == 87);

  // Unwrapped odometer response: status=0x01, cmd=0x9B, dlen=5, 1,234,567 m (0x0012D687), unit=0x24
  auto odo_frame = csafe_build_frame({0x01, 0x9B, 0x05, 0x87, 0xD6, 0x12, 0x00, 0x24});
  assert(csafe_parse_frame(odo_frame.data(), odo_frame.size(), contents));
  assert(csafe_extract_responses(contents, status, items));
  assert(items.size() == 1 && items[0].wrapper == 0 && items[0].cmd == 0x9B);
  double meters = 0.0;
  assert(csafe_parse_odometer_meters(items[0].data, meters));
  assert(std::fabs(meters - 1234567.0) < 0.01);

  // Odometer in km (0x21)
  std::vector<uint8_t> odo_km = {0x7B, 0x00, 0x00, 0x00, 0x21};
  assert(csafe_parse_odometer_meters(odo_km, meters));
  assert(std::fabs(meters - 123000.0) < 0.01);

  // HRM response: user=0, mfg=12, type=0 (BLE), belt_id=0x12345678
  auto hrm_frame = csafe_build_frame({0x81, 0x7F, 0x09, 0x57, 0x07, 0x00, 12, 0, 0x78, 0x56, 0x34, 0x12});
  assert(csafe_parse_frame(hrm_frame.data(), hrm_frame.size(), contents));
  assert(csafe_extract_responses(contents, status, items));
  uint8_t mfg = 0, dtype = 0;
  uint32_t belt = 0;
  assert(items.size() == 1 && csafe_parse_hrbelt(items[0].data, mfg, dtype, belt));
  assert(mfg == 12 && dtype == 0 && belt == 0x12345678);

  // DateTime encoding: midnight (00:05) -> 12:05 AM (xm=0)
  auto dt0 = csafe_cmd_set_datetime(2026, 12, 28, 0, 5);
  assert(csafe_parse_frame(dt0.data(), dt0.size(), contents));
  assert(contents[4] == 12 && contents[5] == 5 && contents[6] == 0);
  // Noon (12:30) -> 12:30 PM (xm=1)
  auto dt12 = csafe_cmd_set_datetime(2026, 12, 28, 12, 30);
  assert(csafe_parse_frame(dt12.data(), dt12.size(), contents));
  assert(contents[4] == 12 && contents[5] == 30 && contents[6] == 1);
  // 15:45 -> 3:45 PM (xm=1)
  auto dt15 = csafe_cmd_set_datetime(2026, 12, 28, 15, 45);
  assert(csafe_parse_frame(dt15.data(), dt15.size(), contents));
  assert(contents[4] == 3 && contents[5] == 45 && contents[6] == 1);
  assert(contents[9] == (2026 >> 8) && contents[10] == (2026 & 0xFF));

  // Fixed 2000m workout (big-endian 2000 = 0x000007D0, split 500 = 0x000001F4)
  auto w2k = csafe_cmd_fixed_distance(2000, 500);
  assert(csafe_parse_frame(w2k.data(), w2k.size(), contents));
  assert(contents[0] == CSAFE_WRAPPER_SETPMCFG);
  assert(contents[2] == CSAFE_PM_SET_WORKOUTTYPE && contents[4] == 3);
  assert(contents[5] == CSAFE_PM_SET_WORKOUTDURATION && contents[7] == 0x80);
  assert(contents[8] == 0x00 && contents[9] == 0x00 && contents[10] == 0x07 && contents[11] == 0xD0);
  assert(contents[15] == 0x00 && contents[16] == 0x00 && contents[17] == 0x01 && contents[18] == 0xF4);

  // Just Row & Terminate & 30 min build valid frames
  auto jr = csafe_cmd_just_row(true);
  assert(csafe_parse_frame(jr.data(), jr.size(), contents));
  auto term = csafe_cmd_terminate_workout();
  assert(csafe_parse_frame(term.data(), term.size(), contents));
  auto t30 = csafe_cmd_fixed_time(1800, 300);
  assert(csafe_parse_frame(t30.data(), t30.size(), contents));
  // 1800s * 100 = 180000 = 0x0002BF20
  assert(contents[8] == 0x00 && contents[9] == 0x02 && contents[10] == 0xBF && contents[11] == 0x20);
}

int main() {
  test_0031();
  test_0032_mux_and_direct();
  test_0033_mux_and_direct();
  test_0035_and_0036_regression();
  test_0037_0038_0039_003A();
  test_format_pace();
  test_csafe_framing_and_stuffing();
  test_csafe_responses_and_commands();
  std::cout << "All Concept2 PM5 protocol tests passed!" << std::endl;
  return 0;
}

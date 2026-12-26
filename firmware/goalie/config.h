// Air Hockey Robot Goalie - constants (docs/firmware-spec.md sections 3-8; geometry names as in cad/params.py).
// Copyright (c) 2026 Hawkridge. MIT licence, see firmware/LICENSE.
#pragma once

// ---- geometry (mm; x across the table, + right seen from the player; y along it, 0 = centre line)
#define N_CH 12                      // sensors per row (mux channels 0..11, left to right)
#define TC_PITCH 20.32f
static const float TC_X[N_CH] = {-114.3f, -93.98f, -73.66f, -53.34f, -33.02f, -12.7f,
                                 12.7f,   33.02f,  53.34f,  73.66f,  93.98f,  114.3f};
#define ROW_A_Y 0.0f
#define ROW_B_Y -125.0f
#define FIELD_X 142.4f               // side bounce faces x = +-FIELD_X
#define FIELD_Y 294.8f               // robot goal end at y = -FIELD_Y
#define PUCK_D 40.0f
#define MALLET_D 50.0f
#define MALLET_Y -254.8f             // robot mallet centre line
#define Y_TARGET (MALLET_Y + MALLET_D / 2 + PUCK_D / 2)  // -209.8: puck centre at the mallet front
#define X_FOLD (FIELD_X - PUCK_D / 2)                    // 122.4: puck centre range between the side faces
#define XC_MIN -95.0f                // soft limits of the carriage centre (XC_TRAVEL)
#define XC_MAX 95.0f
#define XC_HOME_TRIP -98.2f          // switch trip point from cad/checks/results.json travel.home_trip_xc
#define STEPS_PER_MM 40              // 200 x 8 / (20 x 2.0): 1.8 deg, 1/8 microstep, GT2 20T

// ---- sensor scan and calibration
#define SCAN_MS 2                    // one scan (ambient + lit, both rows) per control step
#define MUX_SETTLE_US 20
#define EMIT_RISE_US 60
#define CAL_SCANS 64
#define CAL_NOISE_MIN 1.0f           // mV floor for the noise estimate
#define TH_NOISE_K 6.0f              // t = b + max(6 s, 0.35 (p - b))
#define TH_PUCK_K 0.35f
#define TH_DEFAULT_MV 30.0f          // used instead of 0.35 (p - b) while p is not learned (implementation decision)
#define P_LEARN_MS 30000u            // puck level learned during the first 30 s of play
#define P_HIGH_K 1.6f                // level above 1.6 p = hand or mallet: ignored
#define MAX_BLOB 4                   // 1..4 adjacent channels = puck

// ---- prediction and defence
#define ARRIVE_EMPTY_SCANS 3         // an event needs >= 3 invalid scans before it
#define PAIR_MS 400u                 // A then B within 400 ms = incoming
#define A_ONLY_MS 60u                // no B 60 ms after A: straight-line guess at half acceleration
#define HOLD_AFTER_MS 500u           // keep the defence target this long after the predicted arrival
#define SLOW_MS 2000u                // B sees the same x for > 2 s: slow puck
#define SLOW_SAME_MM 6.0f
#define SLOW_FOLLOW_X 75.0f
#define STUCK_MS 5000u
#define DIFF_MIN 1
#define DIFF_MAX 5
#define DIFF_DEFAULT 3

// ---- motion
#define HOME_SPEED 40.0f             // mm/s
#define HOME_ACCEL 400.0f            // mm/s2
#define HOME_MAX_TRAVEL 230.0f
#define HOME_BACKOFF 3.0f
#define HOME_CLEAR 10.0f             // switch already pressed at GO: move +x up to 10 mm to release it first
#define CENTRE_SPEED 200.0f
#define CENTRE_ACCEL 2000.0f
#define STOP_TIMEOUT_MS 600u         // decelerating stop: driver off when stopped or after this
#define STALL_MS 50u                 // scan loop stalled longer: motor off (FAULT)
#define IDLE_MS 60000u               // no valid puck reading in PLAY: park, fan off, IDLE
#define DIRTEST_MM 5.0f              // bench direction test (not homed): +5 mm at 10 mm/s
#define DIRTEST_SPEED 10.0f

// ---- game
#define GOAL_LOW_MS 5u               // beam broken >= 5 ms = goal
#define GOAL_REARM_MS 5u             // beam clear again >= 5 ms before the next goal counts
#define GOAL_PAUSE_MS 2000u
#define TO_MIN 3
#define TO_MAX 15
#define TO_DEFAULT 7

// ---- fan (FAN_PWM 1 kHz: the dual-D4184 module is rated 0-20 kHz and its 3.3 V gate drive through 100 ohm
// switches slowly; docs/firmware-spec.md section 6 keeps each MOSFET under 0.5 W at 1 kHz)
#define FAN_HZ 1000
static_assert(FAN_HZ > 0 && FAN_HZ <= 20000, "FAN_HZ must stay inside the MOSFET module's 0-20 kHz PWM range");
#define FAN_BITS 10
#define FAN_MIN 20                   // % (web/console range)
#define FAN_MAX_DUTY 80              // % cap
#define FAN_DEFAULT 55
#define FAN_SOFT_MS 1000u

// ---- button
#define BTN_DEBOUNCE_MS 20u
#define BTN_LONG_MS 3000u

// ---- misc
#define LINE_MAXLEN 72
#define RGB_BRIGHT 40

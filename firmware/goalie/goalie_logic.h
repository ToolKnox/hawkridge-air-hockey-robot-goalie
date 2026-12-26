// Air Hockey Robot Goalie - hardware-free logic (docs/firmware-spec.md). Host-tested in host-tests/.
// Copyright (c) 2026 Hawkridge. MIT licence, see firmware/LICENSE.
//
// Everything that decides something lives here: sensor signal, calibration, row centroid, arrival events,
// prediction with unfolded wall bounces, the move limiter, the state machine (boot, homing, play, goals, stop, faults,
// watchdog, idle), the fan soft start, the button, the console parser and the web API. goalie.ino only reads pins and
// applies the Outputs. Times are millis() values (uint32_t, wrap-safe); positions are mm (float) or steps (int32_t).
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"

namespace gk {

inline bool elapsed(uint32_t now, uint32_t start, uint32_t interval) { return (uint32_t)(now - start) >= interval; }
inline uint32_t since(uint32_t now, uint32_t start) { return (uint32_t)(now - start); }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// ---------------------------------------------------------------------------------------------------------------
// Sensor maths (spec section 4)

// Lit minus ambient, clamped at 0 (mV).
inline float signalOf(uint16_t lit, uint16_t amb) { return lit > amb ? (float)(lit - amb) : 0.0f; }

// t = b + max(6 s, 0.35 (p - b)); while the puck level p is not learned (p <= b + 6 s) the puck term is TH_DEFAULT_MV.
inline float threshold(float b, float s, float p) {
  float noise = TH_NOISE_K * s;
  float puck = (p > b + noise) ? TH_PUCK_K * (p - b) : TH_DEFAULT_MV;
  return b + (noise > puck ? noise : puck);
}

struct RowResult {
  bool valid = false;  // 1..MAX_BLOB adjacent channels above threshold, none too high
  float x = 0;         // weighted centroid (mm)
  uint8_t n = 0;       // channels above threshold
  bool tooMany = false, tooHigh = false, split = false;
};

// Puck x on one row. pk[k] <= 0 = puck level not learned (no "too high" check on that channel).
inline RowResult rowCentroid(const float sig[N_CH], const float th[N_CH], const float pk[N_CH]) {
  RowResult r;
  float wsum = 0, xsum = 0;
  int first = -1, last = -1;
  for (int k = 0; k < N_CH; k++) {
    if (sig[k] > th[k]) {
      float w = sig[k] - th[k];
      wsum += w;
      xsum += w * TC_X[k];
      r.n++;
      if (first < 0) first = k;
      last = k;
      if (pk[k] > 0 && sig[k] > P_HIGH_K * pk[k]) r.tooHigh = true;
    }
  }
  if (r.n == 0) return r;
  r.tooMany = r.n > MAX_BLOB;
  r.split = (last - first + 1) != r.n;
  r.valid = !r.tooMany && !r.split && !r.tooHigh && wsum > 0;
  if (r.valid) r.x = xsum / wsum;
  return r;
}

// Calibration data stored in NVS (bytes). Row 0 = A, row 1 = B.
struct Cal {
  uint32_t magic = 0;
  float b[2][N_CH];  // empty-table signal
  float s[2][N_CH];  // noise (standard deviation)
  float p[2][N_CH];  // puck level (max seen during the first 30 s of play), 0 = not learned
  uint8_t pDone = 0;
};
static const uint32_t CAL_MAGIC = 0x474b4331u;  // "GKC1"

inline bool calValid(const Cal& c) {
  if (c.magic != CAL_MAGIC || c.pDone > 1) return false;
  for (int r = 0; r < 2; r++)
    for (int k = 0; k < N_CH; k++) {
      float b = c.b[r][k], s = c.s[r][k], p = c.p[r][k];
      if (!(b >= 0 && b <= 3300) || !(s >= 0 && s <= 1000) || !(p >= 0 && p <= 3300)) return false;  // rejects NaN
    }
  return true;
}

// Sums for the 64-scan baseline.
struct CalCollector {
  uint16_t n = 0;
  double sum[2][N_CH], sq[2][N_CH];
  void reset() {
    n = 0;
    memset(sum, 0, sizeof(sum));
    memset(sq, 0, sizeof(sq));
  }
  void add(const float sig[2][N_CH]) {
    for (int r = 0; r < 2; r++)
      for (int k = 0; k < N_CH; k++) {
        sum[r][k] += sig[r][k];
        sq[r][k] += (double)sig[r][k] * sig[r][k];
      }
    n++;
  }
  void finish(Cal& c) const {
    c.magic = CAL_MAGIC;
    c.pDone = 0;
    for (int r = 0; r < 2; r++)
      for (int k = 0; k < N_CH; k++) {
        double m = sum[r][k] / n, v = sq[r][k] / n - m * m;
        float s = (float)sqrt(v > 0 ? v : 0);
        c.b[r][k] = (float)m;
        c.s[r][k] = s < CAL_NOISE_MIN ? CAL_NOISE_MIN : s;
        c.p[r][k] = 0;
      }
  }
};

// Arrival event on one row: the first valid scan after >= ARRIVE_EMPTY_SCANS invalid scans.
struct RowTrack {
  uint16_t empty = 0xffff;
  bool update(const RowResult& r) {
    if (!r.valid) {
      if (empty < 0xffff) empty++;
      return false;
    }
    bool ev = empty >= ARRIVE_EMPTY_SCANS;
    empty = 0;
    return ev;
  }
};

// ---------------------------------------------------------------------------------------------------------------
// Prediction (spec section 5)

// Reflect x into [-X_FOLD, X_FOLD] (any number of wall bounces).
inline float foldX(float x) {
  const float lo = -X_FOLD, w = 2 * X_FOLD;
  float m = fmodf(x - lo, 2 * w);
  if (m < 0) m += 2 * w;
  if (m > w) m = 2 * w - m;
  return lo + m;
}

struct Prediction {
  bool ok = false;
  float xFree = 0;    // straight-line x at Y_TARGET (unfolded)
  float xHit = 0;     // after the bounces
  float target = 0;   // clamped to the soft limits
  uint32_t dtArrive = 0;  // ms from the second reading to Y_TARGET
};

// Two readings (x0, y0, t0) then (x1, y1, t1); the puck must move towards the robot (vy < 0).
inline Prediction predict(float x0, float y0, uint32_t t0, float x1, float y1, uint32_t t1) {
  Prediction p;
  int32_t dt = (int32_t)(t1 - t0);
  if (dt <= 0) return p;
  float vy = (y1 - y0) / (float)dt, vx = (x1 - x0) / (float)dt;  // mm/ms
  if (!(vy < 0)) return p;                                       // vy = 0 or going away: no prediction
  p.xFree = x1 + vx * (Y_TARGET - y1) / vy;
  p.xHit = foldX(p.xFree);
  p.target = clampf(p.xHit, XC_MIN, XC_MAX);
  p.dtArrive = (uint32_t)((Y_TARGET - y1) / vy);
  p.ok = true;
  return p;
}

// Difficulty 1..5 -> V_MAX 600..1200 mm/s, A_MAX 8000..25000 mm/s2, reaction delay 120..0 ms.
inline float diffVmax(int d) { return 600.0f + (d - 1) * 150.0f; }
inline float diffAmax(int d) { return 8000.0f + (d - 1) * 4250.0f; }
inline uint32_t diffDelay(int d) { return (uint32_t)(120 - (d - 1) * 30); }

struct Move {
  float x = 0, v = 0, a = 0;
};
// The one limiter every play/bench move goes through (spec section 6): refused when not homed.
inline bool limitMove(bool homed, float target, float vmax, float amax, Move& m) {
  if (!homed) return false;
  if (!(target == target)) return false;  // NaN
  m.x = clampf(target, XC_MIN, XC_MAX);
  m.v = vmax;
  m.a = amax;
  return true;
}

// Decides where the mallet should be (x and acceleration scale). Reaction delay applied to every decision.
class Defender {
 public:
  void reset() { *this = Defender(); }

  void update(uint32_t now, bool evA, float xA, bool evB, float xB, bool bValid, float bX, uint32_t delay) {
    if (evB) {
      if (aPending_ && since(now, aT_) <= PAIR_MS) {
        Prediction p = predict(aX_, ROW_A_Y, aT_, xB, ROW_B_Y, now);
        if (p.ok) {
          pred_ = p;
          decide(now, p.target, 1.0f, delay);
          holdUntil_ = now + p.dtArrive + HOLD_AFTER_MS;
          hold_ = true;
        }
        aPending_ = false;
        bRecent_ = false;
      } else {
        bRecent_ = true;  // B first: the puck may be going away
        bT_ = now;
      }
    }
    if (evA) {
      if (bRecent_ && since(now, bT_) <= PAIR_MS) {  // B then A: going away -> centre
        decide(now, 0.0f, 1.0f, delay);
        hold_ = false;
        aPending_ = false;
        bRecent_ = false;
      } else {
        aPending_ = true;
        aX_ = xA;
        aT_ = now;
        guessed_ = false;
        bRecent_ = false;
      }
    }
    if (aPending_) {
      if (since(now, aT_) > PAIR_MS) {
        aPending_ = false;
      } else if (!guessed_ && elapsed(now, aT_, A_ONLY_MS)) {  // no B yet: straight-line guess, half acceleration
        guessed_ = true;
        decide(now, clampf(aX_, XC_MIN, XC_MAX), 0.5f, delay);
        holdUntil_ = aT_ + PAIR_MS + HOLD_AFTER_MS;
        hold_ = true;
      }
    }
    if (bRecent_ && since(now, bT_) > PAIR_MS) bRecent_ = false;

    // slow or stopped puck on row B
    if (bValid) {
      if (!slowOn_ || fabsf(bX - slowX_) > SLOW_SAME_MM) {
        slowOn_ = true;
        slowX_ = bX;
        slowT0_ = now;
      }
    } else {
      slowOn_ = false;
    }
    bool slow = slowOn_ && since(now, slowT0_) > SLOW_MS;
    stuck_ = slowOn_ && since(now, slowT0_) > STUCK_MS;
    if (slow) {
      float x = fabsf(slowX_) < SLOW_FOLLOW_X ? slowX_ : 0.0f;
      if (!slowActive_ || x != slowCmd_) {
        decide(now, clampf(x, XC_MIN, XC_MAX), 1.0f, delay);
        slowActive_ = true;
        slowCmd_ = x;
        hold_ = false;
      }
    } else if (slowActive_) {
      slowActive_ = false;
      if (!hold_) decide(now, 0.0f, 1.0f, delay);
    }

    if (hold_ && (int32_t)(now - holdUntil_) >= 0) {  // defence over: back to the goal centre
      hold_ = false;
      decide(now, 0.0f, 1.0f, delay);
    }
    if (pend_ && (int32_t)(now - pendAt_) >= 0) {
      cmdX_ = pendX_;
      cmdA_ = pendA_;
      pend_ = false;
    }
  }

  float x() const { return cmdX_; }
  float aScale() const { return cmdA_; }
  bool stuck() const { return stuck_; }
  const Prediction& lastPrediction() const { return pred_; }

 private:
  void decide(uint32_t now, float x, float a, uint32_t delay) {
    pend_ = true;
    pendX_ = x;
    pendA_ = a;
    pendAt_ = now + delay;
  }
  bool aPending_ = false, guessed_ = false, bRecent_ = false, hold_ = false, pend_ = false;
  bool slowOn_ = false, slowActive_ = false, stuck_ = false;
  float aX_ = 0, pendX_ = 0, pendA_ = 1, cmdX_ = 0, cmdA_ = 1, slowX_ = 0, slowCmd_ = 0;
  uint32_t aT_ = 0, bT_ = 0, holdUntil_ = 0, pendAt_ = 0, slowT0_ = 0;
  Prediction pred_;
};

// ---------------------------------------------------------------------------------------------------------------
// Small parsers (console and web)

// Whole-string decimal integer with optional sign; no spaces, at most 7 digits.
inline bool parseInt(const char* s, int32_t& v) {
  if (!s || !*s) return false;
  bool neg = false;
  if (*s == '-' || *s == '+') neg = *s++ == '-';
  if (!*s) return false;
  int32_t r = 0;
  int n = 0;
  for (; *s; s++) {
    if (*s < '0' || *s > '9' || ++n > 7) return false;
    r = r * 10 + (*s - '0');
  }
  v = neg ? -r : r;
  return true;
}

// Decimal number like -12.5 (at most 4 integer digits and 2 decimals).
inline bool parseMm(const char* s, float& v) {
  if (!s || !*s) return false;
  bool neg = false;
  if (*s == '-' || *s == '+') neg = *s++ == '-';
  int ip = 0, id = 0, fd = 0, fp = 0;
  for (; *s >= '0' && *s <= '9'; s++) {
    if (++id > 4) return false;
    ip = ip * 10 + (*s - '0');
  }
  if (*s == '.') {
    s++;
    for (; *s >= '0' && *s <= '9'; s++) {
      if (++fd > 2) return false;
      fp = fp * 10 + (*s - '0');
    }
  }
  if (*s || (id == 0 && fd == 0)) return false;
  float r = ip + fp / (fd == 2 ? 100.0f : fd == 1 ? 10.0f : 1.0f);
  v = neg ? -r : r;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Pin-level helpers the .ino uses (kept here so the tests cover them)

// TMC2209 EN is active low: enabled -> LOW (0), disabled -> HIGH (1).
inline int enPinLevel(bool en) { return en ? 0 : 1; }

// Boot order (spec section 6): driver off first, then blower and emitters off, then inputs and mux lines.
template <class Hal>
void safeBoot(Hal& h) {
  h.driverOff();
  h.fanOff();
  h.emitOff();
  h.inputs();
  h.muxIdle();
}

// ---------------------------------------------------------------------------------------------------------------
// Goalie (spec sections 6-9)

enum State : uint8_t { BOOT, HOMING, READY, PLAY, GOAL, GAME_OVER, IDLE, STOP, FAULT, CAL, BENCH, DIRTEST };
inline const char* stateName(uint8_t s) {
  static const char* const N[] = {"BOOT", "HOMING", "READY", "PLAY", "GOAL",  "GAME_OVER",
                                  "IDLE", "STOP",   "FAULT", "CAL",  "BENCH", "DIRTEST"};
  return s <= DIRTEST ? N[s] : "?";
}
enum HomePhase : uint8_t { H_CLEAR, H_SEEK, H_BACKOFF, H_CENTRE };
enum MotionMode : uint8_t { M_NONE, M_MOVE, M_DECEL, M_HALT };
enum SaveBits : uint8_t { SAVE_SET = 1, SAVE_CAL = 2, SAVE_WIFI = 4 };

struct Settings {
  uint8_t difficulty = DIFF_DEFAULT;
  uint8_t fan = FAN_DEFAULT;  // % while playing
  uint8_t to = TO_DEFAULT;    // first to this score wins
  uint8_t dirInv = 0;         // 1 = DIR low moves +x
};
inline bool settingsValid(const Settings& s) {
  return s.difficulty >= DIFF_MIN && s.difficulty <= DIFF_MAX && s.fan >= FAN_MIN && s.fan <= FAN_MAX_DUTY &&
         s.to >= TO_MIN && s.to <= TO_MAX && s.dirInv <= 1;
}

struct Inputs {
  uint16_t lit[2][N_CH] = {{0}};  // mV, emitters on
  uint16_t amb[2][N_CH] = {{0}};  // mV, emitters off
  bool home = false;              // HOME pin HIGH (pressed or broken wire)
  bool goalRobot = false;         // robot-end beam broken (pin LOW)
  bool goalPlayer = false;        // player-end beam broken (pin LOW)
  bool btn = false;               // GO/STOP pressed (pin LOW)
  int32_t pos = 0;                // stepper position (steps)
  bool running = false;           // stepper still moving
};

struct Outputs {
  bool en = false;             // driver enabled (EN pin LOW)
  uint16_t fanDuty = 0;        // 0..1023 of FAN_BITS
  uint8_t mode = M_NONE;       // M_MOVE: go to target at speed/accel; M_DECEL: ramp down; M_HALT: stop now
  int32_t target = 0;          // steps
  uint32_t speedHz = 0;        // steps/s
  uint32_t accel = 0;          // steps/s2
  uint16_t setPosSeq = 0;      // changes when the pin layer must set the position to setPos (with a halt)
  int32_t setPos = 0;
  bool dirInv = false;
  uint8_t r = 0, g = 0, b = 0;  // status LED
};

inline int32_t mmToSteps(float mm) { return (int32_t)lroundf(mm * STEPS_PER_MM); }
inline float stepsToMm(int32_t st) { return (float)st / STEPS_PER_MM; }
inline uint16_t fanDutyOf(float pct) {
  if (pct > FAN_MAX_DUTY) pct = FAN_MAX_DUTY;  // cap
  if (pct < 0) pct = 0;
  return (uint16_t)lroundf(pct * ((1 << FAN_BITS) - 1) / 100.0f);
}

class Goalie {
 public:
  enum Src : uint8_t { SRC_CONSOLE, SRC_WEB };

  void begin(uint32_t now) {
    state_ = BOOT;
    o_ = Outputs();
    o_.mode = M_HALT;
    lastTick_ = now;
    ticked_ = false;
    homed_ = false;
    setFault(nullptr);
    defender_.reset();
  }

  // Stored data; each is checked, invalid data is ignored (defaults stay).
  bool loadSettings(const Settings& s) {
    if (!settingsValid(s)) return false;
    set_ = s;
    return true;
  }
  bool loadCal(const Cal& c) {
    if (!calValid(c)) return false;
    cal_ = c;
    calOk_ = true;
    return true;
  }
  bool loadWifi(const char* p) {
    if (!wifiOk(p)) return false;
    strcpy(wifi_, p);
    return true;
  }

  // One control step per scan (SCAN_MS). Returns the outputs to apply.
  const Outputs& tick(uint32_t now, const Inputs& in) {
    in_ = in;
    // watchdog: the scan loop did not run for > STALL_MS -> motor off (FAULT)
    if (ticked_ && since(now, lastTick_) > STALL_MS && o_.en) enterFault(now, "scan stall");
    lastTick_ = now;
    ticked_ = true;
    posMm_ = stepsToMm(in.pos);

    processSensors(now, in);
    // goal beams are debounced in every state (a beam blocked outside PLAY must clear before it counts)
    goal_[0] = beamGoal(0, now, in.goalRobot);
    goal_[1] = beamGoal(1, now, in.goalPlayer);
    button(now, in.btn);

    // unexpected endstop (outside the seek/back-off of homing): stop now
    bool homingSwitch = (state_ == HOMING && phase_ != H_CENTRE);  // clear, seek, back-off
    if (in.home && !homingSwitch && state_ != FAULT && state_ != CAL) enterFault(now, "unexpected endstop");

    switch (state_) {
      case BOOT:
        // every power-on measures the empty table (a USB-only start has the 12 V emitters off, so a stored
        // baseline could be wrong); the learned puck level is kept from NVS
        if (!bootCalDone_) {
          bootCalDone_ = true;
          startCal(now, BOOT);
          bootCal_ = true;
        }
        break;
      case HOMING: homing(now); break;
      case READY:
        if (!in.running && posAt(0.0f) && fanOn_ && elapsed(now, fanStart_, FAN_SOFT_MS)) enter(now, PLAY);
        break;
      case PLAY: play(now); break;
      case GOAL:
        if (elapsed(now, stateT_, GOAL_PAUSE_MS)) {
          if (score_[0] >= set_.to || score_[1] >= set_.to) enter(now, GAME_OVER);
          else enter(now, PLAY);
        }
        break;
      case IDLE:
        if (o_.en && !in.running && (posAt(0.0f) || elapsed(now, stateT_, 3000))) motorOff();
        break;
      case STOP:
        if (o_.en && (!in.running || elapsed(now, stateT_, STOP_TIMEOUT_MS))) motorOff();
        break;
      case CAL:
        cc_.add(sig_);
        if (cc_.n >= CAL_SCANS) {
          Cal old = cal_;
          bool keepP = bootCal_ && calOk_;
          cc_.finish(cal_);
          if (keepP) {
            memcpy(cal_.p, old.p, sizeof(cal_.p));
            cal_.pDone = old.pDone;
          }
          bootCal_ = false;
          calOk_ = true;
          learnStart_ = 0;
          learning_ = false;
          save_ |= SAVE_CAL;
          setEvent("calibration done");
          enter(now, calReturn_);
        }
        break;
      case DIRTEST:
        if (!in.running && (in.pos == mmToSteps(DIRTEST_MM) || elapsed(now, stateT_, 2000))) {
          motorOff();
          setEvent("dirtest done: did the mallet move right (away from the switch)? if not: set dir 1");
          enter(now, STOP);
        }
        break;
      default: break;
    }
    fanUpdate(now);
    led(now);
    o_.dirInv = set_.dirInv;
    return o_;
  }

  // Watchdog helper for the pin layer's timer: true when the scan loop has not ticked for > STALL_MS.
  bool stalled(uint32_t now) const { return ticked_ && since(now, lastTick_) > STALL_MS; }

  // ---- console (115200): one char at a time; one reply per line
  void feed(uint32_t now, char c) {
    if (c == '\r' || c == '\n') {
      if (len_ > 0 || over_) {
        line_[len_] = 0;
        if (over_) setReply("ERR ?");
        else command(now, line_, SRC_CONSOLE);
      }
      memset(line_, 0, sizeof(line_));
      len_ = 0;
      over_ = false;
      return;
    }
    if (len_ >= LINE_MAXLEN) { over_ = true; return; }
    line_[len_++] = c;
  }
  const char* reply() const { return reply_[0] ? reply_ : nullptr; }
  void clearReply() { reply_[0] = 0; }
  const char* event() const { return event_[0] ? event_ : nullptr; }
  void clearEvent() { event_[0] = 0; }
  uint8_t takeSave() { uint8_t b = save_; save_ = 0; return b; }

  // ---- web API (GET). Returns the JSON body; code = HTTP status.
  const char* api(uint32_t now, const char* path, const char* query, int& code) {
    code = 200;
    if (!strcmp(path, "/api/state")) return stateJson();
    if (!strcmp(path, "/api/sensors")) return sensorsJson();
    if (!strcmp(path, "/api/go")) {
      if (!goAllowed()) { code = 409; return "{\"error\":\"busy\"}"; }
      doGo(now);
      return "{\"ok\":true}";
    }
    if (!strcmp(path, "/api/stop")) { doStop(now); return "{\"ok\":true}"; }
    if (!strcmp(path, "/api/cal")) {
      if (!calAllowed()) { code = 409; return "{\"error\":\"busy\"}"; }
      doCal(now);
      return "{\"ok\":true}";
    }
    if (!strcmp(path, "/api/set")) {
      if (!webSet(query)) { code = 400; return "{\"error\":\"bad value\"}"; }
      return "{\"ok\":true}";
    }
    if (!strcmp(path, "/api/bench")) return webBench(now, query, code);
    code = 404;
    return "{\"error\":\"not found\"}";
  }

  // ---- read-only views
  uint8_t state() const { return state_; }
  bool homed() const { return homed_; }
  const Settings& settings() const { return set_; }
  const Cal& cal() const { return cal_; }
  bool calOk() const { return calOk_; }
  const char* wifiPassword() const { return wifi_; }
  const char* fault() const { return fault_; }
  int score(int i) const { return score_[i]; }  // 0 = robot, 1 = player
  float carriageX() const { return posMm_; }
  float threshold(int r, int k) const { return th_[r][k]; }
  float signal(int r, int k) const { return sig_[r][k]; }
  const RowResult& row(int r) const { return rr_[r]; }
  const Defender& defender() const { return defender_; }
  const Outputs& outputs() const { return o_; }
  bool learning() const { return learning_; }

 private:
  // ---------------- sensors
  void processSensors(uint32_t now, const Inputs& in) {
    for (int r = 0; r < 2; r++) {
      for (int k = 0; k < N_CH; k++) {
        sig_[r][k] = signalOf(in.lit[r][k], in.amb[r][k]);
        th_[r][k] = calOk_ ? gk::threshold(cal_.b[r][k], cal_.s[r][k], cal_.p[r][k]) : 1e9f;
        pkUse_[r][k] = (calOk_ && cal_.pDone && cal_.p[r][k] > gk::threshold(cal_.b[r][k], cal_.s[r][k], 0) &&
                        !learning_) ? cal_.p[r][k] : 0.0f;
      }
      rr_[r] = rowCentroid(sig_[r], th_[r], pkUse_[r]);
      ev_[r] = track_[r].update(rr_[r]);
    }
    if (rr_[0].valid || rr_[1].valid) lastValid_ = now;
    // puck level learned during the first P_LEARN_MS of play
    if (learning_) {
      for (int r = 0; r < 2; r++)
        for (int k = 0; k < N_CH; k++)
          if (sig_[r][k] > cal_.p[r][k]) cal_.p[r][k] = sig_[r][k];
      if (elapsed(now, learnStart_, P_LEARN_MS)) {
        learning_ = false;
        cal_.pDone = 1;
        save_ |= SAVE_CAL;
        setEvent("puck level learned");
      }
    }
  }

  // ---------------- button: press = STOP in active states; release < 3 s = GO in passive states; 3 s = CAL
  void button(uint32_t now, bool raw) {
    if (raw != btnRaw_) { btnRaw_ = raw; btnRawT_ = now; }
    if (!btnArmed_ && !raw && !btnStable_ && elapsed(now, btnRawT_, BTN_DEBOUNCE_MS)) btnArmed_ = true;
    if (raw == btnStable_ || !elapsed(now, btnRawT_, BTN_DEBOUNCE_MS)) {
      if (btnStable_ && btnArmed_ && !btnLongDone_ && elapsed(now, btnDownT_, BTN_LONG_MS)) {
        btnLongDone_ = true;
        if (calAllowed()) doCal(now);
      }
      return;
    }
    btnStable_ = raw;
    if (raw) {  // pressed
      btnDownT_ = now;
      btnLongDone_ = false;
      if (!btnArmed_) return;
      btnStopped_ = false;
      if (!goAllowed()) { doStop(now); btnStopped_ = true; }
    } else {  // released
      if (!btnArmed_) { btnArmed_ = true; return; }  // a button held since boot never acts
      if (!btnStopped_ && !btnLongDone_ && goAllowed()) doGo(now);
    }
  }

  // ---------------- states
  bool goAllowed() const { return state_ == BOOT || state_ == STOP || state_ == FAULT || state_ == GAME_OVER; }
  bool calAllowed() const { return goAllowed(); }
  bool benchAllowed() const { return state_ == BOOT || state_ == STOP || state_ == FAULT; }

  void doGo(uint32_t now) {
    if (!goAllowed()) return;
    score_[0] = score_[1] = 0;
    if (state_ == GAME_OVER && homed_ && o_.en) { enter(now, READY); return; }
    afterHome_ = READY;
    startHoming(now);
  }
  void doStop(uint32_t now) {
    if (state_ == FAULT) return;  // already stopped; the fault text stays until GO
    enter(now, STOP);
  }
  void doCal(uint32_t now) {
    if (!calAllowed()) return;
    startCal(now, state_ == BOOT ? BOOT : STOP);
  }
  void startCal(uint32_t now, uint8_t back) {
    bootCal_ = false;  // an explicit calibration also relearns the puck level
    motorOff();
    o_.mode = M_HALT;
    cc_.reset();
    calReturn_ = back;
    enter(now, CAL);
  }
  void startHoming(uint32_t now) {
    setFault(nullptr);
    homed_ = false;
    o_.en = true;
    enter(now, HOMING);
    if (in_.home) {  // already on the switch: release it first, so the trip point is crossed from +x
      phase_ = H_CLEAR;
      homeStart_ = in_.pos;
      moveSteps(in_.pos + mmToSteps(HOME_CLEAR), HOME_SPEED, HOME_ACCEL);
    } else {
      startSeek(now);
    }
  }
  void startSeek(uint32_t now) {
    phase_ = H_SEEK;
    phaseT_ = now;
    homeStart_ = in_.pos;
    moveSteps(in_.pos - mmToSteps(HOME_MAX_TRAVEL), HOME_SPEED, HOME_ACCEL);
  }

  void enter(uint32_t now, uint8_t s) {
    state_ = s;
    stateT_ = now;
    switch (s) {
      case READY:
        defender_.reset();
        moveLimited(0.0f, CENTRE_SPEED, CENTRE_ACCEL);
        break;
      case PLAY:
        defender_.reset();
        lastValid_ = now;
        if (calOk_ && !cal_.pDone && !learning_) {
          learning_ = true;
          learnStart_ = now;
        }
        break;
      case GOAL:
        defender_.reset();
        moveLimited(0.0f, diffVmax(set_.difficulty), diffAmax(set_.difficulty));
        break;
      case GAME_OVER:
        moveLimited(0.0f, CENTRE_SPEED, CENTRE_ACCEL);
        setEvent("game over");
        break;
      case IDLE:
        moveLimited(0.0f, CENTRE_SPEED, CENTRE_ACCEL);
        setEvent("idle: no puck for 60 s");
        break;
      case STOP:
        learning_ = false;
        if (o_.en) o_.mode = M_DECEL;
        else o_.mode = M_HALT;
        break;
      default: break;
    }
  }

  void enterFault(uint32_t now, const char* why) {
    o_.mode = M_HALT;
    motorOff();  // FAULT: driver off at once
    learning_ = false;
    setFault(why);
    char e[48];
    snprintf(e, sizeof(e), "FAULT %s", why);
    setEvent(e);
    state_ = FAULT;
    stateT_ = now;
  }

  void motorOff() {
    o_.en = false;
    homed_ = false;  // the carriage can be moved by hand: home again
  }

  void homing(uint32_t now) {
    switch (phase_) {
      case H_CLEAR:
        if (!in_.home) { startSeek(now); return; }
        if ((!in_.running && in_.pos == homeStart_ + mmToSteps(HOME_CLEAR)) || elapsed(now, stateT_, 1500))
          enterFault(now, "endstop stuck or wire broken");
        return;
      case H_SEEK:
        if (in_.home) {  // switch reached: position = trip point, then back off
          o_.setPosSeq++;
          o_.setPos = mmToSteps(XC_HOME_TRIP);
          o_.mode = M_HALT;
          phase_ = H_BACKOFF;
          phaseT_ = now;
          backoffSent_ = false;
          return;
        }
        if (in_.pos <= homeStart_ - mmToSteps(HOME_MAX_TRAVEL) + 1 ||
            elapsed(now, phaseT_, (uint32_t)(HOME_MAX_TRAVEL / HOME_SPEED * 1000) + 2000)) {
          enterFault(now, "home not found");
        }
        return;
      case H_BACKOFF:
        if (!backoffSent_) {  // the halt + new position is applied before this tick
          backoffSent_ = true;
          moveTo(XC_HOME_TRIP + HOME_BACKOFF, HOME_SPEED, HOME_ACCEL);
          return;
        }
        if (!in_.running && in_.pos == mmToSteps(XC_HOME_TRIP + HOME_BACKOFF)) {
          if (in_.home) { enterFault(now, "endstop stuck or wire broken"); return; }
          homed_ = true;
          phase_ = H_CENTRE;
          moveLimited(0.0f, CENTRE_SPEED, CENTRE_ACCEL);
        } else if (elapsed(now, phaseT_, 1500)) {
          enterFault(now, "home back-off timeout");
        }
        return;
      case H_CENTRE:
        if (!in_.running && posAt(0.0f)) {
          if (afterHome_ == BENCH) {
            state_ = BENCH;
            stateT_ = now;
            benchFan_ = 0;
            setEvent("homed");
          } else {
            enter(now, READY);
          }
        }
        return;
    }
  }

  void play(uint32_t now) {
    // goals: a beam broken >= GOAL_LOW_MS after it was clear >= GOAL_REARM_MS
    for (int i = 0; i < 2; i++) {
      if (goal_[i]) {
        score_[i == 0 ? 1 : 0]++;  // a puck in the robot's goal scores for the player
        char e[40];
        snprintf(e, sizeof(e), "goal: robot %d player %d", score_[0], score_[1]);
        setEvent(e);
        enter(now, GOAL);
        return;
      }
    }
    if (elapsed(now, lastValid_, IDLE_MS)) { enter(now, IDLE); return; }
    defender_.update(now, ev_[0], rr_[0].x, ev_[1], rr_[1].x, rr_[1].valid, rr_[1].x, diffDelay(set_.difficulty));
    moveLimited(defender_.x(), diffVmax(set_.difficulty), diffAmax(set_.difficulty) * defender_.aScale());
  }

 public:
  // Goal beam debounce, also run outside PLAY so a blocked beam has to clear before it counts.
  bool beamGoal(int i, uint32_t now, bool low) {
    if (low != beamLow_[i]) { beamLow_[i] = low; beamT_[i] = now; }
    if (!low) {
      if (elapsed(now, beamT_[i], GOAL_REARM_MS)) beamArmed_[i] = true;
      return false;
    }
    if (beamArmed_[i] && elapsed(now, beamT_[i], GOAL_LOW_MS)) {
      beamArmed_[i] = false;
      return true;
    }
    return false;
  }

 private:
  bool posAt(float mm) const { return in_.pos == mmToSteps(mm); }

  void moveSteps(int32_t target, float v, float a) {
    o_.mode = M_MOVE;
    o_.target = target;
    o_.speedHz = (uint32_t)lroundf(v * STEPS_PER_MM);
    o_.accel = (uint32_t)lroundf(a * STEPS_PER_MM);
  }
  // Homing back-off only (below the soft limit); every other move goes through moveLimited().
  void moveTo(float mm, float v, float a) { moveSteps(mmToSteps(clampf(mm, XC_HOME_TRIP, XC_MAX)), v, a); }
  void moveLimited(float x, float v, float a) {
    Move m;
    if (limitMove(homed_, x, v, a, m)) moveSteps(mmToSteps(m.x), m.v, m.a);
  }

  void fanUpdate(uint32_t now) {
    float want = 0;
    if (state_ == READY || state_ == PLAY || state_ == GOAL) want = set_.fan;
    else if (state_ == BENCH) want = benchFan_;
    if (want <= 0) {
      fanOn_ = false;
      o_.fanDuty = 0;
      return;
    }
    if (!fanOn_) { fanOn_ = true; fanStart_ = now; }
    uint32_t t = since(now, fanStart_);
    float f = t >= FAN_SOFT_MS ? 1.0f : (float)t / FAN_SOFT_MS;
    o_.fanDuty = fanDutyOf(want * f);
  }

  void led(uint32_t now) {
    uint8_t r = 0, g = 0, b = 0;
    bool blink = (now / 250) & 1;
    switch (state_) {
      case BOOT: r = g = b = wifi_[0] ? 40 : (blink ? 255 : 0); break;  // white blink: no Wi-Fi password yet
      case HOMING: b = 255; break;
      case READY: case PLAY: g = 255; break;
      case GOAL: r = g = 255; break;
      case GAME_OVER: r = b = 255; break;
      case IDLE: g = 60; break;
      case STOP: r = g = b = 40; break;
      case FAULT: r = blink ? 255 : 0; break;
      case CAL: g = b = 255; break;
      case BENCH: case DIRTEST: b = 120; r = 60; break;
    }
    o_.r = r;
    o_.g = g;
    o_.b = b;
  }

  // ---------------- console
  void setReply(const char* s) { snprintf(reply_, sizeof(reply_), "%s", s); }
  void setEvent(const char* s) { snprintf(event_, sizeof(event_), "%s", s); }
  void setFault(const char* s) { snprintf(fault_, sizeof(fault_), "%s", s ? s : ""); }

  static bool wifiOk(const char* p) {
    size_t n = strlen(p);
    if (n < 8 || n > 63) return false;
    for (size_t i = 0; i < n; i++)
      if (p[i] < 0x20 || p[i] > 0x7e) return false;
    return true;
  }

  void command(uint32_t now, char* line, Src src) {
    (void)src;
    if (!strncmp(line, "wifi ", 5)) {  // the password is the rest of the line (may contain spaces)
      const char* arg = line + 5;
      if (!strcmp(arg, "reset")) {
        memset(wifi_, 0, sizeof(wifi_));
        save_ |= SAVE_WIFI;
        return setReply("OK wifi cleared: access point off");
      }
      if (!wifiOk(arg)) return setReply("ERR wifi password must be 8-63 printable characters");
      strcpy(wifi_, arg);
      save_ |= SAVE_WIFI;
      return setReply("OK wifi password stored");  // never echoed
    }
    char* tok[4] = {nullptr};
    int n = 0;
    for (char* p = strtok(line, " "); p; p = strtok(nullptr, " ")) {
      if (n == 4) return setReply("ERR ?");
      tok[n++] = p;
    }
    if (n == 0) return;
    const char* c = tok[0];
    if (!strcmp(c, "help") && n == 1)
      return setReply("help state go stop home move <x> fan <duty> scan cal dirtest set <name> <v> wifi <pw>|reset");
    if (!strcmp(c, "state") && n == 1) return stateLine();
    if (!strcmp(c, "go") && n == 1) {
      if (!goAllowed()) return setReply("ERR busy");
      doGo(now);
      return setReply("OK");
    }
    if (!strcmp(c, "stop") && n == 1) { doStop(now); return setReply("OK"); }
    if (!strcmp(c, "cal") && n == 1) {
      if (!calAllowed()) return setReply("ERR busy");
      doCal(now);
      return setReply("OK calibrating: keep the playfield empty");
    }
    if (!strcmp(c, "home") && n == 1) {
      if (!benchAllowed()) return setReply("ERR busy");
      afterHome_ = BENCH;
      startHoming(now);
      return setReply("OK homing");
    }
    if (!strcmp(c, "dirtest") && n == 1) {
      if (!benchAllowed()) return setReply("ERR busy");
      if (in_.home) return setReply("ERR endstop pressed");
      setFault(nullptr);
      homed_ = false;
      o_.en = true;
      o_.setPosSeq++;
      o_.setPos = 0;
      moveSteps(mmToSteps(DIRTEST_MM), DIRTEST_SPEED, HOME_ACCEL);
      state_ = DIRTEST;
      stateT_ = now;
      return setReply("OK moving +5 mm");
    }
    if (!strcmp(c, "move") && n == 2) {
      float x;
      if (!parseMm(tok[1], x)) return setReply("ERR range");
      if (state_ != BENCH) return setReply(homed_ ? "ERR busy" : "ERR not homed");
      Move m;
      if (!limitMove(homed_, x, CENTRE_SPEED, CENTRE_ACCEL, m)) return setReply("ERR not homed");
      moveSteps(mmToSteps(m.x), m.v, m.a);
      char r[32];
      snprintf(r, sizeof(r), "OK move %.2f", (double)m.x);
      return setReply(r);
    }
    if (!strcmp(c, "fan") && n == 2) {
      int32_t v;
      if (!parseInt(tok[1], v) || (v != 0 && (v < FAN_MIN || v > FAN_MAX_DUTY))) return setReply("ERR range");
      if (v) { set_.fan = (uint8_t)v; save_ |= SAVE_SET; }
      if (state_ == BENCH) benchFan_ = (uint8_t)v;
      return setReply("OK");
    }
    if (!strcmp(c, "scan") && n == 1) return scanLine();
    if (!strcmp(c, "set") && n == 3) {
      int32_t v;
      if (!parseInt(tok[2], v)) return setReply("ERR range");
      Settings s = set_;
      if (!strcmp(tok[1], "difficulty")) s.difficulty = (uint8_t)(v >= 0 && v <= 255 ? v : 0);
      else if (!strcmp(tok[1], "fan")) s.fan = (uint8_t)(v >= 0 && v <= 255 ? v : 0);
      else if (!strcmp(tok[1], "to")) s.to = (uint8_t)(v >= 0 && v <= 255 ? v : 0);
      else if (!strcmp(tok[1], "dir")) s.dirInv = (uint8_t)(v >= 0 && v <= 255 ? v : 9);
      else return setReply("ERR ?");
      if (!settingsValid(s)) return setReply("ERR range");
      if (s.dirInv != set_.dirInv && !benchAllowed()) return setReply("ERR busy");
      set_ = s;
      save_ |= SAVE_SET;
      return setReply("OK");
    }
    static const char* const KNOWN[] = {"help", "state", "go", "stop", "cal", "home", "dirtest", "move", "fan",
                                        "scan", "set", "wifi"};
    for (const char* k : KNOWN)
      if (!strcmp(c, k)) return setReply("ERR range");  // known command, wrong argument count
    setReply("ERR ?");
  }

  void stateLine() {
    snprintf(reply_, sizeof(reply_),
             "state %s homed %d x %.1f robot %d player %d to %d difficulty %d fan %d dir %d cal %d wifi %s fault %s",
             stateName(state_), homed_ ? 1 : 0, (double)posMm_, score_[0], score_[1], set_.to, set_.difficulty,
             set_.fan, set_.dirInv, calOk_ ? (cal_.pDone ? 2 : 1) : 0, wifi_[0] ? "set" : "unset",
             fault_[0] ? fault_ : "-");
  }

  void scanLine() {
    int p = snprintf(reply_, sizeof(reply_), "scan signal/threshold mV");
    for (int r = 0; r < 2 && p < (int)sizeof(reply_); r++) {
      p += snprintf(reply_ + p, sizeof(reply_) - p, " %c:", r ? 'B' : 'A');
      for (int k = 0; k < N_CH && p < (int)sizeof(reply_); k++)
        p += snprintf(reply_ + p, sizeof(reply_) - p, " %d/%d", (int)sig_[r][k],
                      calOk_ ? (int)th_[r][k] : -1);
    }
  }

  // ---------------- web
  bool webSet(const char* q) {
    if (!q || !*q) return false;
    Settings s = set_;
    char buf[64];
    size_t n = strlen(q);
    if (n >= sizeof(buf)) return false;
    memcpy(buf, q, n + 1);
    int seen = 0;
    for (char* save = nullptr, *kv = strtok_r(buf, "&", &save); kv; kv = strtok_r(nullptr, "&", &save)) {
      char* eq = strchr(kv, '=');
      if (!eq) return false;
      *eq = 0;
      int32_t v;
      if (!parseInt(eq + 1, v) || v < 0 || v > 255) return false;
      if (!strcmp(kv, "difficulty")) s.difficulty = (uint8_t)v;
      else if (!strcmp(kv, "fan")) s.fan = (uint8_t)v;
      else if (!strcmp(kv, "to")) s.to = (uint8_t)v;
      else return false;
      seen++;
    }
    if (!seen || !settingsValid(s)) return false;
    set_ = s;
    save_ |= SAVE_SET;
    return true;
  }

  // First-start bench commands from the page (the table runs on 12 V then, without USB):
  // c=dirtest | c=home | c=move&x=<mm> | c=fan&duty=<0|20..80>. Same rules as the console commands.
  const char* webBench(uint32_t now, const char* q, int& code) {
    char buf[64], c[10] = "", x[12] = "", d[8] = "";
    size_t n = q ? strlen(q) : 0;
    code = 400;
    if (!n || n >= sizeof(buf)) return "{\"error\":\"bad value\"}";
    memcpy(buf, q, n + 1);
    for (char* save = nullptr, *kv = strtok_r(buf, "&", &save); kv; kv = strtok_r(nullptr, "&", &save)) {
      char* eq = strchr(kv, '=');
      if (!eq) return "{\"error\":\"bad value\"}";
      *eq++ = 0;
      char* dst = !strcmp(kv, "c") ? c : !strcmp(kv, "x") ? x : !strcmp(kv, "duty") ? d : nullptr;
      size_t cap = dst == c ? sizeof(c) : dst == x ? sizeof(x) : sizeof(d);
      if (!dst || dst[0] || strlen(eq) >= cap || strchr(eq, ' ')) return "{\"error\":\"bad value\"}";
      strcpy(dst, eq);
    }
    char line[32];
    if (!strcmp(c, "dirtest") && !x[0] && !d[0]) strcpy(line, "dirtest");
    else if (!strcmp(c, "home") && !x[0] && !d[0]) strcpy(line, "home");
    else if (!strcmp(c, "move") && x[0] && !d[0]) snprintf(line, sizeof(line), "move %s", x);
    else if (!strcmp(c, "fan") && d[0] && !x[0]) snprintf(line, sizeof(line), "fan %s", d);
    else return "{\"error\":\"bad value\"}";
    reply_[0] = 0;
    command(now, line, SRC_WEB);
    code = !strncmp(reply_, "OK", 2) ? 200 : !strcmp(reply_, "ERR range") ? 400 : 409;
    snprintf(json_, sizeof(json_), "{\"reply\":\"%s\"}", reply_);
    reply_[0] = 0;
    return json_;
  }

  const char* stateJson() {
    const Prediction& p = defender_.lastPrediction();
    char pred[16];
    if (p.ok) snprintf(pred, sizeof(pred), "%.1f", (double)p.xHit);
    else strcpy(pred, "null");
    const char* msg = state_ == CAL ? "calibrating: keep the playfield empty"
                      : !calOk_    ? "not calibrated"
                      : (state_ == PLAY && defender_.stuck()) ? "puck stuck: push it back by hand"
                      : learning_ ? "learning the puck level"
                                  : "";
    snprintf(json_, sizeof(json_),
             "{\"state\":\"%s\",\"homed\":%d,\"x\":%.1f,\"target\":%.1f,\"pred\":%s,\"robot\":%d,\"player\":%d,"
             "\"to\":%d,\"difficulty\":%d,\"fan\":%d,\"fault\":\"%s\",\"msg\":\"%s\"}",
             stateName(state_), homed_ ? 1 : 0, (double)posMm_, (double)stepsToMm(o_.target), pred, score_[0],
             score_[1], set_.to, set_.difficulty, set_.fan, fault_, msg);
    return json_;
  }

  const char* sensorsJson() {
    int p = snprintf(json_, sizeof(json_), "{");
    for (int r = 0; r < 2; r++) {
      p += snprintf(json_ + p, sizeof(json_) - p, "%s\"%c\":[", r ? "," : "", r ? 'b' : 'a');
      for (int k = 0; k < N_CH; k++) p += snprintf(json_ + p, sizeof(json_) - p, "%s%d", k ? "," : "", (int)sig_[r][k]);
      p += snprintf(json_ + p, sizeof(json_) - p, "],\"t%c\":[", r ? 'b' : 'a');
      for (int k = 0; k < N_CH; k++)
        p += snprintf(json_ + p, sizeof(json_) - p, "%s%d", k ? "," : "", calOk_ ? (int)th_[r][k] : -1);
      p += snprintf(json_ + p, sizeof(json_) - p, "]");
      if (rr_[r].valid) p += snprintf(json_ + p, sizeof(json_) - p, ",\"x%c\":%.1f", r ? 'b' : 'a', (double)rr_[r].x);
      else p += snprintf(json_ + p, sizeof(json_) - p, ",\"x%c\":null", r ? 'b' : 'a');
    }
    snprintf(json_ + p, sizeof(json_) - p, "}");
    return json_;
  }

  // ---------------- data
  uint8_t state_ = BOOT, phase_ = H_SEEK, afterHome_ = READY, calReturn_ = BOOT;
  uint32_t stateT_ = 0, phaseT_ = 0, lastTick_ = 0, lastValid_ = 0, learnStart_ = 0, fanStart_ = 0;
  bool ticked_ = false, homed_ = false, calOk_ = false, bootCalDone_ = false, bootCal_ = false, learning_ = false;
  bool fanOn_ = false;
  bool backoffSent_ = false;
  int32_t homeStart_ = 0;
  float posMm_ = 0;
  uint8_t benchFan_ = 0, save_ = 0;
  int score_[2] = {0, 0};
  bool beamLow_[2] = {false, false}, beamArmed_[2] = {false, false};
  uint32_t beamT_[2] = {0, 0};
  bool btnRaw_ = false, btnStable_ = false, btnArmed_ = false, btnLongDone_ = false, btnStopped_ = false;
  uint32_t btnRawT_ = 0, btnDownT_ = 0;
  Settings set_;
  Cal cal_;
  CalCollector cc_;
  Inputs in_;
  Outputs o_;
  Defender defender_;
  RowTrack track_[2];
  RowResult rr_[2];
  bool ev_[2] = {false, false}, goal_[2] = {false, false};
  float sig_[2][N_CH] = {{0}}, th_[2][N_CH] = {{0}}, pkUse_[2][N_CH] = {{0}};
  char line_[LINE_MAXLEN + 1] = {0};
  uint8_t len_ = 0;
  bool over_ = false;
  char reply_[400] = {0};
  char event_[100] = {0};
  char fault_[40] = {0};
  char wifi_[64] = {0};
  char json_[640] = {0};
};

}  // namespace gk

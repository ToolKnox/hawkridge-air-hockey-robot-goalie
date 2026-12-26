// Host unit tests for the air-hockey goalie logic (goalie_logic.h). Native g++, no board.
// Copyright (c) 2026 Hawkridge. MIT licence, see firmware/LICENSE.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "goalie_logic.h"

static int checks = 0, fails = 0;
#define CHECK(c)                                                         \
  do {                                                                   \
    checks++;                                                            \
    if (!(c)) {                                                          \
      fails++;                                                           \
      printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c);                 \
    }                                                                    \
  } while (0)
#define NEAR(a, b, e) CHECK(fabs((double)(a) - (double)(b)) <= (e))
// each argument is evaluated once (console commands have side effects)
static void textCheck(int kind, const char* a, const char* b, int line, const char* ex) {
  checks++;
  const char* s = a ? a : "(null)";
  bool ok = kind == 0 ? strcmp(s, b) == 0 : kind == 1 ? strstr(s, b) != nullptr : strstr(s, b) == nullptr;
  if (!ok) {
    fails++;
    printf("FAIL %s:%d %s -> \"%s\" (%s \"%s\")\n", __FILE__, line, ex, s, kind == 0 ? "want" : kind == 1 ? "missing" : "unwanted", b);
  }
}
#define STREQ(a, b) textCheck(0, (a), (b), __LINE__, #a)
#define HAS(a, b) textCheck(1, (a), (b), __LINE__, #a)
#define HASNOT(a, b) textCheck(2, (a), (b), __LINE__, #a)

using namespace gk;

// ------------------------------------------------------------------------------------------------------------
// Simulated table: carriage (FastAccelStepper-like trapezoid), endstop, puck, sensors, beams, button.
struct Puck {
  bool on = false;
  double x = 0, y = 0, vx = 0, vy = 0;  // mm, mm/ms
  bool crossed = false;
  double xCross = 0;
  double malletAtCross = 0;
};

struct Rig {
  Goalie g;
  Inputs in;
  Outputs out;
  uint32_t now;
  double pos = 0, vel = 0;  // steps, steps/s
  double xTrue;             // real carriage centre (mm)
  double trip = XC_HOME_TRIP, hardStop = -99.7;
  bool switchMissing = false, switchStuck = false, latchOnTrip = false, latched = false;
  uint16_t seq = 0;
  bool enSeen = false;
  Puck puck;
  uint32_t scanNo = 0;
  bool calNoise = true;
  double maxV = 0;  // mm/s seen

  explicit Rig(uint32_t t0 = 1000, double x0 = 30.0, bool autoCal = true) : now(t0), xTrue(x0) {
    g.begin(now);
    if (autoCal) {
      for (int i = 0; i < CAL_SCANS + 5; i++) step();
    }
  }

  void sensors() {
    scanNo++;
    for (int r = 0; r < 2; r++) {
      double ry = r ? ROW_B_Y : ROW_A_Y;
      for (int k = 0; k < N_CH; k++) {
        int n = calNoise ? ((scanNo & 1) ? 2 : -2) : 0;
        double lvl = 50 + n;
        if (puck.on && fabs(puck.y - ry) <= 12) {
          double dx = (puck.x - TC_X[k]) / 15.0;
          lvl += 400 * exp(-dx * dx);
        }
        in.amb[r][k] = 100;
        in.lit[r][k] = (uint16_t)(100 + lvl);
      }
    }
  }

  void physics(double dtMs) {
    if (out.setPosSeq != seq) {  // forceStopAndNewPosition
      seq = out.setPosSeq;
      pos = out.setPos;
      vel = 0;
    }
    if (!out.en) {
      vel = 0;
    } else if (out.mode == M_HALT) {
      vel = 0;
    } else {
      double dt = dtMs / 1000.0, a = out.accel, vmax = out.speedHz, before = pos;
      if (out.mode == M_DECEL) {
        double dv = a * dt;
        vel = fabs(vel) <= dv ? 0 : vel - (vel > 0 ? dv : -dv);
      } else if (out.mode == M_MOVE) {
        double d = out.target - pos;
        double vdes = (d > 0 ? 1 : -1) * fmin(vmax, sqrt(2 * a * fabs(d)));
        if (fabs(d) < 0.5) vdes = 0;
        double dv = a * dt;
        if (fabs(vdes - vel) <= dv) vel = vdes;
        else vel += vdes > vel ? dv : -dv;
      }
      pos += vel * dt;
      if (out.mode == M_MOVE && ((before - out.target) * (pos - out.target) <= 0) && fabs(vel) * dt >= fabs(pos - before) * 0.0) {
        if ((before < out.target && pos >= out.target) || (before > out.target && pos <= out.target)) {
          pos = out.target;
          vel = 0;
        }
      }
      double dx = (pos - before) / STEPS_PER_MM;
      xTrue += dx;
      if (xTrue < hardStop) xTrue = hardStop;  // belt skips at the hard stop
      if (xTrue > 99.7) xTrue = 99.7;
      if (fabs(vel) / STEPS_PER_MM > maxV) maxV = fabs(vel) / STEPS_PER_MM;
    }
  }

  void movePuck(double dtMs) {
    if (!puck.on) return;
    puck.x += puck.vx * dtMs;
    puck.y += puck.vy * dtMs;
    for (int i = 0; i < 4; i++) {
      if (puck.x > X_FOLD) puck.x = 2 * X_FOLD - puck.x, puck.vx = -puck.vx;
      if (puck.x < -X_FOLD) puck.x = -2 * X_FOLD - puck.x, puck.vx = -puck.vx;
    }
    if (!puck.crossed && puck.y <= Y_TARGET) {
      puck.crossed = true;
      puck.xCross = puck.x;
      puck.malletAtCross = xTrue;
      puck.on = false;
    }
  }

  const Outputs& step(uint32_t dt = SCAN_MS) {
    physics(dt);
    movePuck(dt);
    now += dt;
    sensors();
    in.home = switchStuck || latched || (!switchMissing && xTrue <= trip + 1e-9);
    if (in.home && latchOnTrip) latched = true;
    in.pos = (int32_t)lround(pos);
    in.running = out.en && out.mode != M_HALT && (fabs(vel) > 0 || (out.mode == M_MOVE && in.pos != out.target));
    out = g.tick(now, in);
    if (out.en) enSeen = true;
    return out;
  }
  void run(uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += SCAN_MS) step();
  }
  // run until the state is reached (max ms); true when reached
  bool until(uint8_t s, uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += SCAN_MS) {
      if (g.state() == s) return true;
      step();
    }
    return g.state() == s;
  }
  const char* cmd(const char* line) {
    g.clearReply();
    for (const char* p = line; *p; p++) g.feed(now, *p);
    g.feed(now, '\n');
    return g.reply();
  }
  const char* api(const char* path, const char* q, int& code) { return g.api(now, path, q, code); }
  bool toPlay() {
    cmd("go");
    return until(PLAY, 12000);
  }
};

// ------------------------------------------------------------------------------------------------------------
static void test_signal_threshold() {
  CHECK(signalOf(500, 100) == 400);
  CHECK(signalOf(100, 500) == 0);  // ambient above lit: clamped at 0
  CHECK(signalOf(100, 100) == 0);
  // p not learned: b + max(6 s, 30)
  NEAR(threshold(50, 2, 0), 80, 1e-4);
  NEAR(threshold(50, 10, 0), 110, 1e-4);
  // p learned: b + max(6 s, 0.35 (p - b))
  NEAR(threshold(50, 2, 450), 50 + 0.35 * 400, 1e-3);
  NEAR(threshold(50, 30, 150), 50 + 180, 1e-3);  // p - b < 6 s: noise term wins (p counts as not learned)
  NEAR(threshold(50, 20, 200), 50 + 120, 1e-3);   // 6 s = 120 > 0.35 x 150 = 52.5
}

static void test_fold_predict() {
  NEAR(foldX(0), 0, 1e-4);
  NEAR(foldX(100), 100, 1e-4);
  NEAR(foldX(122.4f), 122.4, 1e-4);
  NEAR(foldX(150), 94.8, 1e-3);     // one bounce on the right
  NEAR(foldX(-150), -94.8, 1e-3);   // one bounce on the left
  NEAR(foldX(400), -89.6, 1e-3);    // two bounces (right, then left): 400 -> 244.8 - 155.2 ...
  NEAR(foldX(-400), 89.6, 1e-3);
  NEAR(foldX(500), 10.4, 1e-3);     // three bounces
  NEAR(foldX(-500), -10.4, 1e-3);
  NEAR(foldX(244.8f), 0, 1e-3);
  // straight shot: x 0 -> 10 over 125 mm in 100 ms
  Prediction p = predict(0, ROW_A_Y, 1000, 10, ROW_B_Y, 1100);
  CHECK(p.ok);
  NEAR(p.xFree, 10 + (10.0 / 125.0) * 84.8, 1e-3);
  NEAR(p.xHit, p.xFree, 1e-4);
  NEAR(p.target, p.xHit, 1e-4);
  CHECK(p.dtArrive == 67);  // 84.8 mm at 1.25 mm/ms
  // one bounce right: x 100 -> 140 between the rows
  p = predict(100, ROW_A_Y, 0, 140 > X_FOLD ? 120 : 120, ROW_B_Y, 100);
  CHECK(p.ok);
  NEAR(p.xFree, 120 + 20.0 / 125.0 * 84.8, 1e-3);
  NEAR(p.xHit, 2 * X_FOLD - p.xFree, 1e-3);
  NEAR(p.target, XC_MAX, 1e-4);  // clamped
  // one bounce left
  p = predict(-100, ROW_A_Y, 0, -120, ROW_B_Y, 100);
  NEAR(p.xHit, -2 * X_FOLD - (-120 - 20.0 / 125.0 * 84.8), 1e-3);
  NEAR(p.target, XC_MIN, 1e-4);
  // two and three bounces: steep shots
  p = predict(0, ROW_A_Y, 0, 250, ROW_B_Y, 100);  // free x = 250 + 2 x 84.8 = 419.6
  NEAR(p.xFree, 419.6, 1e-2);
  NEAR(p.xHit, foldX(419.6f), 1e-3);
  NEAR(p.xHit, -70.0, 1e-2);  // 419.6 - 489.6 = -70 (two bounces: right then left)
  p = predict(0, ROW_A_Y, 0, -250, ROW_B_Y, 100);
  NEAR(p.xHit, 70.0, 1e-2);
  p = predict(0, ROW_A_Y, 0, 300, ROW_B_Y, 100);  // free 300 + 203.52 = 503.52 -> three bounces
  NEAR(p.xHit, foldX(503.52f), 1e-3);
  NEAR(p.xHit, 13.92, 1e-2);
  p = predict(0, ROW_A_Y, 0, -300, ROW_B_Y, 100);
  NEAR(p.xHit, -13.92, 1e-2);
  // rejections: vy = 0 (same row), same time, going away
  CHECK(!predict(0, ROW_B_Y, 0, 10, ROW_B_Y, 100).ok);
  CHECK(!predict(0, ROW_A_Y, 100, 10, ROW_B_Y, 100).ok);
  CHECK(!predict(0, ROW_B_Y, 0, 10, ROW_A_Y, 100).ok);
  CHECK(!predict(0, ROW_A_Y, 200, 10, ROW_B_Y, 100).ok);  // B before A in time
  // target clamping inside the soft limits
  p = predict(0, ROW_A_Y, 0, 110, ROW_B_Y, 100);
  CHECK(p.target <= XC_MAX && p.target >= XC_MIN);
}

static void test_centroid() {
  float th[N_CH], pk[N_CH], s[N_CH];
  for (int k = 0; k < N_CH; k++) th[k] = 80, pk[k] = 0, s[k] = 50;
  RowResult r = rowCentroid(s, th, pk);
  CHECK(!r.valid && r.n == 0);
  s[3] = 180;  // one channel
  r = rowCentroid(s, th, pk);
  CHECK(r.valid && r.n == 1);
  NEAR(r.x, TC_X[3], 1e-4);
  s[4] = 180;  // two equal channels: midpoint
  r = rowCentroid(s, th, pk);
  CHECK(r.valid && r.n == 2);
  NEAR(r.x, (TC_X[3] + TC_X[4]) / 2, 1e-4);
  s[5] = 120;  // three, weighted by (s - t)
  r = rowCentroid(s, th, pk);
  CHECK(r.valid && r.n == 3);
  NEAR(r.x, (100 * TC_X[3] + 100 * TC_X[4] + 40 * TC_X[5]) / 240.0, 1e-3);
  s[6] = 90;  // four
  r = rowCentroid(s, th, pk);
  CHECK(r.valid && r.n == 4);
  s[2] = 90;  // five: hand or mallet
  r = rowCentroid(s, th, pk);
  CHECK(!r.valid && r.tooMany && r.n == 5);
  for (int k = 0; k < N_CH; k++) s[k] = 50;
  s[1] = 150, s[5] = 150;  // two separate blobs
  r = rowCentroid(s, th, pk);
  CHECK(!r.valid && r.split);
  for (int k = 0; k < N_CH; k++) s[k] = 50;
  s[0] = 200;  // edge channels
  r = rowCentroid(s, th, pk);
  CHECK(r.valid);
  NEAR(r.x, -114.3, 1e-3);
  s[0] = 50, s[11] = 200;
  r = rowCentroid(s, th, pk);
  CHECK(r.valid);
  NEAR(r.x, 114.3, 1e-3);
  // exactly at the threshold is not above it (and does not count towards the 4-channel limit)
  s[11] = 80;
  CHECK(!rowCentroid(s, th, pk).valid);
  s[11] = 50;
  s[3] = s[4] = s[5] = s[6] = 180;
  s[7] = 80;
  r = rowCentroid(s, th, pk);
  CHECK(r.valid && r.n == 4);
  for (int k = 0; k < N_CH; k++) s[k] = 50;
  // level above 1.6 p (learned) = hand/mallet: ignored
  for (int k = 0; k < N_CH; k++) pk[k] = 300;
  s[11] = 470;
  CHECK(rowCentroid(s, th, pk).valid);
  s[11] = 490;
  r = rowCentroid(s, th, pk);
  CHECK(!r.valid && r.tooHigh);
  pk[11] = 0;  // not learned: no level check
  CHECK(rowCentroid(s, th, pk).valid);
}

static void test_row_track() {
  RowTrack t;
  RowResult v, nv;
  v.valid = true;
  CHECK(t.update(v));    // first sight after boot counts
  CHECK(!t.update(v));   // still there
  CHECK(!t.update(nv));
  CHECK(!t.update(nv));
  CHECK(!t.update(v));   // only 2 empty scans: no new event
  CHECK(!t.update(nv));
  CHECK(!t.update(nv));
  CHECK(!t.update(nv));
  CHECK(t.update(v));    // 3 empty scans: arrival
}

static void test_defender() {
  // A then B within 400 ms: prediction, applied after the reaction delay
  Defender d;
  uint32_t t = 5000;
  d.update(t, true, -20, false, 0, false, 0, 0);
  CHECK(d.x() == 0);
  d.update(t + 50, false, 0, true, 10, true, 10, 0);
  Prediction p = predict(-20, ROW_A_Y, t, 10, ROW_B_Y, t + 50);
  NEAR(d.x(), p.target, 1e-4);
  CHECK(d.aScale() == 1.0f);
  NEAR(d.lastPrediction().xHit, p.xHit, 1e-4);
  // hold until arrival + HOLD_AFTER_MS, then centre
  uint32_t end = t + 50 + p.dtArrive + HOLD_AFTER_MS;
  d.update(end - 1, false, 0, false, 0, false, 0, 0);
  NEAR(d.x(), p.target, 1e-4);
  d.update(end, false, 0, false, 0, false, 0, 0);
  CHECK(d.x() == 0);

  // pairing window: B 401 ms after A is not paired
  d.reset();
  d.update(t, true, 30, false, 0, false, 0, 0);
  d.update(t + 401, false, 0, true, 40, false, 0, 0);
  CHECK(!d.lastPrediction().ok);
  d.reset();
  d.update(t, true, 30, false, 0, false, 0, 0);
  d.update(t + 400, false, 0, true, 40, false, 0, 0);
  CHECK(d.lastPrediction().ok);

  // A only: after 60 ms a straight-line guess at half acceleration
  d.reset();
  d.update(t, true, 50, false, 0, false, 0, 0);
  d.update(t + 59, false, 0, false, 0, false, 0, 0);
  CHECK(d.x() == 0);
  d.update(t + 60, false, 0, false, 0, false, 0, 0);
  NEAR(d.x(), 50, 1e-4);
  CHECK(d.aScale() == 0.5f);
  d.reset();
  d.update(t, true, 130, false, 0, false, 0, 0);
  d.update(t + 60, false, 0, false, 0, false, 0, 0);
  NEAR(d.x(), XC_MAX, 1e-4);  // clamped
  // guess expires: A + 400 + 500 ms -> centre
  d.update(t + PAIR_MS + HOLD_AFTER_MS - 1, false, 0, false, 0, false, 0, 0);
  NEAR(d.x(), XC_MAX, 1e-4);
  d.update(t + PAIR_MS + HOLD_AFTER_MS, false, 0, false, 0, false, 0, 0);
  CHECK(d.x() == 0);

  // B then A: going away -> centre, no guess
  d.reset();
  d.update(t, true, 60, false, 0, false, 0, 0);
  d.update(t + 60, false, 0, false, 0, false, 0, 0);
  NEAR(d.x(), 60, 1e-4);
  d.update(t + 2000, false, 0, true, 60, false, 0, 0);
  d.update(t + 2100, true, 50, false, 0, false, 0, 0);
  CHECK(d.x() == 0);
  d.update(t + 2200, false, 0, false, 0, false, 0, 0);
  CHECK(d.x() == 0);  // no guess after a going-away A

  // reaction delay: decisions apply after the delay
  d.reset();
  d.update(t, true, -20, false, 0, false, 0, 120);
  d.update(t + 50, false, 0, true, 10, false, 0, 120);
  CHECK(d.x() == 0);
  d.update(t + 169, false, 0, false, 0, false, 0, 120);
  CHECK(d.x() == 0);
  d.update(t + 170, false, 0, false, 0, false, 0, 120);
  NEAR(d.x(), predict(-20, ROW_A_Y, t, 10, ROW_B_Y, t + 50).target, 1e-4);

  // slow puck on row B: same x > 2 s -> stay in front of it; |x| >= 75 -> centre; stuck after 5 s
  d.reset();
  for (uint32_t k = 0; k <= 2000; k += 2) d.update(t + k, false, 0, k == 0, 40, true, 40 + (k % 4 ? 2 : -2), 0);
  CHECK(d.x() == 0 && !d.stuck());
  d.update(t + 2002, false, 0, false, 0, true, 41, 0);
  NEAR(d.x(), 40 - 2, 2.01);
  for (uint32_t k = 2004; k <= 5000; k += 2) d.update(t + k, false, 0, false, 0, true, 40, 0);
  CHECK(!d.stuck());
  d.update(t + 5002, false, 0, false, 0, true, 40, 0);
  CHECK(d.stuck());
  d.update(t + 5004, false, 0, false, 0, false, 0, 0);  // puck taken away
  CHECK(d.x() == 0 && !d.stuck());
  d.reset();
  for (uint32_t k = 0; k <= 2002; k += 2) d.update(t + k, false, 0, false, 0, true, 80, 0);
  CHECK(d.x() == 0);  // beyond 75 mm: stays centred
  d.reset();
  for (uint32_t k = 0; k <= 2002; k += 2) d.update(t + k, false, 0, false, 0, true, -74, 0);
  NEAR(d.x(), -74, 1e-4);
  // moving more than 6 mm restarts the 2 s
  d.reset();
  for (uint32_t k = 0; k <= 1500; k += 2) d.update(t + k, false, 0, false, 0, true, 10, 0);
  for (uint32_t k = 1502; k <= 3000; k += 2) d.update(t + k, false, 0, false, 0, true, 17, 0);
  CHECK(d.x() == 0);
}

static void test_limiter() {
  Move m;
  CHECK(!limitMove(false, 10, 600, 8000, m));  // refused when not homed
  CHECK(limitMove(true, 10, 600, 8000, m) && m.x == 10 && m.v == 600 && m.a == 8000);
  CHECK(limitMove(true, 200, 600, 8000, m) && m.x == XC_MAX);
  CHECK(limitMove(true, -200, 600, 8000, m) && m.x == XC_MIN);
  CHECK(limitMove(true, 95, 600, 8000, m) && m.x == 95);
  CHECK(!limitMove(true, NAN, 600, 8000, m));
  NEAR(diffVmax(1), 600, 1e-4);
  NEAR(diffVmax(3), 900, 1e-4);
  NEAR(diffVmax(5), 1200, 1e-4);
  NEAR(diffAmax(1), 8000, 1e-4);
  NEAR(diffAmax(3), 16500, 1e-4);
  NEAR(diffAmax(5), 25000, 1e-4);
  CHECK(diffDelay(1) == 120 && diffDelay(3) == 60 && diffDelay(5) == 0);
  CHECK(mmToSteps(1) == 40 && mmToSteps(-98.2f) == -3928 && mmToSteps(95) == 3800);
  NEAR(stepsToMm(-3928), -98.2, 1e-4);
}

struct Rec {
  std::vector<std::string> calls;
  void driverOff() { calls.push_back("driverOff"); }
  void fanOff() { calls.push_back("fanOff"); }
  void emitOff() { calls.push_back("emitOff"); }
  void inputs() { calls.push_back("inputs"); }
  void muxIdle() { calls.push_back("muxIdle"); }
};

static void test_boot() {
  CHECK(enPinLevel(false) == 1);  // disabled = HIGH
  CHECK(enPinLevel(true) == 0);
  Rec r;
  safeBoot(r);
  CHECK(r.calls.size() == 5 && r.calls[0] == "driverOff" && r.calls[1] == "fanOff" && r.calls[2] == "emitOff");
  // boot: motor off, fan off, halted, state BOOT, auto calibration when nothing is stored
  Rig s(1000, 30, false);
  s.step();
  CHECK(s.out.en == false && s.out.fanDuty == 0 && s.out.mode == M_HALT);
  CHECK(s.g.state() == CAL);
  s.run(CAL_SCANS * SCAN_MS + 10);
  CHECK(s.g.state() == BOOT && s.g.calOk());
  CHECK(s.g.takeSave() & SAVE_CAL);
  NEAR(s.g.cal().b[0][0], 50, 1e-3);
  NEAR(s.g.cal().s[1][5], 2, 1e-3);
  NEAR(s.g.cal().p[0][0], 0, 1e-6);
  // nothing moves without GO
  s.run(5000);
  CHECK(s.g.state() == BOOT && !s.enSeen && s.out.fanDuty == 0);
  NEAR(s.xTrue, 30, 1e-9);
  // stored calibration: the boot still measures the empty table, the learned puck level is kept
  Rig s2(1000, 30, false);
  s2.g.begin(s2.now);
  Cal stored = s.g.cal();
  stored.b[0][0] = 7;
  stored.p[0][3] = 444;
  stored.pDone = 1;
  CHECK(s2.g.loadCal(stored));
  s2.step();
  CHECK(s2.g.state() == CAL && s2.g.calOk());
  s2.run(CAL_SCANS * SCAN_MS + 10);
  CHECK(s2.g.state() == BOOT);
  NEAR(s2.g.cal().b[0][0], 50, 1e-3);
  NEAR(s2.g.cal().p[0][3], 444, 1e-3);
  CHECK(s2.g.cal().pDone == 1);
  // an explicit calibration relearns the puck level
  s2.cmd("cal");
  s2.run(CAL_SCANS * SCAN_MS + 10);
  CHECK(s2.g.cal().pDone == 0 && s2.g.cal().p[0][3] == 0);
  // also when the boot calibration was stopped half way
  Rig s3(1000, 30, false);
  s3.g.begin(s3.now);
  CHECK(s3.g.loadCal(stored));
  s3.run(20);
  CHECK(s3.g.state() == CAL);
  s3.cmd("stop");
  s3.step();
  CHECK(s3.g.state() == STOP);
  s3.cmd("cal");
  s3.run(CAL_SCANS * SCAN_MS + 10);
  CHECK(s3.g.state() == STOP && s3.g.cal().pDone == 0 && s3.g.cal().p[0][3] == 0);
  // invalid stored data is ignored
  Cal bad = s.g.cal();
  bad.b[1][3] = NAN;
  Goalie g;
  CHECK(!g.loadCal(bad));
  bad = s.g.cal();
  bad.magic = 1;
  CHECK(!g.loadCal(bad));
  bad = s.g.cal();
  bad.s[0][0] = 2000;
  CHECK(!g.loadCal(bad));
  bad = s.g.cal();
  bad.pDone = 2;
  CHECK(!g.loadCal(bad));
  Settings st;
  st.difficulty = 6;
  CHECK(!g.loadSettings(st));
  st = Settings();
  st.fan = 81;
  CHECK(!g.loadSettings(st));
  st = Settings();
  st.to = 2;
  CHECK(!g.loadSettings(st));
  st = Settings();
  st.dirInv = 2;
  CHECK(!g.loadSettings(st));
  st = Settings();
  st.difficulty = 5;
  CHECK(g.loadSettings(st) && g.settings().difficulty == 5);
  CHECK(!g.loadWifi("short") && !g.loadWifi(""));
  CHECK(g.loadWifi("longenough"));
}

static void test_homing() {
  Rig s(1000, 30);
  CHECK(s.g.state() == BOOT);
  STREQ(s.cmd("go"), "OK");
  s.step();
  CHECK(s.g.state() == HOMING && s.out.en && s.out.mode == M_MOVE);
  CHECK(s.out.speedHz == 1600);              // 40 mm/s
  CHECK(s.out.target < s.in.pos);            // towards -x
  CHECK(s.out.fanDuty == 0);                 // fan off while homing
  CHECK(s.until(READY, 8000));
  NEAR(s.xTrue, 0, 0.05);                    // trip point known: centred on the goal
  CHECK(s.g.homed() && s.in.pos == 0);
  CHECK(s.until(PLAY, 2000));
  CHECK(FAN_HZ > 0 && FAN_HZ <= 20000);  // MOSFET module PWM range 0-20 kHz
  CHECK(FAN_HZ == 1000);                 // loss estimate, firmware-spec section 6
  CHECK(s.out.fanDuty == fanDutyOf(FAN_DEFAULT));
  // home not found: no switch within 230 mm
  Rig n(1000, 30);
  n.switchMissing = true;
  n.hardStop = -400;
  n.cmd("go");
  CHECK(n.until(FAULT, 9000));
  STREQ(n.g.fault(), "home not found");
  CHECK(!n.out.en && n.out.mode == M_HALT && n.out.fanDuty == 0);
  NEAR(n.xTrue, 30 - HOME_MAX_TRAVEL, 0.1);
  // switch stuck or wire broken (HOME always HIGH): fault after the back-off
  Rig b(1000, 30);
  b.switchStuck = true;
  b.step();
  CHECK(b.g.state() == FAULT);  // HIGH outside homing
  STREQ(b.g.fault(), "unexpected endstop");
  b.cmd("go");
  b.step();
  CHECK(b.g.state() == HOMING && b.out.target > b.in.pos);  // first away from the switch
  CHECK(b.until(FAULT, 3000));
  STREQ(b.g.fault(), "endstop stuck or wire broken");
  CHECK(!b.out.en);
  NEAR(b.xTrue, 30 + HOME_CLEAR, 0.05);
  // switch that stays pressed after the trip (lever stuck): fault after the 3 mm back-off
  Rig k(1000, 30);
  k.latchOnTrip = true;
  k.cmd("go");
  CHECK(k.until(FAULT, 9000));
  STREQ(k.g.fault(), "endstop stuck or wire broken");
  NEAR(k.xTrue, XC_HOME_TRIP + HOME_BACKOFF, 0.05);
  CHECK(!k.out.en && !k.g.homed());
  // carriage resting on the switch at boot: FAULT, then GO homes normally
  Rig e(1000, -99.0);
  CHECK(e.g.state() == FAULT);
  e.cmd("go");
  CHECK(e.until(READY, 8000));
  NEAR(e.xTrue, 0, 0.05);
  // unexpected endstop while playing: halt and motor off at once
  Rig p(1000, 10);
  CHECK(p.toPlay());
  p.switchStuck = true;
  p.step();
  CHECK(p.g.state() == FAULT && !p.out.en && p.out.mode == M_HALT && p.out.fanDuty == 0 && !p.g.homed());
  STREQ(p.g.fault(), "unexpected endstop");
  p.switchStuck = false;
  STREQ(p.cmd("go"), "OK");
  CHECK(p.until(PLAY, 9000));
  // console home -> BENCH (fan off), move clamped
  Rig h(1000, -20);
  STREQ(h.cmd("move 10"), "ERR not homed");
  STREQ(h.cmd("home"), "OK homing");
  CHECK(h.until(BENCH, 8000));
  CHECK(h.out.fanDuty == 0 && h.out.en);
  STREQ(h.cmd("move 50"), "OK move 50.00");
  h.run(1000);
  NEAR(h.xTrue, 50, 0.05);
  STREQ(h.cmd("move 300"), "OK move 95.00");
  h.run(1500);
  NEAR(h.xTrue, 95, 0.05);
  STREQ(h.cmd("move -300"), "OK move -95.00");
  h.run(1500);
  NEAR(h.xTrue, -95, 0.05);
  CHECK(h.g.state() == BENCH);  // -95 is 3.2 mm from the trip point: no endstop
  STREQ(h.cmd("move abc"), "ERR range");
  STREQ(h.cmd("fan 40"), "OK");
  h.run(1100);
  CHECK(h.out.fanDuty == fanDutyOf(40));
  STREQ(h.cmd("fan 0"), "OK");
  h.step();
  CHECK(h.out.fanDuty == 0);
  CHECK(h.g.settings().fan == 40);
  STREQ(h.cmd("stop"), "OK");
  h.run(1000);
  CHECK(h.g.state() == STOP && !h.out.en && !h.g.homed());
  STREQ(h.cmd("move 0"), "ERR not homed");
}

static void test_play_defence() {
  // straight and bank shots at difficulty 5: the mallet is in front of the puck when it arrives
  struct Shot {
    double x0, vx, vy;
  } shots[] = {{0, 0, -0.8},    {-60, 0.3, -0.8},  {60, -0.35, -0.9}, {-20, 0.35, -0.8},
               {20, -0.4, -0.8}, {100, 0.5, -0.6},  {0, 0.2, -0.6},    {-90, -0.45, -1.0}};
  int blocked = 0, n = 0;
  for (const Shot& sh : shots) {
    Rig s(1000, 0);
    s.cmd("set difficulty 5");
    CHECK(s.toPlay());
    s.run(500);
    s.puck.on = true;
    s.puck.x = sh.x0;
    s.puck.y = 120;
    s.puck.vx = sh.vx;
    s.puck.vy = sh.vy;
    for (int i = 0; i < 2000 && !s.puck.crossed; i++) s.step();
    CHECK(s.puck.crossed);
    n++;
    double miss = fabs(s.puck.malletAtCross - s.puck.xCross);
    if (miss <= (MALLET_D + PUCK_D) / 2) blocked++;
    else printf("  shot x0 %.0f vx %.2f vy %.2f: puck %.1f mallet %.1f\n", sh.x0, sh.vx, sh.vy, s.puck.xCross,
                s.puck.malletAtCross);
    // commanded speed never above V_MAX of the level, target inside the soft limits
    CHECK(s.maxV <= diffVmax(5) + 0.5);
    CHECK(s.out.target >= mmToSteps(XC_MIN) && s.out.target <= mmToSteps(XC_MAX));
    CHECK(s.g.defender().lastPrediction().ok);
    NEAR(s.g.defender().lastPrediction().xHit, s.puck.xCross, 12.0);
  }
  printf("  defence simulation: %d of %d shots blocked at difficulty 5\n", blocked, n);
  CHECK(blocked == n);
  // recorded, not required to block (risk R4): a bounce BETWEEN the two rows is predicted from a wrong line, and a
  // fast cross-court bank shot after a wall bounce before row A sends the 60 ms straight-line guess the wrong way
  struct Shot hard[] = {{-30, 0.9, -1.0}, {100, 0.5, -0.8}};
  const char* why[] = {"between-rows bounce", "fast bank shot, guess the wrong way"};
  for (int k = 0; k < 2; k++) {
    Rig s(1000, 0);
    s.cmd("set difficulty 5");
    CHECK(s.toPlay());
    s.puck.on = true, s.puck.x = hard[k].x0, s.puck.y = 120, s.puck.vx = hard[k].vx, s.puck.vy = hard[k].vy;
    for (int i = 0; i < 2000 && !s.puck.crossed; i++) s.step();
    CHECK(s.puck.crossed);
    printf("  %s (R4): puck %.1f, mallet %.1f -> %s\n", why[k], s.puck.xCross, s.puck.malletAtCross,
           fabs(s.puck.malletAtCross - s.puck.xCross) <= (MALLET_D + PUCK_D) / 2 ? "blocked" : "goal");
  }
  // difficulty 1: slower and later
  Rig s(1000, 0);
  STREQ(s.cmd("set difficulty 1"), "OK");
  CHECK(s.toPlay());
  s.run(500);
  s.puck.on = true, s.puck.x = 0, s.puck.y = 120, s.puck.vx = 0.4, s.puck.vy = -0.5;
  for (int i = 0; i < 3000 && !s.puck.crossed; i++) s.step();
  CHECK(s.maxV <= diffVmax(1) + 0.5);
  CHECK(s.out.accel == (uint32_t)lroundf(diffAmax(1) * STEPS_PER_MM) ||
        s.out.accel == (uint32_t)lroundf(diffAmax(1) * 0.5f * STEPS_PER_MM));
  // back to the centre after the shot
  s.run(1500);
  NEAR(s.xTrue, 0, 0.05);
  // puck going away (B then A): centre
  Rig a(1000, 0);
  CHECK(a.toPlay());
  a.puck.on = true, a.puck.x = 50, a.puck.y = -150, a.puck.vx = 0, a.puck.vy = 0.8;
  for (int i = 0; i < 400; i++) a.step();
  NEAR(a.xTrue, 0, 0.05);
  CHECK(!a.g.defender().lastPrediction().ok);
}

static void test_goals() {
  Rig s(1000, 0);
  s.cmd("set to 3");
  CHECK(s.toPlay());
  // 4 ms low: no goal; 5 ms: goal for the player (puck in the robot's goal)
  s.in.goalRobot = true;
  s.step(); s.step();
  s.in.goalRobot = false;
  s.step();
  s.run(10);
  CHECK(s.g.state() == PLAY && s.g.score(1) == 0);
  s.in.goalRobot = true;
  s.run(6);  // low seen at t0, t0+2, t0+4: under 5 ms
  CHECK(s.g.state() == PLAY);
  s.step();  // t0+6
  CHECK(s.g.state() == GOAL && s.g.score(1) == 1 && s.g.score(0) == 0);
  CHECK(s.out.fanDuty > 0);  // fan stays on
  // the beam must clear before the next goal counts
  s.run(2100);
  CHECK(s.g.state() == PLAY && s.g.score(1) == 1);
  s.run(500);
  CHECK(s.g.score(1) == 1);
  s.in.goalRobot = false;
  s.run(10);
  s.in.goalRobot = true;
  s.run(10);
  CHECK(s.g.state() == GOAL && s.g.score(1) == 2);
  s.in.goalRobot = false;
  s.run(2100);
  // player-end beam: robot scores
  s.in.goalPlayer = true;
  s.run(10);
  CHECK(s.g.state() == GOAL && s.g.score(0) == 1);
  s.in.goalPlayer = false;
  s.run(2100);
  CHECK(s.g.state() == PLAY);
  s.in.goalRobot = true;
  s.run(10);
  s.in.goalRobot = false;
  CHECK(s.g.state() == GOAL && s.g.score(1) == 3);
  s.run(1990);
  CHECK(s.g.state() == GOAL);
  s.run(20);
  CHECK(s.g.state() == GAME_OVER);
  s.run(500);
  CHECK(s.out.fanDuty == 0 && s.out.en);
  NEAR(s.xTrue, 0, 0.05);
  // goals do not count outside PLAY
  s.in.goalPlayer = true;
  s.run(20);
  s.in.goalPlayer = false;
  CHECK(s.g.score(0) == 1);
  // GO: new game without homing again
  STREQ(s.cmd("go"), "OK");
  s.step();
  CHECK(s.g.state() == READY && s.g.score(0) == 0 && s.g.score(1) == 0);
  s.run(900);
  CHECK(s.g.state() == READY);  // waits for the 1 s fan soft start
  CHECK(s.until(PLAY, 300));
}

static void test_stop_everywhere() {
  // BOOT
  Rig s(1000, 10);
  STREQ(s.cmd("stop"), "OK");
  s.step();
  CHECK(s.g.state() == STOP && !s.out.en && s.out.fanDuty == 0);
  // HOMING
  Rig h(1000, 10);
  h.cmd("go");
  h.run(100);
  CHECK(h.g.state() == HOMING);
  h.cmd("stop");
  h.run(700);
  CHECK(h.g.state() == STOP && !h.out.en && !h.g.homed());
  // READY
  Rig r(1000, 10);
  r.cmd("go");
  CHECK(r.until(READY, 8000));
  int c;
  r.api("/api/stop", "", c);
  CHECK(c == 200);
  r.run(700);
  CHECK(r.g.state() == STOP && !r.out.en && r.out.fanDuty == 0);
  // PLAY while moving: decelerate, then motor off
  Rig p(1000, 10);
  CHECK(p.toPlay());
  p.cmd("set difficulty 5");
  p.puck.on = true, p.puck.x = 0, p.puck.y = 120, p.puck.vx = 0.9, p.puck.vy = -1.0;
  for (int i = 0; i < 2000 && fabs(p.vel) < 1000; i++) p.step();
  CHECK(fabs(p.vel) >= 1000);
  p.cmd("stop");
  p.step();
  CHECK(p.g.state() == STOP && p.out.mode == M_DECEL && p.out.en && p.out.fanDuty == 0);
  p.run(STOP_TIMEOUT_MS + 10);
  CHECK(!p.out.en && p.vel == 0);
  // GOAL
  Rig g(1000, 10);
  CHECK(g.toPlay());
  g.in.goalRobot = true;
  g.run(10);
  CHECK(g.g.state() == GOAL);
  g.cmd("stop");
  g.run(700);
  CHECK(g.g.state() == STOP && !g.out.en && g.out.fanDuty == 0);
  // GAME_OVER
  Rig o(1000, 10);
  o.cmd("set to 3");
  CHECK(o.toPlay());
  for (int i = 0; i < 3; i++) {
    o.in.goalPlayer = true;
    o.run(10);
    o.in.goalPlayer = false;
    o.run(2100);
  }
  CHECK(o.g.state() == GAME_OVER);
  o.cmd("stop");
  o.run(700);
  CHECK(o.g.state() == STOP && !o.out.en);
  // IDLE
  Rig i(1000, 10);
  CHECK(i.toPlay());
  i.run(IDLE_MS + 10);
  CHECK(i.g.state() == IDLE);
  i.cmd("stop");
  i.run(10);
  CHECK(i.g.state() == STOP && !i.out.en);
  // CAL and BENCH and DIRTEST
  Rig k(1000, 10);
  k.cmd("cal");
  k.step();
  CHECK(k.g.state() == CAL);
  k.cmd("stop");
  k.step();
  CHECK(k.g.state() == STOP && !k.out.en);
  Rig b(1000, 10);
  b.cmd("home");
  CHECK(b.until(BENCH, 8000));
  b.cmd("stop");
  b.run(700);
  CHECK(b.g.state() == STOP && !b.out.en);
  Rig d(1000, 10);
  STREQ(d.cmd("dirtest"), "OK moving +5 mm");
  d.run(100);
  CHECK(d.g.state() == DIRTEST);
  d.cmd("stop");
  d.run(700);
  CHECK(d.g.state() == STOP && !d.out.en);
  // FAULT stays FAULT (and keeps its text)
  Rig f(1000, -99);
  CHECK(f.g.state() == FAULT);
  f.cmd("stop");
  f.step();
  CHECK(f.g.state() == FAULT && !f.out.en);
}

static void test_watchdog_idle() {
  Rig s(1000, 10);
  CHECK(s.toPlay());
  CHECK(!s.g.stalled(s.now + STALL_MS));
  CHECK(s.g.stalled(s.now + STALL_MS + 1));
  s.step(STALL_MS);  // 50 ms gap: still fine
  CHECK(s.g.state() == PLAY && s.out.en);
  s.step(STALL_MS + 1);  // 51 ms: motor off
  CHECK(s.g.state() == FAULT && !s.out.en && s.out.mode == M_HALT && s.out.fanDuty == 0);
  STREQ(s.g.fault(), "scan stall");
  // a stall with the motor already off is not a fault
  Rig b(1000, 10);
  b.step(500);
  CHECK(b.g.state() == BOOT);
  // idle: no valid puck reading for 60 s in PLAY
  Rig i(1000, 10);
  CHECK(i.toPlay());
  i.cmd("set difficulty 3");
  i.puck.on = true, i.puck.x = 30, i.puck.y = 5, i.puck.vx = 0, i.puck.vy = 0;  // a reading on row A
  i.run(100);
  i.puck.on = false;
  i.run(IDLE_MS - 200);
  CHECK(i.g.state() == PLAY);
  i.run(200);
  CHECK(i.g.state() == IDLE && i.out.fanDuty == 0);
  i.run(2000);
  NEAR(i.xTrue, 0, 0.05);
  CHECK(!i.out.en);
  // GO in IDLE = STOP (spec section 6), then GO homes again
  i.cmd("go");  // console GO is refused while busy
  CHECK(i.g.state() == IDLE);
  i.in.btn = true;
  i.run(30);
  CHECK(i.g.state() == STOP);
  i.in.btn = false;
  i.run(30);
  CHECK(i.g.state() == STOP);
  i.in.btn = true;
  i.run(30);
  i.in.btn = false;
  i.run(30);
  CHECK(i.g.state() == HOMING);
}

static void test_button() {
  Rig s(1000, 10);
  // glitch shorter than the debounce: nothing
  s.in.btn = true;
  s.run(16);
  s.in.btn = false;
  s.run(40);
  CHECK(s.g.state() == BOOT);
  // short press in BOOT: GO on release
  s.in.btn = true;
  s.run(100);
  CHECK(s.g.state() == BOOT);
  s.in.btn = false;
  s.run(30);
  CHECK(s.g.state() == HOMING);
  CHECK(s.until(PLAY, 9000));
  // press in PLAY: STOP at once (on the press)
  s.in.btn = true;
  s.run(30);
  CHECK(s.g.state() == STOP);
  s.in.btn = false;
  s.run(30);
  CHECK(s.g.state() == STOP);  // the release does not start a game
  // long press 3 s: calibration
  s.in.btn = true;
  s.run(2950);
  CHECK(s.g.state() == STOP);
  s.run(100);
  CHECK(s.g.state() == CAL);
  s.in.btn = false;
  s.run(200);
  CHECK(s.g.state() == STOP);  // calibration done, no GO from the long press release
  // held since boot: ignored until released once
  Rig h(1000, 10, false);
  h.in.btn = true;
  h.run(CAL_SCANS * SCAN_MS + 200);
  CHECK(h.g.state() == BOOT);
  h.in.btn = false;
  h.run(30);
  CHECK(h.g.state() == BOOT);
  h.in.btn = true;
  h.run(30);
  h.in.btn = false;
  h.run(30);
  CHECK(h.g.state() == HOMING);
}

static void test_fan() {
  CHECK(fanDutyOf(55) == 563);
  CHECK(fanDutyOf(80) == 818);
  CHECK(fanDutyOf(100) == 818);  // cap
  CHECK(fanDutyOf(0) == 0);
  Rig s(1000, 0);
  s.cmd("go");
  CHECK(s.until(READY, 8000));
  s.step();
  uint16_t d0 = s.out.fanDuty;
  CHECK(d0 < 30);
  s.run(500);
  NEAR(s.out.fanDuty, fanDutyOf(FAN_DEFAULT * 0.5f), 12);
  s.run(510);
  CHECK(s.out.fanDuty == fanDutyOf(FAN_DEFAULT));
  int c;
  s.api("/api/set", "fan=80", c);
  CHECK(c == 200);
  s.step();
  CHECK(s.out.fanDuty == 818);
  s.api("/api/set", "fan=81", c);
  CHECK(c == 400 && s.g.settings().fan == 80);
}

static void test_dirtest() {
  Rig s(1000, 10);
  STREQ(s.cmd("dirtest"), "OK moving +5 mm");
  s.step();
  CHECK(s.out.en && s.out.target == 200 && s.out.speedHz == 400);
  s.run(1500);
  CHECK(s.g.state() == STOP && !s.out.en);
  NEAR(s.xTrue, 15, 0.05);
  HAS(s.g.event(), "dirtest done");
  CHECK(!s.out.dirInv);
  STREQ(s.cmd("set dir 1"), "OK");
  s.step();
  CHECK(s.out.dirInv && (s.g.takeSave() & SAVE_SET));
  STREQ(s.cmd("set dir 2"), "ERR range");
  // refused with the switch pressed, and while playing
  Rig e(1000, -99);
  STREQ(e.cmd("dirtest"), "ERR endstop pressed");
  Rig p(1000, 0);
  CHECK(p.toPlay());
  STREQ(p.cmd("dirtest"), "ERR busy");
  STREQ(p.cmd("move 10"), "ERR busy");  // bench moves only in BENCH, even when homed
  STREQ(p.cmd("set dir 1"), "ERR busy");
  STREQ(p.cmd("home"), "ERR busy");
}

static void test_calibration() {
  CalCollector cc;
  cc.reset();
  float sig[2][N_CH];
  for (int i = 0; i < 64; i++) {
    for (int r = 0; r < 2; r++)
      for (int k = 0; k < N_CH; k++) sig[r][k] = (float)(100 + k + ((i & 1) ? 3 : -3));
    cc.add(sig);
  }
  Cal c;
  cc.finish(c);
  CHECK(calValid(c) && c.pDone == 0);
  NEAR(c.b[0][4], 104, 1e-4);
  NEAR(c.s[1][7], 3, 1e-4);
  cc.reset();
  for (int i = 0; i < 64; i++) cc.add(sig);
  cc.finish(c);
  NEAR(c.s[0][0], CAL_NOISE_MIN, 1e-6);  // no noise: floor
  // puck level learned during the first 30 s of play, then stored
  Rig s(1000, 0);
  CHECK(s.toPlay());
  CHECK(s.g.learning() && s.g.cal().pDone == 0);
  s.g.takeSave();
  s.puck.on = true, s.puck.x = TC_X[6], s.puck.y = 0, s.puck.vx = 0, s.puck.vy = 0;  // puck on row A, channel 6
  s.run(200);
  s.puck.on = false;
  s.run(30000 - 300);  // spec: the first 30 s of play
  CHECK(s.g.learning());
  s.run(200);
  CHECK(!s.g.learning() && s.g.cal().pDone == 1);
  CHECK(s.g.takeSave() & SAVE_CAL);
  NEAR(s.g.cal().p[0][6], 450 + 2, 2.01);
  // threshold of that channel now from p; channels the puck never crossed keep the default term
  s.step();
  NEAR(s.g.threshold(0, 6), threshold(s.g.cal().b[0][6], s.g.cal().s[0][6], s.g.cal().p[0][6]), 1e-3);
  CHECK(s.g.threshold(0, 6) > 150);
  NEAR(s.g.threshold(1, 3), s.g.cal().b[1][3] + TH_DEFAULT_MV, 1e-3);
  // web calibration is refused while playing
  int c2;
  s.api("/api/cal", "", c2);
  CHECK(c2 == 409 && s.g.state() == PLAY);
}

static void test_console() {
  Rig s(1000, 10);
  HAS(s.cmd("help"), "move <x>");
  HAS(s.cmd("state"), "state BOOT homed 0");
  STREQ(s.cmd("bogus"), "ERR ?");
  STREQ(s.cmd("go now"), "ERR range");
  STREQ(s.cmd("move"), "ERR range");
  STREQ(s.cmd("move 1 2"), "ERR range");
  STREQ(s.cmd("move 10"), "ERR not homed");
  STREQ(s.cmd("move 1e3"), "ERR range");
  STREQ(s.cmd("move --3"), "ERR range");
  STREQ(s.cmd("move 12345"), "ERR range");
  STREQ(s.cmd("move 1.234"), "ERR range");
  STREQ(s.cmd("fan 19"), "ERR range");
  STREQ(s.cmd("fan 81"), "ERR range");
  STREQ(s.cmd("fan -5"), "ERR range");
  STREQ(s.cmd("fan x"), "ERR range");
  STREQ(s.cmd("fan 20"), "OK");
  CHECK(s.g.settings().fan == 20);
  STREQ(s.cmd("set difficulty 0"), "ERR range");
  STREQ(s.cmd("set difficulty 6"), "ERR range");
  STREQ(s.cmd("set difficulty 4"), "OK");
  STREQ(s.cmd("set to 2"), "ERR range");
  STREQ(s.cmd("set to 16"), "ERR range");
  STREQ(s.cmd("set to 15"), "OK");
  STREQ(s.cmd("set to 300"), "ERR range");
  STREQ(s.cmd("set speed 3"), "ERR ?");
  STREQ(s.cmd("set fan 99999999"), "ERR range");
  STREQ(s.cmd("set difficulty"), "ERR range");
  STREQ(s.cmd("a b c d e"), "ERR ?");
  s.calNoise = false;
  s.step();
  HAS(s.cmd("scan"), "scan signal/threshold mV A: 50/80 50/80");
  HAS(s.g.reply(), " B: 50/80");
  // over-long line: refused; the next line works
  std::string longl(LINE_MAXLEN, 'x');
  STREQ(s.cmd(longl.c_str()), "ERR ?");
  std::string longer(LINE_MAXLEN + 1, 'x');
  STREQ(s.cmd(longer.c_str()), "ERR ?");
  std::string okl = "set to 7" + std::string(LINE_MAXLEN - 8, ' ');
  STREQ(s.cmd(okl.c_str()), "OK");
  STREQ(s.cmd((okl + "9").c_str()), "ERR ?");  // 73 characters: refused, not cut to a valid line
  CHECK(s.g.settings().to == 7);
  STREQ(s.cmd("state"), s.g.reply());
  // CR+LF is one line
  s.g.clearReply();
  for (const char* p = "go\r\n"; *p; p++) s.g.feed(s.now, *p);
  STREQ(s.g.reply(), "OK");
  // Wi-Fi password: 8..63 printable, never echoed, no default
  Rig w(1000, 10);
  HAS(w.cmd("state"), "wifi unset");
  STREQ(w.g.wifiPassword(), "");
  STREQ(w.cmd("wifi short12"), "ERR wifi password must be 8-63 printable characters");
  STREQ(w.cmd("wifi 1234567"), "ERR wifi password must be 8-63 printable characters");
  std::string p63(63, 'a'), p64(64, 'a');
  STREQ(w.cmd(("wifi " + p64).c_str()), "ERR wifi password must be 8-63 printable characters");
  std::string ctl = "wifi abc\tdefgh";
  STREQ(w.cmd(ctl.c_str()), "ERR wifi password must be 8-63 printable characters");
  STREQ(w.cmd(("wifi " + p63).c_str()), "OK wifi password stored");
  CHECK(strlen(w.g.wifiPassword()) == 63);
  STREQ(w.cmd("wifi my secret pw"), "OK wifi password stored");
  STREQ(w.g.wifiPassword(), "my secret pw");
  CHECK(w.g.takeSave() & SAVE_WIFI);
  HASNOT(w.cmd("state"), "my secret");
  HAS(w.g.reply(), "wifi set");
  int c;
  HASNOT(w.api("/api/state", "", c), "secret");
  STREQ(w.cmd("wifi reset"), "OK wifi cleared: access point off");
  STREQ(w.g.wifiPassword(), "");
  CHECK(w.g.takeSave() & SAVE_WIFI);
  // parsers
  int32_t v;
  float f;
  CHECK(parseInt("42", v) && v == 42);
  CHECK(parseInt("-7", v) && v == -7);
  CHECK(!parseInt("", v) && !parseInt("-", v) && !parseInt("4 2", v) && !parseInt("12345678", v));
  CHECK(parseMm("-12.5", f) && f == -12.5f);
  CHECK(parseMm(".5", f) && f == 0.5f);
  CHECK(parseMm("95", f) && f == 95);
  CHECK(!parseMm(".", f));
  CHECK(parseMm("1.", f) && f == 1);
  CHECK(!parseMm("abc", f) && !parseMm("1.2.3", f));
}

static void test_api() {
  Rig s(1000, 10);
  s.calNoise = false;
  s.step();
  int c;
  const char* j = s.api("/api/state", "", c);
  CHECK(c == 200);
  HAS(j, "\"state\":\"BOOT\"");
  HAS(j, "\"homed\":0");
  HAS(j, "\"pred\":null");
  HAS(j, "\"to\":7");
  HAS(j, "\"difficulty\":3");
  HAS(j, "\"fan\":55");
  j = s.api("/api/sensors", "", c);
  CHECK(c == 200);
  HAS(j, "\"a\":[50,50,50,50,50,50,50,50,50,50,50,50]");
  HAS(j, "\"ta\":[80,");
  HAS(j, "\"xa\":null");
  HAS(j, "\"xb\":null");
  s.puck.on = true, s.puck.x = TC_X[2], s.puck.y = -125;
  s.step();
  j = s.api("/api/sensors", "", c);
  HAS(j, "\"xb\":-73.7");
  s.puck.on = false;
  // set: all-or-nothing, unknown keys and out-of-range values rejected with 400
  j = s.api("/api/set", "difficulty=5&fan=60&to=9", c);
  CHECK(c == 200 && s.g.settings().difficulty == 5 && s.g.settings().fan == 60 && s.g.settings().to == 9);
  CHECK(s.g.takeSave() & SAVE_SET);
  const char* bad[] = {"",           "difficulty=6",      "difficulty=0",  "fan=19",        "fan=81", "to=2",
                       "to=16",      "difficulty=3&x=1",  "speed=3",       "difficulty",    "fan=abc", "fan=",
                       "to=-7",      "difficulty=3&fan=90", "dir=1",       "wifi=abcdefgh", "fan=55&&to=7x",
                       "difficulty=1111111111111111111111111111111111111111111111111111111111111111"};
  for (const char* q : bad) {
    s.api("/api/set", q, c);
    CHECK(c == 400);
  }
  CHECK(s.g.settings().difficulty == 5 && s.g.settings().fan == 60 && s.g.settings().to == 9 &&
        s.g.settings().dirInv == 0);
  CHECK(s.g.takeSave() == 0);
  // go / stop / cal
  s.api("/api/nope", "", c);
  CHECK(c == 404);
  s.api("/api/go", "", c);
  CHECK(c == 200);
  s.step();
  CHECK(s.g.state() == HOMING);
  s.api("/api/go", "", c);
  CHECK(c == 409);
  s.api("/api/cal", "", c);
  CHECK(c == 409);
  CHECK(s.until(PLAY, 9000));
  j = s.api("/api/state", "", c);
  HAS(j, "\"state\":\"PLAY\"");
  HAS(j, "\"homed\":1");
  HAS(j, "learning the puck level");
  s.api("/api/stop", "", c);
  CHECK(c == 200);
  s.run(700);
  s.api("/api/cal", "", c);
  CHECK(c == 200);
  s.step();
  CHECK(s.g.state() == CAL);
  j = s.api("/api/state", "", c);
  HAS(j, "calibrating: keep the playfield empty");
  s.run(200);
  CHECK(s.g.state() == STOP);
  // bench commands from the page: same rules as the console, Wi-Fi never reachable
  Rig b(1000, 20);
  j = b.api("/api/bench", "c=move&x=10", c);
  CHECK(c == 409);
  HAS(j, "ERR not homed");
  j = b.api("/api/bench", "c=dirtest", c);
  CHECK(c == 200);
  HAS(j, "OK moving +5 mm");
  b.run(1500);
  NEAR(b.xTrue, 25, 0.05);
  j = b.api("/api/bench", "c=home", c);
  CHECK(c == 200 && b.until(BENCH, 9000));
  j = b.api("/api/bench", "c=move&x=50", c);
  CHECK(c == 200);
  b.run(1000);
  NEAR(b.xTrue, 50, 0.05);
  j = b.api("/api/bench", "c=fan&duty=60", c);
  CHECK(c == 200);
  b.run(1100);
  CHECK(b.out.fanDuty == fanDutyOf(60));
  b.api("/api/bench", "c=fan&duty=0", c);
  CHECK(c == 200);
  const char* bb[] = {"", "c=wifi&x=abcdefgh", "c=wifi", "c=move", "c=move&x=abc", "c=move&x=1&x=2", "c=fan&duty=90",
                      "c=fan", "c=home&x=1", "c=go", "c=stop", "c=move&x=1 2", "c=set&x=1", "duty=5", "c=fan&duty=55&y=1"};
  for (const char* q : bb) {
    b.api("/api/bench", q, c);
    CHECK(c == 400);
  }
  CHECK(b.g.wifiPassword()[0] == 0 && b.g.state() == BENCH);
  CHECK(b.g.reply() == nullptr);  // web bench replies never reach the console
  // stuck puck message
  Rig p(1000, 0);
  CHECK(p.toPlay());
  p.puck.on = true, p.puck.x = 20, p.puck.y = -125;
  p.run(5100);
  HAS(p.api("/api/state", "", c), "puck stuck: push it back by hand");
  NEAR(p.xTrue, TC_X[6] + (20 - TC_X[6]), 6.0);
}

static void test_millis_wrap() {
  // homing, play, a defended shot, goal debounce and the goal pause across the 32-bit wrap
  Rig s(0xFFFFFFFFu - 9000u, 30);
  s.cmd("set difficulty 5");
  s.cmd("go");
  CHECK(s.until(PLAY, 9000));
  CHECK(s.now < 0x10000000u || s.now > 0xF0000000u);
  // move close to the wrap point
  while (s.now > 0x80000000u && s.now < 0xFFFFFF80u) s.step();
  s.puck.on = true, s.puck.x = -40, s.puck.y = 120, s.puck.vx = 0.5, s.puck.vy = -0.9;
  for (int i = 0; i < 2000 && !s.puck.crossed; i++) s.step();
  CHECK(s.now < 0x10000000u);  // wrapped during the shot
  CHECK(s.puck.crossed && fabs(s.puck.malletAtCross - s.puck.xCross) <= (MALLET_D + PUCK_D) / 2);
  Rig g(0xFFFFFFFFu - 12000u, 0);
  g.cmd("go");
  CHECK(g.until(PLAY, 9000));
  while (g.now > 0x80000000u && g.now < 0xFFFFFFFCu) g.step();
  g.in.goalRobot = true;
  g.step(); g.step(); g.step();  // low seen for 4 ms, across the wrap
  CHECK(g.g.state() == PLAY);
  g.step();
  CHECK(g.g.state() == GOAL && g.g.score(1) == 1);
  g.in.goalRobot = false;
  g.run(1990);
  CHECK(g.g.state() == GOAL);
  g.run(20);
  CHECK(g.g.state() == PLAY);
  // stall watchdog across the wrap
  Rig w(0xFFFFFFFFu - 12000u, 0);
  w.cmd("go");
  CHECK(w.until(PLAY, 9000));
  while (w.now > 0x80000000u && w.now < 0xFFFFFFF0u) w.step();
  w.step(STALL_MS);
  CHECK(w.g.state() == PLAY);
  w.step(STALL_MS + 1);
  CHECK(w.g.state() == FAULT);
}

int main() {
  test_signal_threshold();
  test_fold_predict();
  test_centroid();
  test_row_track();
  test_defender();
  test_limiter();
  test_boot();
  test_homing();
  test_play_defence();
  test_goals();
  test_stop_everywhere();
  test_watchdog_idle();
  test_button();
  test_fan();
  test_dirtest();
  test_calibration();
  test_console();
  test_api();
  test_millis_wrap();
  printf("%d checks, %d failed\n", checks, fails);
  return fails ? 1 : 0;
}

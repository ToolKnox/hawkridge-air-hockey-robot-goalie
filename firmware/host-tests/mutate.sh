#!/bin/bash
# Mutation check for goalie_logic.h: each mutant changes one rule with sed; the host tests must fail for every one.
# Usage: host-tests/mutate.sh [workdir]   (default: ${TMPDIR:-/tmp}/goalie-mut; nothing is written next to the sources)
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$HERE/../goalie
W=${1:-${TMPDIR:-/tmp}/goalie-mut}
mkdir -p "$W"

esc() { printf '%s' "$1" | sed -e 's/[]\/$*.^[]/\\&/g'; }
escr() { printf '%s' "$1" | sed -e 's/[\/&]/\\&/g'; }

killed=0
total=0
mut() {  # file (goalie_logic.h or config.h), name, exact text, replacement
  local file=$1 name=$2 a=$3 b=$4 n
  total=$((total + 1))
  cp "$SRC/goalie_logic.h" "$W/goalie_logic.h"
  cp "$SRC/config.h" "$W/config.h"
  n=$(grep -cF -- "$a" "$SRC/$file")
  if [ "$n" != 1 ]; then
    echo "$name: PATTERN FOUND $n TIMES (script error)"
    return
  fi
  sed -e "s/$(esc "$a")/$(escr "$b")/" "$SRC/$file" > "$W/$file"
  if cmp -s "$SRC/$file" "$W/$file"; then
    echo "$name: NOT APPLIED (script error)"
    return
  fi
  if ! g++ -std=c++11 -O1 -I"$W" -o "$W/t" "$HERE/test_goalie_logic.cpp" -lm 2> "$W/cc.log"; then
    echo "$name: killed (does not compile)"
    killed=$((killed + 1))
    return
  fi
  local res last
  res=$(timeout 300 "$W/t")
  local rc=$?
  last=$(printf '%s\n' "$res" | tail -1)
  if [ $rc -ne 0 ]; then
    echo "$name: killed ($last)"
    killed=$((killed + 1))
  else
    echo "$name: SURVIVED ($last)"
  fi
}
L=goalie_logic.h
C=config.h

# spec 10 named mutants: broken fold, missing clamp, inverted EN
mut $L "fold: no reflection" "if (m > w) m = 2 * w - m;" "if (false) m = 2 * w - m;"
mut $L "fold: wrong period" "float m = fmodf(x - lo, 2 * w);" "float m = fmodf(x - lo, w);"
mut $L "limiter: clamp missing" "m.x = clampf(target, XC_MIN, XC_MAX);" "m.x = target;"
mut $L "EN inverted" "inline int enPinLevel(bool en) { return en ? 0 : 1; }" "inline int enPinLevel(bool en) { return en ? 1 : 0; }"
# sensors and calibration
mut $L "ambient not subtracted" "return lit > amb ? (float)(lit - amb) : 0.0f;" "return (float)lit;"
mut $L "ambient clamp missing" "return lit > amb ? (float)(lit - amb) : 0.0f;" "return (float)((int)lit - (int)amb);"
mut $L "threshold puck factor" "TH_PUCK_K * (p - b)" "0.5f * (p - b)"
mut $L "threshold noise term ignored" "return b + (noise > puck ? noise : puck);" "return b + puck;"
mut $C "threshold noise factor 3" "#define TH_NOISE_K 6.0f" "#define TH_NOISE_K 3.0f"
mut $L "centroid unweighted" "float w = sig[k] - th[k];" "float w = 1.0f;"
mut $L "5 channels accepted" "r.tooMany = r.n > MAX_BLOB;" "r.tooMany = r.n > MAX_BLOB + 1;"
mut $L "split blobs accepted" "r.split = (last - first + 1) != r.n;" "r.split = false;"
mut $L "too-high level ignored" "if (pk[k] > 0 && sig[k] > P_HIGH_K * pk[k]) r.tooHigh = true;" "if (false) r.tooHigh = true;"
mut $L "at-threshold counts" "if (sig[k] > th[k]) {" "if (sig[k] >= th[k]) {"
mut $L "noise floor missing" "c.s[r][k] = s < CAL_NOISE_MIN ? CAL_NOISE_MIN : s;" "c.s[r][k] = s;"
mut $L "calValid accepts NaN" "if (!(b >= 0 && b <= 3300) || !(s >= 0 && s <= 1000) || !(p >= 0 && p <= 3300)) return false;  // rejects NaN" "if (b < 0 || s < 0 || p < 0 || s > 1000) return false;"
mut $L "puck level never learned" "if (sig_[r][k] > cal_.p[r][k]) cal_.p[r][k] = sig_[r][k];" "(void)0;"
mut $C "learning 3 s" "#define P_LEARN_MS 30000u" "#define P_LEARN_MS 3000u"
# events and prediction
mut $L "arrival after 1 empty scan" "bool ev = empty >= ARRIVE_EMPTY_SCANS;" "bool ev = empty >= 1;"
mut $L "prediction vx sign" "p.xFree = x1 + vx * (Y_TARGET - y1) / vy;" "p.xFree = x1 - vx * (Y_TARGET - y1) / vy;"
mut $L "vy = 0 accepted" "if (!(vy < 0)) return p;" "if (vy == 0 && false) return p;"
mut $L "arrival time wrong" "p.dtArrive = (uint32_t)((Y_TARGET - y1) / vy);" "p.dtArrive = (uint32_t)((Y_TARGET - y1) / vy / 2);"
mut $L "pairing window 401" "if (aPending_ && since(now, aT_) <= PAIR_MS) {" "if (aPending_ && since(now, aT_) <= PAIR_MS + 1) {"
mut $L "going away ignored" "if (bRecent_ && since(now, bT_) <= PAIR_MS) {  // B then A: going away -> centre" "if (false) {"
mut $L "A-only guess at full acceleration" "decide(now, clampf(aX_, XC_MIN, XC_MAX), 0.5f, delay);" "decide(now, clampf(aX_, XC_MIN, XC_MAX), 1.0f, delay);"
mut $L "A-only guess immediately" "} else if (!guessed_ && elapsed(now, aT_, A_ONLY_MS)) {" "} else if (!guessed_) {"
mut $L "defence never released" "if (hold_ && (int32_t)(now - holdUntil_) >= 0) {" "if (false) {"
mut $L "reaction delay ignored" "pendAt_ = now + delay;" "pendAt_ = now;"
mut $L "slow puck x limit ignored" "float x = fabsf(slowX_) < SLOW_FOLLOW_X ? slowX_ : 0.0f;" "float x = slowX_;"
mut $L "stuck after 2 s" "stuck_ = slowOn_ && since(now, slowT0_) > STUCK_MS;" "stuck_ = slowOn_ && since(now, slowT0_) > SLOW_MS;"
mut $L "difficulty delay inverted" "return (uint32_t)(120 - (d - 1) * 30);" "return (uint32_t)((d - 1) * 30);"
mut $L "difficulty vmax fixed" "inline float diffVmax(int d) { return 600.0f + (d - 1) * 150.0f; }" "inline float diffVmax(int d) { return 1200.0f + 0 * d; }"
mut $L "limiter: not homed accepted" "if (!homed) return false;" "if (false) return false;"
# motion, homing, safety
mut $L "homing towards +x" "moveSteps(in_.pos - mmToSteps(HOME_MAX_TRAVEL), HOME_SPEED, HOME_ACCEL);" "moveSteps(in_.pos + mmToSteps(HOME_MAX_TRAVEL), HOME_SPEED, HOME_ACCEL);"
mut $L "trip point not set" "o_.setPos = mmToSteps(XC_HOME_TRIP);" "o_.setPos = 0;"
mut $L "stuck switch not checked" "if (in_.home) { enterFault(now, \"endstop stuck or wire broken\"); return; }" "(void)0;"
mut $L "no clear move off a pressed switch" "    if (in_.home) {  // already on the switch: release it first, so the trip point is crossed from +x" "    if (false) {"
mut $L "home not found never" "if (in_.pos <= homeStart_ - mmToSteps(HOME_MAX_TRAVEL) + 1 ||" "if (false &&"
mut $L "unexpected endstop ignored" "if (in.home && !homingSwitch && state_ != FAULT && state_ != CAL) enterFault(now, \"unexpected endstop\");" "(void)homingSwitch;"
mut $L "fault keeps motor on" "motorOff();  // FAULT: driver off at once" "(void)0;"
mut $L "stall watchdog off" "if (ticked_ && since(now, lastTick_) > STALL_MS && o_.en) enterFault(now, \"scan stall\");" "(void)0;"
mut $L "stall at 50 ms" "if (ticked_ && since(now, lastTick_) > STALL_MS && o_.en)" "if (ticked_ && since(now, lastTick_) >= STALL_MS && o_.en)"
mut $L "idle timeout never" "if (elapsed(now, lastValid_, IDLE_MS)) { enter(now, IDLE); return; }" "(void)0;"
mut $L "stop never turns the motor off" "if (o_.en && (!in.running || elapsed(now, stateT_, STOP_TIMEOUT_MS))) motorOff();" "(void)0;"
mut $L "motor off keeps homed" "homed_ = false;  // the carriage can be moved by hand: home again" "(void)0;"
mut $L "millis wrap unsafe" "inline bool elapsed(uint32_t now, uint32_t start, uint32_t interval) { return (uint32_t)(now - start) >= interval; }" "inline bool elapsed(uint32_t now, uint32_t start, uint32_t interval) { return now >= start + interval; }"
mut $L "boot order: fan before driver" "  h.driverOff();" "  h.fanOff(); h.driverOff();"
# game, fan, button
mut $L "goal debounce 0 ms" "if (beamArmed_[i] && elapsed(now, beamT_[i], GOAL_LOW_MS)) {" "if (beamArmed_[i]) {"
mut $L "goal re-arm missing" "beamArmed_[i] = false;" "(void)0;"
mut $L "score sides swapped" "score_[i == 0 ? 1 : 0]++;" "score_[i]++;"
mut $L "game never over" "if (score_[0] >= set_.to || score_[1] >= set_.to) enter(now, GAME_OVER);" "if (false) enter(now, GAME_OVER);"
mut $L "goal pause 0" "if (elapsed(now, stateT_, GOAL_PAUSE_MS)) {" "if (true) {"
mut $L "fan cap missing" "if (pct > FAN_MAX_DUTY) pct = FAN_MAX_DUTY;  // cap" "(void)0;"
mut config.h "fan PWM above the module range" "#define FAN_HZ 1000" "#define FAN_HZ 25000"
mut config.h "fan PWM 2 kHz" "#define FAN_HZ 1000" "#define FAN_HZ 2000"
mut $L "fan soft start missing" "float f = t >= FAN_SOFT_MS ? 1.0f : (float)t / FAN_SOFT_MS;" "float f = 1.0f + 0 * t;"
mut $L "fan on in STOP" "if (state_ == READY || state_ == PLAY || state_ == GOAL) want = set_.fan;" "if (state_ == READY || state_ == PLAY || state_ == GOAL || state_ == STOP) want = set_.fan;"
mut $L "button debounce missing" "if (raw == btnStable_ || !elapsed(now, btnRawT_, BTN_DEBOUNCE_MS)) {" "if (raw == btnStable_) {"
mut $L "long press never" "if (btnStable_ && btnArmed_ && !btnLongDone_ && elapsed(now, btnDownT_, BTN_LONG_MS)) {" "if (false) {"
mut $L "button STOP waits for release" "if (!goAllowed()) { doStop(now); btnStopped_ = true; }" "if (!goAllowed()) { btnStopped_ = true; }"
mut $L "button held at boot acts" "if (!btnArmed_) return;" "btnArmed_ = true;"
# parsers, web, Wi-Fi
mut $L "wifi 64 characters" "if (n < 8 || n > 63) return false;" "if (n < 8 || n > 64) return false;"
mut $L "wifi control characters" "if (p[i] < 0x20 || p[i] > 0x7e) return false;" "if (p[i] == 0) return false;"
mut $L "web set unknown key accepted" "else if (!strcmp(kv, \"to\")) s.to = (uint8_t)v;" "else if (!strcmp(kv, \"to\")) s.to = (uint8_t)v; else if (true) {}"
mut $L "web set range not checked" "if (!seen || !settingsValid(s)) return false;" "if (!seen) return false;"
mut $L "web go while busy" "if (!goAllowed()) { code = 409; return \"{\\\"error\\\":\\\"busy\\\"}\"; }" "(void)0;"
mut $L "parseInt 8 digits" "if (*s < '0' || *s > '9' || ++n > 7) return false;" "if (*s < '0' || *s > '9' || ++n > 8) return false;"
mut $L "over-long line truncated" "if (len_ >= LINE_MAXLEN) { over_ = true; return; }" "if (len_ >= LINE_MAXLEN) { return; }"
mut $L "move allowed outside BENCH" "if (state_ != BENCH) return setReply(homed_ ? \"ERR busy\" : \"ERR not homed\");" "(void)0;"
mut $L "boot calibration forgets the puck level" "memcpy(cal_.p, old.p, sizeof(cal_.p));" "(void)0;"
mut $L "explicit calibration keeps the puck level" "bootCal_ = false;  // an explicit calibration also relearns the puck level" "(void)0;"
mut $L "web bench reaches wifi" "else if (!strcmp(c, \"fan\") && d[0] && !x[0]) snprintf(line, sizeof(line), \"fan %s\", d);" "else if (!strcmp(c, \"fan\") && d[0] && !x[0]) snprintf(line, sizeof(line), \"fan %s\", d); else if (!strcmp(c, \"wifi\")) strcpy(line, \"wifi webpassword1\");"

echo "$killed/$total mutants killed"
[ "$killed" = "$total" ]

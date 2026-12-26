// Air Hockey Robot Goalie firmware - ESP32-S3-DevKitC-1 (FQBN esp32:esp32:esp32s3), docs/firmware-spec.md.
// Copyright (c) 2026 Hawkridge. MIT licence, see firmware/LICENSE.
//
// This file only maps pins, ADC, LEDC, the stepper library, Wi-Fi, the web server and NVS. Every decision is made
// in goalie_logic.h (host-tested). Core 1 (loop): sensor scan + control step every SCAN_MS + USB console.
// Core 0 (web task): access point + web page. A 10 ms esp_timer turns the motor driver off if the loop stalls.
#include <Arduino.h>
#include <FastAccelStepper.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <driver/gpio.h>
#include <esp_task_wdt.h>
#include <esp_timer.h>

#include "config.h"
#include "goalie_logic.h"
#include "pins.h"
#include "web_page.h"

static gk::Goalie goalie;
static SemaphoreHandle_t lock;
static Preferences prefs;
static WebServer server(80);
static FastAccelStepperEngine engine;
static FastAccelStepper* stepper = nullptr;
static volatile bool apRestart = true;
static volatile uint32_t lastLoopMs = 0;
static volatile bool driverOn = false;
static gk::Outputs applied;
static bool appliedValid = false;
static uint16_t appliedSeq = 0;
static uint32_t nextUs;

static const char* NVS_NS = "goalie";

// Pin layer for gk::safeBoot(): driver off first (EN HIGH; the 10 k pull-up already holds it off during reset),
// then blower and emitters off, then inputs and mux lines.
struct BootPins {
  void driverOff() {
    digitalWrite(PIN_EN, gk::enPinLevel(false));
    pinMode(PIN_EN, OUTPUT);
    digitalWrite(PIN_EN, gk::enPinLevel(false));
  }
  void fanOff() {
    pinMode(PIN_FAN_PWM, OUTPUT);
    digitalWrite(PIN_FAN_PWM, LOW);
    ledcAttach(PIN_FAN_PWM, FAN_HZ, FAN_BITS);
    ledcWrite(PIN_FAN_PWM, 0);
  }
  void emitOff() {
    pinMode(PIN_IR_EMIT, OUTPUT);
    digitalWrite(PIN_IR_EMIT, LOW);
  }
  void inputs() {
    pinMode(PIN_HOME, INPUT_PULLUP);
    pinMode(PIN_GOAL_ROBOT, INPUT_PULLUP);
    pinMode(PIN_GOAL_PLAYER, INPUT_PULLUP);
    pinMode(PIN_BTN_GO, INPUT_PULLUP);
  }
  void muxIdle() {
    for (int i = 0; i < 4; i++) { pinMode(MUX_SEL_PINS[i], OUTPUT); digitalWrite(MUX_SEL_PINS[i], LOW); }
    analogReadResolution(12);
    analogSetPinAttenuation(PIN_MUX_SIG_A, ADC_11db);
    analogSetPinAttenuation(PIN_MUX_SIG_B, ADC_11db);
  }
};

// Stall guard (esp_timer task, every 10 ms): the loop did not run for > STALL_MS -> driver off at once.
// The logic sees the same gap on its next tick and goes to FAULT "scan stall".
static void stallGuard(void*) {
  if (driverOn && gk::elapsed(millis(), lastLoopMs, STALL_MS + 1)) {
    gpio_set_level((gpio_num_t)PIN_EN, gk::enPinLevel(false));
    driverOn = false;
  }
}

static inline void mux(int ch) {
  for (int i = 0; i < 4; i++) digitalWrite(MUX_SEL_PINS[i], (ch >> i) & 1);
}

// One scan: ambient (emitters off) then lit (emitters on), both rows through the shared select lines.
static uint32_t scan(gk::Inputs& in) {
  for (int k = 0; k < N_CH; k++) {
    mux(k);
    delayMicroseconds(MUX_SETTLE_US);
    in.amb[0][k] = (uint16_t)analogReadMilliVolts(PIN_MUX_SIG_A);
    in.amb[1][k] = (uint16_t)analogReadMilliVolts(PIN_MUX_SIG_B);
  }
  uint32_t mid = millis();
  digitalWrite(PIN_IR_EMIT, HIGH);
  delayMicroseconds(EMIT_RISE_US);
  for (int k = 0; k < N_CH; k++) {
    mux(k);
    delayMicroseconds(MUX_SETTLE_US);
    in.lit[0][k] = (uint16_t)analogReadMilliVolts(PIN_MUX_SIG_A);
    in.lit[1][k] = (uint16_t)analogReadMilliVolts(PIN_MUX_SIG_B);
  }
  digitalWrite(PIN_IR_EMIT, LOW);
  return mid;
}

static void apply(const gk::Outputs& o) {
  // driver enable first when switching off, last when switching on
  if (!o.en) {
    driverOn = false;
    digitalWrite(PIN_EN, gk::enPinLevel(false));
    if (stepper && stepper->isRunning()) stepper->forceStop();
  }
  if (stepper) {
    if (!appliedValid || o.dirInv != applied.dirInv) stepper->setDirectionPin(PIN_DIR, !o.dirInv);
    if (o.setPosSeq != appliedSeq) {
      stepper->forceStopAndNewPosition(o.setPos);
      appliedSeq = o.setPosSeq;
    }
    bool changed = !appliedValid || o.mode != applied.mode || o.target != applied.target ||
                   o.speedHz != applied.speedHz || o.accel != applied.accel;
    if (o.en && changed) {
      if (o.mode == gk::M_MOVE) {
        stepper->setSpeedInHz(o.speedHz);
        stepper->setAcceleration((int32_t)o.accel);
        if (stepper->isRunning()) stepper->applySpeedAcceleration();
        stepper->moveTo(o.target);
      } else if (o.mode == gk::M_DECEL) {
        stepper->setAcceleration((int32_t)(o.accel ? o.accel : 8000 * STEPS_PER_MM));
        stepper->stopMove();
      } else if (o.mode == gk::M_HALT) {
        stepper->forceStop();
      }
    } else if (!o.en || o.mode == gk::M_HALT) {
      if (stepper->isRunning()) stepper->forceStop();
    }
  }
  if (o.en) {
    digitalWrite(PIN_EN, gk::enPinLevel(true));
    driverOn = true;
  }
  if (!appliedValid || o.fanDuty != applied.fanDuty) ledcWrite(PIN_FAN_PWM, o.fanDuty);
  if (!appliedValid || o.r != applied.r || o.g != applied.g || o.b != applied.b)
    rgbLedWrite(RGB_BUILTIN, o.r * RGB_BRIGHT / 255, o.g * RGB_BRIGHT / 255, o.b * RGB_BRIGHT / 255);
  applied = o;
  appliedValid = true;
}

static void loadStored() {
  prefs.begin(NVS_NS, true);
  gk::Settings s;
  if (prefs.getBytes("set", &s, sizeof(s)) == sizeof(s)) goalie.loadSettings(s);  // checked, ignored if invalid
  static gk::Cal c;
  if (prefs.getBytes("cal", &c, sizeof(c)) == sizeof(c)) goalie.loadCal(c);
  goalie.loadWifi(prefs.getString("wifi", "").c_str());
  prefs.end();
}

static void saveStored(uint8_t bits, const gk::Settings& s, const gk::Cal& c, const char* wifi) {
  prefs.begin(NVS_NS, false);
  if (bits & gk::SAVE_SET) prefs.putBytes("set", &s, sizeof(s));
  if (bits & gk::SAVE_CAL) prefs.putBytes("cal", &c, sizeof(c));
  if (bits & gk::SAVE_WIFI) prefs.putString("wifi", wifi);
  prefs.end();
}

// ---- web (core 0)
static void api(const char* path) {
  static char reply[700];
  String q;
  for (int i = 0; i < server.args(); i++) {
    if (i) q += '&';
    q += server.argName(i);
    q += '=';
    q += server.arg(i);
  }
  int code = 200;
  xSemaphoreTake(lock, portMAX_DELAY);
  const char* j = goalie.api(millis(), path, q.c_str(), code);
  strncpy(reply, j, sizeof(reply) - 1);
  reply[sizeof(reply) - 1] = 0;
  xSemaphoreGive(lock);
  server.send(code, "application/json", reply);
}

static void restartAp(bool& apOn) {
  char pass[64];
  xSemaphoreTake(lock, portMAX_DELAY);
  strncpy(pass, goalie.wifiPassword(), sizeof(pass) - 1);
  pass[sizeof(pass) - 1] = 0;
  xSemaphoreGive(lock);
  if (apOn) { server.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_OFF); apOn = false; }
  if (pass[0]) {  // no default password: the access point runs only after "wifi <password>" on the console
    uint64_t mac = ESP.getEfuseMac();
    char ssid[16];
    snprintf(ssid, sizeof(ssid), "GOALIE-%02X%02X", (unsigned)((mac >> 32) & 0xff), (unsigned)((mac >> 40) & 0xff));
    WiFi.mode(WIFI_AP);
    if (WiFi.softAP(ssid, pass)) {
      server.begin();
      apOn = true;
      Serial.printf("wifi access point %s, page http://192.168.4.1/\n", ssid);  // never the password
    }
  } else {
    Serial.println("no Wi-Fi password set: type  wifi <8-63 characters>  (the access point stays off until then)");
  }
  memset(pass, 0, sizeof(pass));
}

static void webTask(void*) {
  bool apOn = false;
  server.on("/", HTTP_GET, [] { server.send(200, "text/html", WEB_PAGE); });
  static const char* const PATHS[] = {"/api/state", "/api/sensors", "/api/go",   "/api/stop",
                                      "/api/cal",   "/api/set",     "/api/bench"};
  for (const char* p : PATHS) server.on(p, HTTP_GET, [p] { api(p); });
  server.onNotFound([] { server.send(404, "application/json", "{\"error\":\"not found\"}"); });
  for (;;) {
    if (apRestart) { apRestart = false; restartAp(apOn); }
    if (apOn) server.handleClient();
    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

// ---- setup / loop (core 1)
void setup() {
  BootPins pins;
  gk::safeBoot(pins);  // driver off, blower off, emitters off: nothing moves until GO
  rgbLedWrite(RGB_BUILTIN, 0, 0, 0);

  Serial.setTxBufferSize(1024);
  Serial.begin(115200);
  lock = xSemaphoreCreateMutex();
  goalie.begin(millis());
  loadStored();

  engine.init();
  stepper = engine.stepperConnectToPin(PIN_STEP);
  if (stepper) {
    stepper->setDirectionPin(PIN_DIR, !goalie.settings().dirInv);
    stepper->setAutoEnable(false);  // EN is driven by this file only
  } else {
    Serial.println("FAULT stepper pin not usable");
  }
  Serial.println("air-hockey-robot-goalie ready, type help");

  lastLoopMs = millis();
  const esp_timer_create_args_t ta = {.callback = stallGuard, .arg = nullptr, .dispatch_method = ESP_TIMER_TASK,
                                      .name = "stall", .skip_unhandled_events = true};
  esp_timer_handle_t th;
  if (esp_timer_create(&ta, &th) == ESP_OK) esp_timer_start_periodic(th, 10000);

  xTaskCreatePinnedToCore(webTask, "web", 6144, nullptr, 1, nullptr, 0);

  // Task watchdog on the loop task: 1 s, panic = reset (the goalie then boots with the motor off).
  esp_task_wdt_config_t wdt = {.timeout_ms = 1000, .idle_core_mask = 0, .trigger_panic = true};
  if (esp_task_wdt_reconfigure(&wdt) != ESP_OK) esp_task_wdt_init(&wdt);
  esp_task_wdt_add(nullptr);
  nextUs = micros();
}

void loop() {
  uint32_t us = micros();
  if ((int32_t)(us - nextUs) < 0) return;
  nextUs += SCAN_MS * 1000u;
  if ((uint32_t)(us - nextUs) > 20000u) nextUs = us + SCAN_MS * 1000u;  // resync after a long stall

  static gk::Inputs in;
  uint32_t mid = scan(in);
  in.home = digitalRead(PIN_HOME) == HIGH;
  in.goalRobot = digitalRead(PIN_GOAL_ROBOT) == LOW;
  in.goalPlayer = digitalRead(PIN_GOAL_PLAYER) == LOW;
  in.btn = digitalRead(PIN_BTN_GO) == LOW;
  in.pos = stepper ? stepper->getCurrentPosition() : 0;
  in.running = stepper ? stepper->isRunning() : false;

  char reply[400] = "", event[100] = "";
  static gk::Settings set;
  static gk::Cal cal;
  static char wifi[64];

  xSemaphoreTake(lock, portMAX_DELAY);
  gk::Outputs o = goalie.tick(mid, in);
  while (Serial.available() > 0) {
    goalie.feed(mid, (char)Serial.read());
    if (goalie.reply()) {  // one reply per line; print it before the next line is parsed
      strncpy(reply, goalie.reply(), sizeof(reply) - 1);
      goalie.clearReply();
      o = goalie.outputs();
      xSemaphoreGive(lock);
      Serial.println(reply);
      reply[0] = 0;
      xSemaphoreTake(lock, portMAX_DELAY);
    }
  }
  o = goalie.outputs();  // console or web commands since the tick
  if (goalie.event()) { strncpy(event, goalie.event(), sizeof(event) - 1); goalie.clearEvent(); }
  uint8_t bits = goalie.takeSave();
  if (bits) {
    set = goalie.settings();
    cal = goalie.cal();
    strncpy(wifi, goalie.wifiPassword(), sizeof(wifi) - 1);
  }
  xSemaphoreGive(lock);

  apply(o);
  lastLoopMs = millis();
  if (event[0]) Serial.println(event);
  if (bits) {
    saveStored(bits, set, cal, wifi);
    memset(wifi, 0, sizeof(wifi));
    if (bits & gk::SAVE_WIFI) apRestart = true;
  }
  esp_task_wdt_reset();
}

// Air Hockey Robot Goalie - pin map (docs/firmware-spec.md section 2 == docs/wiring.svg == build guide step 8).
// Copyright (c) 2026 Hawkridge. MIT licence, see firmware/LICENSE.
#pragma once

#define PIN_MUX_SIG_A 4    // row A mux SIG (ADC1_CH3), row A = centre line
#define PIN_MUX_SIG_B 5    // row B mux SIG (ADC1_CH4)
#define PIN_MUX_S0 6       // both muxes S0
#define PIN_MUX_S1 7       // both muxes S1
#define PIN_MUX_S2 15      // both muxes S2
#define PIN_MUX_S3 16      // both muxes S3
#define PIN_IR_EMIT 17     // MOSFET module 1 SIG: the 4 emitter strings
#define PIN_FAN_PWM 18     // MOSFET module 2 SIG: blower
#define PIN_STEP 10        // TMC2209 STEP
#define PIN_DIR 11         // TMC2209 DIR
#define PIN_EN 12          // TMC2209 EN, active low; 10 k pull-up to 3V3 = motor off at boot
#define PIN_HOME 13        // endstop NC to GND, input pull-up; HIGH = pressed or broken wire
#define PIN_GOAL_ROBOT 14  // robot-end beam receiver OUT, input pull-up; LOW = beam broken
#define PIN_GOAL_PLAYER 21 // player-end beam receiver OUT, input pull-up; LOW = beam broken
#define PIN_BTN_GO 9       // GO/STOP button to GND, input pull-up

static const int MUX_SEL_PINS[4] = {PIN_MUX_S0, PIN_MUX_S1, PIN_MUX_S2, PIN_MUX_S3};

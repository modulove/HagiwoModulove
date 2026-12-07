/**
 * @file ADSR.ino
 * @author Adam Wonak (https://github.com/awonak/)
 * @brief ADSR Envelope Generator firmware for HAGIWO Sync Mod LFO (demo: TODO)
 * @version 0.2
 * @date 2023-05-08
 *
 * @copyright Copyright (c) 2023
 *
 */

#include <synclfo.h>

// ALTERNATE HARDWARE CONFIGURATION
#define SYNCHRONIZER

// Debug flag
// #define DEBUG

using namespace modulove;
using namespace synclfo;

// Declare SyncLFO hardware variable.
SyncLFO hw;

const int MAX_DURATION = 5000;  // Max env stage time 5 seconds.


int val = 0;       // Envelope state value
int prev_val = 0;  // Previous envelope stage value
unsigned long stage_start_time;
bool loop_enabled = false;

// DEBUG
unsigned long last_print;
unsigned long period = 200;

enum Stage {
    WAIT,
    ATTACK,
    DECAY,
    SUSTAIN,
    RELEASE
};
Stage stage = WAIT;

// Stage time law for the attack, decay and release knobs (not sustain), selected with
// -DENV_TIME_LAW=n at build time:
//   0 = linear, 1..5000 ms. Original law: 5 to 100 ms all sit in the first 2% of knob travel.
//   1 = exponential, 2 ms to 5 s: t = 2 * 2500^(k/1023)
//   2 = cubic, 1 to 5000 ms: t = 1 + 4999 * (k/1023)^3 (default). Short times get room on the
//       knob (5 ms at 10%, 80 ms at 25%, 0.6 s at 50%, 2.1 s at 75%) and the 5 s end is unchanged.
#ifndef ENV_TIME_LAW
#define ENV_TIME_LAW 2
#endif
// Stage time in ms for a knob value k (0..1023).
static inline int StageTime(int k) {
#if ENV_TIME_LAW == 1
    return (int)(2.0 * pow(2500.0, k / (double)MAX_INPUT) + 0.5);
#elif ENV_TIME_LAW == 2
    // 214160 = 1023^3 / 4999, rounded down so that k = 1023 gives exactly 5000.
    return (int)(1UL + ((uint32_t)k * (uint32_t)k * (uint32_t)k) / 214160UL);
#else
    return map(k, 0, MAX_INPUT, 1, MAX_DURATION);
#endif
}

// Read a knob scaled to the full 0..1023 the sketch expects. The LGT8F328P core subtracts a gain
// correction (x - x/128) from its 12 bit result, so after the shift to 10 bit a fully clockwise knob
// reads 1016, not 1023. Add it back there; on the Nano the value is returned as is.
static inline int knob(AnalogInput &p) {
    int k = p.Read();
#if defined(__LGT8FX8P__)
    k += k >> 7;
    if (k > MAX_INPUT) k = MAX_INPUT;
#endif
    return k;
}

void setup() {
#ifdef SYNCHRONIZER
    hw.config.Synchronizer = true;
#endif
#ifdef DEBUG
    Serial.begin(115200);
#endif

    // Initialize the SyncLFO peripherials.
    hw.Init();
}

void loop() {
    // Read cv inputs to determine state for this loop.
    hw.ProcessInputs();

    bool gate_rising = hw.gate.State() == DigitalInput::STATE_RISING;
    bool gate_falling = hw.gate.State() == DigitalInput::STATE_FALLING;
    bool gate_high = hw.gate.On();

    if (hw.config.Synchronizer) {
        gate_rising |= hw.b1.Change() == Button::CHANGE_PRESSED;
        gate_falling |= hw.b1.Change() == Button::CHANGE_RELEASED;
        gate_high |= hw.b1.On();
    }

    // Detect if gate has just opened and begin envelope attack.
    if (gate_rising) {
        changeStage(ATTACK);
        val = 0;
    }

    // Detect if gate has just closed and not already in release stage, and begin the release envelope.
    if (gate_falling && stage != RELEASE) {
        changeStage(RELEASE);
        gate_high = false;
    }

    // Toggle looping mode with button 2.
    if (hw.b2.Change() == Button::CHANGE_PRESSED) {
        val = 0;
        loop_enabled = !loop_enabled;
        loop_enabled
            ? changeStage(ATTACK)
            : changeStage(WAIT);
    }

    unsigned long current_time = millis();
    int sustain = map(knob(hw.p3), 1, MAX_INPUT, 0, MAX_OUTPUT);

    // Advance the cv value for the current envelope stage according to the related stage knob position.
    switch (stage) {
        case ATTACK: {
            int attack_time = StageTime(knob(hw.p1));
            int elapsed_time = min(current_time - stage_start_time, attack_time);
            val = map(elapsed_time, 0, attack_time, 0, MAX_OUTPUT);

            if (elapsed_time >= attack_time) {
                loop_enabled
                    ? changeStage(RELEASE)
                    : changeStage(DECAY);
            }
            break;
        }

        case DECAY: {
            int decay_time = StageTime(knob(hw.p2));
            int elapsed_time = min(current_time - stage_start_time, decay_time);
            val = map(elapsed_time, 0, decay_time, prev_val, sustain);

            if (val <= sustain) {
                loop_enabled
                    ? changeStage(RELEASE)
                    : changeStage(SUSTAIN);
            }
            break;
        }

        case SUSTAIN:
            val = sustain;
            break;

        case RELEASE: {
            int release_time = StageTime(knob(hw.p4));
            int elapsed_time = min(current_time - stage_start_time, release_time);
            val = map(elapsed_time, 0, release_time, prev_val, 0);

            if (val == 0) {
                loop_enabled
                    ? changeStage(ATTACK)
                    : changeStage(WAIT);
            }
            break;
        }
    }

    // Write envelope CV output.
    hw.output.Update(val);

    debug();
}

void changeStage(Stage new_stage) {
    stage = new_stage;
    stage_start_time = millis();
    prev_val = val;
}

void debug() {
#ifdef DEBUG
    // Only print debug message once per elapsed period duration.
    if (millis() - last_print > period) {
        last_print = millis();
        Serial.println(
            "val:   " + String(val)             // Print all env state vars
            + "\tA: " + String(analogRead(P1))  //
            + "\tD: " + String(analogRead(P2))  //
            + "\tS: " + String(analogRead(P3))  //
            + "\tR: " + String(analogRead(P4))  //
            + "\tstage: " + String(stage)       //
        );
    }
#endif
}

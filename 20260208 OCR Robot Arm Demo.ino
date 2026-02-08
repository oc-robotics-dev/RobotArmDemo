// Checkpoint #3 (heartbeat tweak) - Motor3 homing 15s (flipped), Motor3 waits 3s then reverses and stays reversed
// Purple heartbeat blinks when system is otherwise idle (ignores Motor3 reversed).
// NeoPixel turns green only while the user is pressing the Motor3 button.
// RP2040 Zero - H-bridge motor control
// - Motor3 homing at startup for 15 seconds (non-blocking), homing direction flipped
// - Motor1 & Motor2: immediate joystick mapping (raw ADC) -> full forward / stop / full reverse
// - Motor3 behavior after homing: hold button -> forward while held; on release wait 3s -> reverse and stay reversed
// - Purple heartbeat (1s on / 1s off) when Motor1/2 idle and Motor3 not actively pressed
// - PWM pins: M1_PWM = 3, M2_PWM = 2 (swapped)
// - No smoothing, no speed scaling, millis() only

#include <Adafruit_NeoPixel.h>

// --- Pin mapping ---
const uint8_t M1_IN1 = 5;
const uint8_t M1_IN2 = 6;
const uint8_t M1_PWM  = 3;   // M1 PWM (swapped)

const uint8_t M2_IN1 = 10;
const uint8_t M2_IN2 = 11;
const uint8_t M2_PWM  = 2;   // M2 PWM (swapped)

const uint8_t M3_IN1 = 14;
const uint8_t M3_IN2 = 15;

const uint8_t JOY_X_PIN = 26; // ADC -> X
const uint8_t JOY_Y_PIN = 27; // ADC -> Y
const uint8_t BTN_M3_PIN = 28; // Motor3 button (INPUT_PULLUP)

// NeoPixel
const bool USE_NEOPIXEL = true;
const uint8_t NEOPIXEL_PIN = 16;
const uint8_t NEOPIXEL_COUNT = 1;
Adafruit_NeoPixel strip(NEOPIXEL_COUNT, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);

// Heartbeat LED
const uint8_t HEARTBEAT_PIN = 25;

// --- Timing / thresholds ---
const unsigned long HEARTBEAT_INTERVAL_MS = 1000UL; // 1s on/off
const unsigned long SERIAL_INTERVAL_MS = 1000UL;    // serial print interval

// Homing (Motor3 only) - 15 seconds
const unsigned long HOMING_DURATION_MS = 15000UL;   // 15 seconds homing
const unsigned long HOMING_FLASH_INTERVAL_MS = 500UL;

// Motor3 timing (post-homing behavior)
const unsigned long M3_REVERSE_DELAY_MS = 3000UL;   // wait after release before reversing (3s)

// Joystick / motor tuning
const int ADC_MIN = 0;
const int ADC_MAX = 4095;
const int JOY_X_CENTER = 527;
const int JOY_Y_CENTER = 466;
const int DEADZONE = 230; // center deadzone
const int PWM_FULL = 200; // full PWM duty used for forward/reverse

// Runtime wiring flags (flip if direction is opposite)
bool M1_FLIP_PINS = true;
bool M2_FLIP_PINS = false;

// Joystick polarity correction (flip sign if pushing forward yields negative)
bool JOYSTICK_INVERT_X = false;
bool JOYSTICK_INVERT_Y = false;

// --- State ---
unsigned long lastHeartbeatMillis = 0;
bool heartbeatState = false;

unsigned long lastSerialMillis = 0;
int lastPrintX = -1;
int lastPrintY = -1;

int lastAppliedDir1 = 0; // -1 reverse, 0 stop, +1 forward
int lastAppliedDir2 = 0;

// Homing state for Motor3 only
bool homingM3Active = true;
unsigned long homingM3StartMillis = 0;
unsigned long lastHomingFlashMillis = 0;
bool homingFlashState = false;

// Motor3 runtime state (after homing)
// m3Reversed == true means Motor3 is held in reverse (idle state after release)
// When button is pressed, Motor3 runs forward while held; when released, Motor3 waits 3s then reverses and stays reversed.
bool m3Reversed = false;
bool m3WaitingToReverse = false;
unsigned long m3WaitStart = 0;

// --- Helpers ---
void setNeoPixelColor(uint8_t r, uint8_t g, uint8_t b) {
  if (!USE_NEOPIXEL) return;
  strip.setPixelColor(0, strip.Color(r, g, b));
  strip.show();
}

void setIdleNeoPixelBlink(bool on) {
  if (!USE_NEOPIXEL) return;
  if (on) setNeoPixelColor(255, 0, 255); // purple
  else    setNeoPixelColor(0, 0, 0);     // off
}

// Set motor direction pins and apply PWM for full speed forward/reverse/stop
// dir: +1 forward, -1 reverse, 0 stop
void applyMotor(int dir, uint8_t inA, uint8_t inB, uint8_t pwmPin, bool flipPins) {
  if (dir > 0) {
    // forward
    if (!flipPins) { digitalWrite(inA, HIGH); digitalWrite(inB, LOW); }
    else           { digitalWrite(inA, LOW);  digitalWrite(inB, HIGH); }
    analogWrite(pwmPin, PWM_FULL);
  } else if (dir < 0) {
    // reverse
    if (!flipPins) { digitalWrite(inA, LOW);  digitalWrite(inB, HIGH); }
    else           { digitalWrite(inA, HIGH); digitalWrite(inB, LOW); }
    analogWrite(pwmPin, PWM_FULL);
  } else {
    // stop: ensure PWM zero then clear direction pins
    analogWrite(pwmPin, 0);
    digitalWrite(inA, LOW);
    digitalWrite(inB, LOW);
    digitalWrite(pwmPin, LOW);
  }
}

// Map raw ADC to direction only: -1, 0, +1
int axisDirFromRaw(int raw, int center, int dead) {
  int delta = raw - center;
  if (delta > dead) return +1;
  if (delta < -dead) return -1;
  return 0;
}

void stopMotor3Pins() {
  digitalWrite(M3_IN1, LOW);
  digitalWrite(M3_IN2, LOW);
}

// --- Setup ---
void setup() {
  Serial.begin(115200);
  unsigned long start = millis();
  while (!Serial && (millis() - start) < 5000UL) { /* wait up to 5s */ }

  pinMode(M1_IN1, OUTPUT); pinMode(M1_IN2, OUTPUT); pinMode(M1_PWM, OUTPUT);
  pinMode(M2_IN1, OUTPUT); pinMode(M2_IN2, OUTPUT); pinMode(M2_PWM, OUTPUT);
  pinMode(M3_IN1, OUTPUT); pinMode(M3_IN2, OUTPUT);
  pinMode(BTN_M3_PIN, INPUT_PULLUP);
  pinMode(HEARTBEAT_PIN, OUTPUT); digitalWrite(HEARTBEAT_PIN, LOW);

  if (USE_NEOPIXEL) { strip.begin(); strip.setBrightness(255); strip.show(); }

  #if defined(analogReadResolution)
  analogReadResolution(12);
  #endif

  // ensure motors stopped initially
  analogWrite(M1_PWM, 0); digitalWrite(M1_IN1, LOW); digitalWrite(M1_IN2, LOW);
  analogWrite(M2_PWM, 0); digitalWrite(M2_IN1, LOW); digitalWrite(M2_IN2, LOW);
  stopMotor3Pins();

  // start homing for Motor3
  homingM3Active = true;
  homingM3StartMillis = millis();
  lastHomingFlashMillis = homingM3StartMillis;

  heartbeatState = false;
  digitalWrite(HEARTBEAT_PIN, LOW);
  setIdleNeoPixelBlink(false);

  Serial.println("Checkpoint #3 (heartbeat tweak): Motor3 homing 15s (direction flipped). Motor3 will wait 3s after release then reverse and stay reversed. Purple heartbeat restored when otherwise idle; NeoPixel turns green only while Motor3 button is pressed.");
  Serial.print("M1_FLIP_PINS="); Serial.print(M1_FLIP_PINS);
  Serial.print(" M2_FLIP_PINS="); Serial.print(M2_FLIP_PINS);
  Serial.print(" JOY_INV_X="); Serial.print(JOYSTICK_INVERT_X);
  Serial.print(" JOY_INV_Y="); Serial.println(JOYSTICK_INVERT_Y);
}

// --- Main loop ---
void loop() {
  unsigned long now = millis();

  // Heartbeat toggle (1s on/off)
  if (now - lastHeartbeatMillis >= HEARTBEAT_INTERVAL_MS) {
    lastHeartbeatMillis = now;
    heartbeatState = !heartbeatState;
    digitalWrite(HEARTBEAT_PIN, heartbeatState ? HIGH : LOW);
    // NeoPixel heartbeat handled below depending on idle/active/homing
  }

  // HOMING for Motor3 (non-blocking)
  if (homingM3Active) {
    // flash NeoPixel between blue and red during homing
    if (now - lastHomingFlashMillis >= HOMING_FLASH_INTERVAL_MS) {
      lastHomingFlashMillis = now;
      homingFlashState = !homingFlashState;
      if (USE_NEOPIXEL) {
        if (homingFlashState) setNeoPixelColor(0, 0, 255); // blue
        else                  setNeoPixelColor(255, 0, 0); // red
      }
    }

    // drive Motor3 to home direction at full (flipped) direction while homing
    // Flipped homing direction: M3_HOME_FORWARD = false (as requested)
    const bool M3_HOME_FORWARD = false; // flipped
    if (M3_HOME_FORWARD) {
      digitalWrite(M3_IN1, HIGH);
      digitalWrite(M3_IN2, LOW);
    } else {
      digitalWrite(M3_IN1, LOW);
      digitalWrite(M3_IN2, HIGH);
    }

    if (now - homingM3StartMillis >= HOMING_DURATION_MS) {
      // end homing for Motor3
      homingM3Active = false;
      // stop Motor3
      stopMotor3Pins();
      // clear runtime flags
      m3Reversed = false;
      m3WaitingToReverse = false;
      // set idle NeoPixel
      setIdleNeoPixelBlink(false);
      Serial.println("Motor3 homing complete.");
    }
    // skip normal control while Motor3 homing
    return;
  }

  // Read raw joystick values (no smoothing)
  int rawX = analogRead(JOY_X_PIN);
  int rawY = analogRead(JOY_Y_PIN);

  // Determine direction for each axis: -1, 0, +1
  int dirX = axisDirFromRaw(rawX, JOY_X_CENTER, DEADZONE);
  int dirY = axisDirFromRaw(rawY, JOY_Y_CENTER, DEADZONE);

  // Apply joystick polarity correction if needed
  if (JOYSTICK_INVERT_X) dirX = -dirX;
  if (JOYSTICK_INVERT_Y) dirY = -dirY;

  // Apply to motors immediately (X -> Motor1, Y -> Motor2)
  if (dirX != lastAppliedDir1) {
    applyMotor(dirX, M1_IN1, M1_IN2, M1_PWM, M1_FLIP_PINS);
    lastAppliedDir1 = dirX;
  }
  if (dirY != lastAppliedDir2) {
    applyMotor(dirY, M2_IN1, M2_IN2, M2_PWM, M2_FLIP_PINS);
    lastAppliedDir2 = dirY;
  }

  // Motor3 behavior after homing:
  // - If button is pressed: run forward while held; cancel any pending wait-to-reverse and clear reversed flag
  // - If button is released: start 3s wait; after 3s set Motor3 to reverse and keep reversed until button pressed again
  bool btnNow = (digitalRead(BTN_M3_PIN) == LOW);

  if (btnNow) {
    // user pressing button -> forward while held
    m3WaitingToReverse = false;
    m3Reversed = false;
    digitalWrite(M3_IN1, HIGH);
    digitalWrite(M3_IN2, LOW);
  } else {
    // button not pressed
    if (!m3WaitingToReverse && !m3Reversed) {
      // start waiting to reverse only if not already reversed
      m3WaitingToReverse = true;
      m3WaitStart = now;
      // ensure Motor3 is stopped during wait
      stopMotor3Pins();
      Serial.println("Motor3 released: starting 3s wait to reverse");
    } else if (m3WaitingToReverse && !m3Reversed) {
      // waiting: check timeout
      if (now - m3WaitStart >= M3_REVERSE_DELAY_MS) {
        // time to reverse and stay reversed
        m3WaitingToReverse = false;
        m3Reversed = true;
        digitalWrite(M3_IN1, LOW);
        digitalWrite(M3_IN2, HIGH);
        Serial.println("Motor3: reversed and held reversed on idle");
      }
    }
    // if already m3Reversed == true, keep reversed (do nothing)
  }

  // Heartbeat / NeoPixel:
  // - Treat Motor3 reversed and waiting-to-reverse as idle for heartbeat purposes.
  // - Show purple heartbeat when Motor1 & Motor2 are idle and Motor3 button is NOT pressed.
  // - Show green only while the user is pressing the Motor3 button (btnNow == true) or while Motor1/2 are active.
  bool motorActive = (lastAppliedDir1 != 0) || (lastAppliedDir2 != 0);
  bool m3ActiveForHeartbeat = btnNow; // only the button press counts as active for heartbeat
  if (!motorActive && !m3ActiveForHeartbeat) {
    // system is idle -> blink purple (even if Motor3 is reversed)
    if (heartbeatState) setIdleNeoPixelBlink(true);
    else setIdleNeoPixelBlink(false);
  } else {
    // any active motion (Motor1/2 moving or user pressing Motor3) -> green
    if (USE_NEOPIXEL) setNeoPixelColor(0, 255, 0);
  }

  // Serial output every SERIAL_INTERVAL_MS
  if (now - lastSerialMillis >= SERIAL_INTERVAL_MS) {
    lastSerialMillis = now;
    if (rawX != lastPrintX || rawY != lastPrintY) {
      Serial.print("rawX:"); Serial.print(rawX);
      Serial.print(" rawY:"); Serial.print(rawY);
      Serial.print(" dir1:"); Serial.print(lastAppliedDir1);
      Serial.print(" dir2:"); Serial.print(lastAppliedDir2);
      Serial.print(" M3_reversed:"); Serial.print(m3Reversed ? "true" : "false");
      Serial.print(" M3_waiting:"); Serial.print(m3WaitingToReverse ? "true" : "false");
      Serial.print(" M1_flip:"); Serial.print(M1_FLIP_PINS);
      Serial.print(" M2_flip:"); Serial.println(M2_FLIP_PINS);
    }
    lastPrintX = rawX;
    lastPrintY = rawY;
  }
}
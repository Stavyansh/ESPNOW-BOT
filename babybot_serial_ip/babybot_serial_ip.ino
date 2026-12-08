/*
 * Wired prototype: W/A/S/D/space typed over Serial drive two DC motors
 * through an L298N-style driver (one direction pin + one PWM pin per motor).
 * Written for an ESP32 (uses the LEDC PWM API), not an Arduino Uno.
 * Each 'w'/'s' press changes speed by SPEED_STEP, each 'a'/'d' press changes
 * the turn bias by TURN_STEP, so speed and steering accumulate.
 */

constexpr uint8_t PIN_DIR1 = 9;   // motor 1 (left) direction
constexpr uint8_t PIN_PWM1 = 5;   // motor 1 (left) PWM
constexpr uint8_t PIN_DIR2 = 10;  // motor 2 (right) direction
constexpr uint8_t PIN_PWM2 = 6;   // motor 2 (right) PWM

constexpr uint32_t SERIAL_BAUD = 9600;
constexpr uint32_t PWM_FREQ_HZ = 5000;
constexpr uint8_t PWM_RESOLUTION_BITS = 8;  // duty 0..255
constexpr int PWM_MAX_DUTY = 255;

constexpr int SPEED_STEP = 32;
constexpr int SPEED_LIMIT = 224;  // speed is kept in -224..224
constexpr int TURN_STEP = 16;
constexpr int TURN_LIMIT = 64;    // turn bias is kept in -64..64

constexpr uint8_t CH_PWM1 = 0;  // LEDC channels (used by core 2.x only)
constexpr uint8_t CH_PWM2 = 1;

int speed = 0;  // overall speed, negative = reverse
int turn = 0;   // steering bias, negative = left

// Set direction (HIGH = forward) and PWM duty from a signed value.
static void setMotor(uint8_t dirPin, uint8_t pwmPin, uint8_t channel, int val) {
  digitalWrite(dirPin, val >= 0);
  int duty = min(abs(val), PWM_MAX_DUTY);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(pwmPin, duty);
#else
  ledcWrite(channel, duty);
#endif
}

void setup() {
  pinMode(PIN_DIR1, OUTPUT);
  pinMode(PIN_DIR2, OUTPUT);

  Serial.begin(SERIAL_BAUD);
  Serial.println("ESP32 Motor Control Ready!");
  Serial.println("Use W/A/S/D to move, Space to stop.");

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_PWM1, PWM_FREQ_HZ, PWM_RESOLUTION_BITS);
  ledcAttach(PIN_PWM2, PWM_FREQ_HZ, PWM_RESOLUTION_BITS);
#else
  ledcSetup(CH_PWM1, PWM_FREQ_HZ, PWM_RESOLUTION_BITS);
  ledcSetup(CH_PWM2, PWM_FREQ_HZ, PWM_RESOLUTION_BITS);
  ledcAttachPin(PIN_PWM1, CH_PWM1);
  ledcAttachPin(PIN_PWM2, CH_PWM2);
#endif
}

void loop() {
  if (!Serial.available()) return;

  switch (Serial.read()) {
    case 'w': speed += SPEED_STEP; break;
    case 's': speed -= SPEED_STEP; break;
    case 'a': turn -= TURN_STEP; break;
    case 'd': turn += TURN_STEP; break;
    case ' ': speed = 0; turn = 0; break;
  }

  speed = constrain(speed, -SPEED_LIMIT, SPEED_LIMIT);
  turn = constrain(turn, -TURN_LIMIT, TURN_LIMIT);

  setMotor(PIN_DIR1, PIN_PWM1, CH_PWM1, speed + turn);  // left
  setMotor(PIN_DIR2, PIN_PWM2, CH_PWM2, speed - turn);  // right
}

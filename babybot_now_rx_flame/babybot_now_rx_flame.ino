/*
 * ESP-NOW rover receiver with flame sensor and buzzer.
 * Motors are driven through an L298N with plain on/off direction pins
 * (no PWM: the L298N ENA/ENB pins are not driven by this sketch).
 * Safety: motors are stopped if no command arrives within FAILSAFE_TIMEOUT_MS.
 */
#include <esp_now.h>
#include <WiFi.h>

// L298N wiring (GPIO numbers)
constexpr uint8_t PIN_IN1 = 13;  // left motor input 1
constexpr uint8_t PIN_IN2 = 12;  // left motor input 2
constexpr uint8_t PIN_IN3 = 14;  // right motor input 1
constexpr uint8_t PIN_IN4 = 27;  // right motor input 2

constexpr uint8_t PIN_FLAME_SENSOR = 34;  // digital output of IR flame module
constexpr uint8_t PIN_BUZZER = 26;        // active buzzer
constexpr int FLAME_ACTIVE_LEVEL = LOW;   // module pulls its output LOW on flame

constexpr uint32_t SERIAL_BAUD = 115200;
constexpr uint32_t LOOP_PERIOD_MS = 100;  // flame sensor polling period

// Stop the motors if no command has been received for this long.
constexpr uint32_t FAILSAFE_TIMEOUT_MS = 500;

// ---- Command packet: keep identical in the transmitter sketch ----
// One ASCII character: 'w' fwd, 's' back, 'a' left, 'd' right, anything else stops.
// The transmitter sends upper case; it is lower-cased here.
typedef struct {
  char command;
} CommandPacket;

volatile uint32_t lastCommandMs = 0;  // written in the ESP-NOW callback
bool flameDetected = false;

static void setMotors(bool in1, bool in2, bool in3, bool in4) {
  digitalWrite(PIN_IN1, in1);
  digitalWrite(PIN_IN2, in2);
  digitalWrite(PIN_IN3, in3);
  digitalWrite(PIN_IN4, in4);
}

static void forward()    { setMotors(HIGH, LOW, HIGH, LOW); }
static void backward()   { setMotors(LOW, HIGH, LOW, HIGH); }
static void left()       { setMotors(LOW, HIGH, HIGH, LOW); }
static void right()      { setMotors(HIGH, LOW, LOW, HIGH); }
static void stopMotors() { setMotors(LOW, LOW, LOW, LOW); }

static void moveCar(char cmd) {
  switch (tolower(cmd)) {
    case 'w': forward();  break;
    case 's': backward(); break;
    case 'a': left();     break;
    case 'd': right();    break;
    default:  stopMotors(); break;
  }
}

// The receive-callback signature changed in Arduino-ESP32 3.x.
#if ESP_ARDUINO_VERSION_MAJOR >= 3
void onDataRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
#else
void onDataRecv(const uint8_t *mac, const uint8_t *data, int len) {
#endif
  if (len < static_cast<int>(sizeof(CommandPacket))) return;
  char cmd = static_cast<char>(data[0]);
  lastCommandMs = millis();
  Serial.print("Received: ");
  Serial.println(cmd);
  moveCar(cmd);
}

static void updateFlameAlarm() {
  bool flame = (digitalRead(PIN_FLAME_SENSOR) == FLAME_ACTIVE_LEVEL);
  if (flame != flameDetected) {
    flameDetected = flame;
    Serial.println(flame ? "Flame detected! Buzzer ON" : "No flame. Buzzer OFF");
  }
  digitalWrite(PIN_BUZZER, flame ? HIGH : LOW);
}

void setup() {
  Serial.begin(SERIAL_BAUD);

  pinMode(PIN_IN1, OUTPUT);
  pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_IN3, OUTPUT);
  pinMode(PIN_IN4, OUTPUT);
  stopMotors();

  pinMode(PIN_FLAME_SENSOR, INPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

  WiFi.mode(WIFI_STA);
  Serial.print("Receiver MAC: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed!");
    return;
  }
  esp_now_register_recv_cb(onDataRecv);
  Serial.println("Receiver ready (motors + flame sensor).");
}

void loop() {
  updateFlameAlarm();

  // Failsafe: stop if the link goes quiet.
  static bool failsafeTripped = false;
  bool timedOut = (millis() - lastCommandMs) > FAILSAFE_TIMEOUT_MS;
  if (timedOut && !failsafeTripped) {
    stopMotors();
    Serial.println("Failsafe: no command, motors stopped");
  }
  failsafeTripped = timedOut;

  delay(LOOP_PERIOD_MS);
}

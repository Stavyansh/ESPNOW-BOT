/*
 * ESP-NOW rover receiver: drives two DC motors through an L298N.
 * Safety: motors are stopped if no command arrives within FAILSAFE_TIMEOUT_MS.
 */
#include <WiFi.h>
#include <esp_now.h>

// L298N wiring (GPIO numbers)
constexpr uint8_t PIN_ENA = 13;  // left motor PWM enable
constexpr uint8_t PIN_IN1 = 12;
constexpr uint8_t PIN_IN2 = 14;
constexpr uint8_t PIN_ENB = 15;  // right motor PWM enable
constexpr uint8_t PIN_IN3 = 27;
constexpr uint8_t PIN_IN4 = 26;

constexpr uint32_t SERIAL_BAUD = 115200;
constexpr uint32_t PWM_FREQ_HZ = 1000;
constexpr uint8_t PWM_RESOLUTION_BITS = 8;
constexpr uint8_t MOTOR_SPEED = 200;  // PWM duty, 0..255
constexpr uint8_t CH_ENA = 0;  // LEDC channels (used by core 2.x only)
constexpr uint8_t CH_ENB = 1;

// Stop the motors if no command has been received for this long.
constexpr uint32_t FAILSAFE_TIMEOUT_MS = 500;

// ---- Command packet: keep identical in the transmitter sketch ----
// One ASCII character: 'w' fwd, 's' back, 'a' left, 'd' right, anything else stops.
// The transmitter sends upper case; it is lower-cased here.
typedef struct {
  char command;
} CommandPacket;

volatile uint32_t lastCommandMs = 0;  // written in the ESP-NOW callback

static void setMotors(bool in1, bool in2, bool in3, bool in4, uint8_t speed) {
  digitalWrite(PIN_IN1, in1);
  digitalWrite(PIN_IN2, in2);
  digitalWrite(PIN_IN3, in3);
  digitalWrite(PIN_IN4, in4);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(PIN_ENA, speed);
  ledcWrite(PIN_ENB, speed);
#else
  ledcWrite(CH_ENA, speed);
  ledcWrite(CH_ENB, speed);
#endif
}

static void forward()    { setMotors(HIGH, LOW, HIGH, LOW, MOTOR_SPEED); }
static void backward()   { setMotors(LOW, HIGH, LOW, HIGH, MOTOR_SPEED); }
static void left()       { setMotors(LOW, HIGH, HIGH, LOW, MOTOR_SPEED); }
static void right()      { setMotors(HIGH, LOW, LOW, HIGH, MOTOR_SPEED); }
static void stopMotors() { setMotors(LOW, LOW, LOW, LOW, 0); }

static void handleCommand(char cmd) {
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
  handleCommand(cmd);
}

void setup() {
  Serial.begin(SERIAL_BAUD);

  pinMode(PIN_IN1, OUTPUT);
  pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_IN3, OUTPUT);
  pinMode(PIN_IN4, OUTPUT);

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_ENA, PWM_FREQ_HZ, PWM_RESOLUTION_BITS);
  ledcAttach(PIN_ENB, PWM_FREQ_HZ, PWM_RESOLUTION_BITS);
#else
  ledcSetup(CH_ENA, PWM_FREQ_HZ, PWM_RESOLUTION_BITS);
  ledcSetup(CH_ENB, PWM_FREQ_HZ, PWM_RESOLUTION_BITS);
  ledcAttachPin(PIN_ENA, CH_ENA);
  ledcAttachPin(PIN_ENB, CH_ENB);
#endif
  stopMotors();

  // ESP-NOW requires Wi-Fi in station mode.
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  Serial.print("Receiver MAC: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    return;
  }
  esp_now_register_recv_cb(onDataRecv);
  Serial.println("Receiver ready. Waiting for commands...");
}

void loop() {
  // Failsafe: stop if the link goes quiet.
  static bool failsafeTripped = false;
  bool timedOut = (millis() - lastCommandMs) > FAILSAFE_TIMEOUT_MS;
  if (timedOut && !failsafeTripped) {
    stopMotors();
    Serial.println("Failsafe: no command, motors stopped");
  }
  failsafeTripped = timedOut;
  delay(10);
}

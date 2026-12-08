/*
 * ESP-NOW rover transmitter.
 * Reads W/A/S/D/X characters from the Serial monitor and sends each one
 * as a one-byte packet to the receiver ESP32.
 */
#include <esp_now.h>
#include <WiFi.h>

// MAC address of the RECEIVER board. Replace with the value the receiver
// prints at boot ("Receiver MAC: ..."), see README.
constexpr uint8_t RECEIVER_MAC[6] = {0x08, 0xA6, 0xF7, 0xB1, 0x12, 0xF8};

constexpr uint32_t SERIAL_BAUD = 115200;
constexpr uint32_t BOOT_DELAY_MS = 1000;
constexpr uint32_t SEND_GAP_MS = 50;  // minimum spacing between packets
// The receiver stops if it hears nothing for 500 ms (failsafe), so the last
// movement command is repeated at this interval until 'X' is sent.
constexpr uint32_t KEEPALIVE_MS = 200;
constexpr uint8_t ESPNOW_CHANNEL = 0; // 0 = follow the current Wi-Fi channel

// ---- Command packet: keep identical in the receiver sketches ----
// One upper-case ASCII character: 'W' fwd, 'S' back, 'A' left, 'D' right, 'X' stop.
typedef struct {
  char command;
} CommandPacket;

static CommandPacket packet;
static char activeCommand = 'X';  // last command, repeated as keepalive
static uint32_t lastSendMs = 0;

// The send-callback signature changed across Arduino-ESP32 versions.
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 3, 0)
void onDataSent(const wifi_tx_info_t *info, esp_now_send_status_t status) {
#else
void onDataSent(const uint8_t *mac, esp_now_send_status_t status) {
#endif
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "  delivery: success"
                                                : "  delivery: FAILED");
}

static const char *commandName(char cmd) {
  switch (cmd) {
    case 'W': return "FORWARD";
    case 'A': return "LEFT";
    case 'S': return "BACKWARD";
    case 'D': return "RIGHT";
    case 'X': return "STOP";
    default:  return nullptr;
  }
}

static void sendCommand(char cmd) {
  Serial.print("Sending: ");
  Serial.println(commandName(cmd));

  packet.command = cmd;
  esp_err_t result = esp_now_send(RECEIVER_MAC, reinterpret_cast<uint8_t *>(&packet), sizeof(packet));
  if (result != ESP_OK) {
    Serial.print("ERROR: esp_now_send failed: ");
    Serial.println(esp_err_to_name(result));
  }
  lastSendMs = millis();
  delay(SEND_GAP_MS);
}

static void printHelp() {
  Serial.println("Commands:");
  Serial.println("  W - forward   A - left   S - backward   D - right   X - stop");
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(BOOT_DELAY_MS);
  Serial.println("\nESP32 wireless rover - transmitter");

  WiFi.mode(WIFI_STA);
  Serial.print("Sender MAC: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("ERROR: ESP-NOW init failed");
    return;
  }
  esp_now_register_send_cb(onDataSent);

  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, RECEIVER_MAC, sizeof(RECEIVER_MAC));
  peerInfo.channel = ESPNOW_CHANNEL;
  peerInfo.encrypt = false;
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("ERROR: failed to add peer");
    return;
  }

  Serial.println("Controller ready.");
  printHelp();
}

void loop() {
  if (Serial.available() > 0) {
    char input = toupper(Serial.read());
    if (commandName(input) != nullptr) {
      activeCommand = input;
      sendCommand(input);
    }
  } else if (activeCommand != 'X' && millis() - lastSendMs >= KEEPALIVE_MS) {
    sendCommand(activeCommand);
  }
}

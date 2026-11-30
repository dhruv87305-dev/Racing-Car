#include <esp_now.h>
#include <WiFi.h>

// --- REPLACE WITH YOUR CAR ESP32's MAC ADDRESS ---
uint8_t broadcastAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

// --- REMOTE PINS (Use ADC1 pins 32-39 for joysticks so Wi-Fi doesn't interfere) ---
#define THROTTLE_PIN 34   // Left joystick Y-axis (Forward / Reverse)
#define STEERING_PIN 35   // Right joystick X-axis (Left / Right)
#define GEAR_SW_PIN  25   // Toggle switch for High / Low gear (wired to GND)

// --- DATA STRUCTURE (Must match Car Receiver exactly) ---
typedef struct struct_message {
  int throttle;
  int steering;
} struct_message;

struct_message outgoingData;
esp_now_peer_info_t peerInfo;

void setup() {
  Serial.begin(115200);

  pinMode(GEAR_SW_PIN, INPUT_PULLUP);

  // Start ESP-NOW Radio
  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }

  // Register Car as Peer
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Failed to add peer");
    return;
  }
}

void loop() {
  // Read 12-bit ADC values (0 to 4095)
  int rawThrottle = analogRead(THROTTLE_PIN);
  int rawSteering = analogRead(STEERING_PIN);

  // Map joystick range to -255 .. +255
  int t = map(rawThrottle, 0, 4095, -255, 255);
  int s = map(rawSteering, 0, 4095, -255, 255);

  // Gear speed limiter (LOW = Low Gear / 60% speed, HIGH = High Gear / 100% speed)
  float speedMultiplier = (digitalRead(GEAR_SW_PIN) == LOW) ? 0.6 : 1.0;

  outgoingData.throttle = (int)(t * speedMultiplier);
  outgoingData.steering = s;

  // Send packet to car
  esp_now_send(broadcastAddress, (uint8_t *)&outgoingData, sizeof(outgoingData));

  delay(20); // 50Hz update rate (well inside the car's 500ms failsafe)
}

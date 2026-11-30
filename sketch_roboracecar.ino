#include <esp_now.h>
#include <WiFi.h>

// --- MOTOR DRIVER PINS ---
// Left BTS7960
#define L_RPWM 25
#define L_LPWM 26
// Right BTS7960
#define R_RPWM 27
#define R_LPWM 14

// --- DATA STRUCTURE (Must match Remote exactly) ---
typedef struct struct_message {
  int throttle;
  int steering;
} struct_message;

struct_message incomingData;
unsigned long lastRecvTime = 0;

// Function to drive a single BTS7960 from -255 (Reverse) to +255 (Forward)
void setMotor(int rpwmPin, int lpwmPin, int speed) {
  speed = constrain(speed, -255, 255);
  if (speed > 0) {
    analogWrite(rpwmPin, speed);
    analogWrite(lpwmPin, 0);
  } else if (speed < 0) {
    analogWrite(rpwmPin, 0);
    analogWrite(lpwmPin, -speed);
  } else {
    analogWrite(rpwmPin, 0);
    analogWrite(lpwmPin, 0);
  }
}

// Function to safely stop all motors instantly
void stopMotors() {
  setMotor(L_RPWM, L_LPWM, 0);
  setMotor(R_RPWM, R_LPWM, 0);
}

// ESP-NOW Receive Callback (Compatible with ESP32 Core v2.x and v3.0+)
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
void OnDataRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
#else
void OnDataRecv(const uint8_t *mac, const uint8_t *data, int len) {
#endif
  memcpy(&incomingData, data, sizeof(incomingData));
  lastRecvTime = millis();
}

void setup() {
  Serial.begin(115200);

  // Configure PWM Pins
  pinMode(L_RPWM, OUTPUT);
  pinMode(L_LPWM, OUTPUT);
  pinMode(R_RPWM, OUTPUT);
  pinMode(R_LPWM, OUTPUT);
  stopMotors();

  // Initialize data
  incomingData.throttle = 0;
  incomingData.steering = 0;

  // Start ESP-NOW Radio
  WiFi.mode(WIFI_STA);
  if (esp_now_init() == ESP_OK) {
    esp_now_register_recv_cb(OnDataRecv);
  }
}

void loop() {
  // SAFETY FAILSAFE: If signal is lost for 500ms, brake instantly.
  if (millis() - lastRecvTime > 500) {
    stopMotors();
    return;
  }

  int t = incomingData.throttle;
  int s = incomingData.steering;

  // DEADZONE: Ignores resting joystick drift smaller than 50
  if (abs(t) < 50) {
    t = 0;
  }
  if (abs(s) < 50) {
    s = 0;
  }

  // STEERING SENSITIVITY: 0.5 = 50% sensitivity for smoother turns
  float steeringSensitivity = 0.5;
  s = (int)(s * steeringSensitivity);

  // Skid-Steer Mixing logic
  int leftSpeed  = constrain(t - s, -255, 255);
  int rightSpeed = constrain(t + s, -255, 255);

  // Command the drivers
  setMotor(L_RPWM, L_LPWM, leftSpeed);
  setMotor(R_RPWM, R_LPWM, rightSpeed);
}

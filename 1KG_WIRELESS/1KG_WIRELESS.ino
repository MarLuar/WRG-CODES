/*
  Dual BTS7960 Motor Control via ESP32 (Wemos D1 R32) with ESP-NOW
*/

#include <esp_now.h>
#include <WiFi.h>

// ── Define Motor Pins ──
const int ML_RPWM_PIN = 16; // Forward
const int ML_LPWM_PIN = 17; // Reverse

const int MR_RPWM_PIN = 33; // Forward
const int MR_LPWM_PIN = 32; // Reverse

// ── PWM Configurations ──
const int PWM_FREQ = 20000;  
const int RESOLUTION = 8;    

// ── ARC TUNING VARIABLE ──
// Adjust this factor between 0.0 and 1.0 to change how sharp the arc is.
// 0.3 = Wide/Gentle Arc | 0.7 = Sharp Arc | 1.0 = Inside wheel completely stops
const float arcSharpness = 0.5; 

typedef struct struct_message {
    char command[16];
    int speed;
    int lBal;
    int rBal;
} struct_message;

struct_message incomingData;

// Forward Declarations
void moveForward(uint8_t speed);
void moveReverse(uint8_t speed);
void turnLeft(uint8_t leftSpeed, uint8_t rightSpeed);
void turnRight(uint8_t leftSpeed, uint8_t rightSpeed);
void moveArcForward(uint8_t speed, bool turnLeftDirection);
void moveArcBackward(uint8_t speed, bool turnLeftDirection);
void stopMotors();

// ── ESP-NOW Data Received Callback ──
void OnDataRecv(const esp_now_recv_info_t * recv_info, const uint8_t *incomingDataPtr, int len) {
  memcpy(&incomingData, incomingDataPtr, sizeof(incomingData));
  
  // Parse commands including the ARC modes
  if (strcmp(incomingData.command, "FORWARD") == 0) {
    moveForward(incomingData.speed);
  } 
  else if (strcmp(incomingData.command, "BACKWARD") == 0) {
    moveReverse(incomingData.speed);
  } 
  else if (strcmp(incomingData.command, "LEFT") == 0) {
    turnLeft(incomingData.speed, incomingData.speed); 
  } 
  else if (strcmp(incomingData.command, "RIGHT") == 0) {
    turnRight(incomingData.speed, incomingData.speed); 
  }
  else if (strcmp(incomingData.command, "FWD_LEFT") == 0) {
    moveArcForward(incomingData.speed, true);
  }
  else if (strcmp(incomingData.command, "FWD_RIGHT") == 0) {
    moveArcForward(incomingData.speed, false);
  }
  else if (strcmp(incomingData.command, "BWD_LEFT") == 0) {
    moveArcBackward(incomingData.speed, true);
  }
  else if (strcmp(incomingData.command, "BWD_RIGHT") == 0) {
    moveArcBackward(incomingData.speed, false);
  }
  else {
    stopMotors();
  }
}

void setup() {
  Serial.begin(115200);

  ledcAttach(ML_RPWM_PIN, PWM_FREQ, RESOLUTION);
  ledcAttach(ML_LPWM_PIN, PWM_FREQ, RESOLUTION);
  ledcAttach(MR_RPWM_PIN, PWM_FREQ, RESOLUTION);
  ledcAttach(MR_LPWM_PIN, PWM_FREQ, RESOLUTION);

  stopMotors();
  WiFi.mode(WIFI_STA);

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }
  
  esp_now_register_recv_cb(OnDataRecv);
  Serial.println("Receiver Ready.");
}

void loop() {
  // Asynchronous execution via hardware callback
}

// ── Core Motor Driving Logic ──

void moveForward(uint8_t speed) {
  ledcWrite(ML_LPWM_PIN, 0); ledcWrite(MR_LPWM_PIN, 0);
  ledcWrite(ML_RPWM_PIN, speed); ledcWrite(MR_RPWM_PIN, speed);
  
  Serial.print("[FORWARD] L-Motor(Fwd): "); Serial.print(speed);
  Serial.print(" | R-Motor(Fwd): "); Serial.println(speed);
}

void moveReverse(uint8_t speed) {
  ledcWrite(ML_RPWM_PIN, 0); ledcWrite(MR_RPWM_PIN, 0);
  ledcWrite(ML_LPWM_PIN, speed); ledcWrite(MR_LPWM_PIN, speed);
  
  Serial.print("[BACKWARD] L-Motor(Rev): "); Serial.print(speed);
  Serial.print(" | R-Motor(Rev): "); Serial.println(speed);
}

void turnLeft(uint8_t leftSpeed, uint8_t rightSpeed) {
  ledcWrite(ML_RPWM_PIN, 0); ledcWrite(MR_LPWM_PIN, 0);
  ledcWrite(ML_LPWM_PIN, leftSpeed); ledcWrite(MR_RPWM_PIN, rightSpeed);
  
  Serial.print("[SPIN LEFT] L-Motor(Rev): "); Serial.print(leftSpeed);
  Serial.print(" | R-Motor(Fwd): "); Serial.println(rightSpeed);
}

void turnRight(uint8_t leftSpeed, uint8_t rightSpeed) {
  ledcWrite(ML_LPWM_PIN, 0); ledcWrite(MR_RPWM_PIN, 0);
  ledcWrite(ML_RPWM_PIN, leftSpeed); ledcWrite(MR_LPWM_PIN, rightSpeed);
  
  Serial.print("[SPIN RIGHT] L-Motor(Fwd): "); Serial.print(leftSpeed);
  Serial.print(" | R-Motor(Rev): "); Serial.println(rightSpeed);
}

// ── Arc Driving Logic ──

void moveArcForward(uint8_t speed, bool turnLeftDirection) {
  uint8_t reducedSpeed = speed * (1.0 - arcSharpness);

  ledcWrite(ML_LPWM_PIN, 0);
  ledcWrite(MR_LPWM_PIN, 0);

  if (turnLeftDirection) {
    // Swapped: Turning left drops speed on the RIGHT wheel
    ledcWrite(ML_RPWM_PIN, speed);
    ledcWrite(MR_RPWM_PIN, reducedSpeed);
    
    Serial.print("[ARC FWD LEFT] L-Motor(Fwd): "); Serial.print(speed);
    Serial.print(" | R-Motor(Fwd-Reduced): "); Serial.println(reducedSpeed);
  } else {
    // Swapped: Turning right drops speed on the LEFT wheel
    ledcWrite(ML_RPWM_PIN, reducedSpeed);
    ledcWrite(MR_RPWM_PIN, speed);
    
    Serial.print("[ARC FWD RIGHT] L-Motor(Fwd-Reduced): "); Serial.print(reducedSpeed);
    Serial.print(" | R-Motor(Fwd): "); Serial.println(speed);
  }
}

void moveArcBackward(uint8_t speed, bool turnLeftDirection) {
  uint8_t reducedSpeed = speed * (1.0 - arcSharpness);

  ledcWrite(ML_RPWM_PIN, 0);
  ledcWrite(MR_RPWM_PIN, 0);

  if (turnLeftDirection) {
    // Swapped: Backward left drops speed on the RIGHT wheel
    ledcWrite(ML_LPWM_PIN, speed);
    ledcWrite(MR_LPWM_PIN, reducedSpeed);
    
    Serial.print("[ARC BWD LEFT] L-Motor(Rev): "); Serial.print(speed);
    Serial.print(" | R-Motor(Rev-Reduced): "); Serial.println(reducedSpeed);
  } else {
    // Swapped: Backward right drops speed on the LEFT wheel
    ledcWrite(ML_LPWM_PIN, reducedSpeed);
    ledcWrite(MR_LPWM_PIN, speed);
    
    Serial.print("[ARC BWD RIGHT] L-Motor(Rev-Reduced): "); Serial.print(reducedSpeed);
    Serial.print(" | R-Motor(Rev): "); Serial.println(speed);
  }
}

void stopMotors() {
  ledcWrite(ML_RPWM_PIN, 0); ledcWrite(ML_LPWM_PIN, 0);
  ledcWrite(MR_RPWM_PIN, 0); ledcWrite(MR_LPWM_PIN, 0);
  
  Serial.println("[STOP] All motors off.");
}
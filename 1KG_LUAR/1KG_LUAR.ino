/*
  Autonomous Sumobot Control via ESP32 (Wemos D1 R32)
  Object Tracking, Multi-Zone Side Evasion & Edge Detection
  
  PINS ASSIGNMENT:
  - Motor Left (ML):  RPWM = GPIO 16, LPWM = GPIO 17
  - Motor Right (MR): RPWM = GPIO 33, LPWM = GPIO 32
  - Sensors:
      * GPIO 34 - RIGHT SHARP        (Analog)
      * GPIO 35 - FRONT SHARP        (Analog)
      * GPIO 25 - LEFT SHARP         (Analog)
      * GPIO 26 - LEFT IR            (Edge Sensor)
      * GPIO 13 - RIGHT IR           (Edge Sensor)
      * GPIO 14 - LEFT SIDE EVADE    (Analog Sharp)
      * GPIO 27 - RIGHT SIDE EVADE   (Analog Sharp)
*/

// ── Define Motor Pins ──
const int ML_RPWM_PIN = 16; 
const int ML_LPWM_PIN = 17; 
const int MR_RPWM_PIN = 33; 
const int MR_LPWM_PIN = 32; 

// ── Define Sensor Pins ──
const int RIGHT_SHARP_PIN = 34;
const int FRONT_SHARP_PIN = 35;
const int LEFT_SHARP_PIN  = 25;
const int LEFT_IR_PIN     = 26;
const int RIGHT_IR_PIN    = 13;
const int LEFT_EVADE_PIN  = 27; 
const int RIGHT_EVADE_PIN = 14; 

// ── PWM Configurations ──
const int PWM_FREQ = 20000;  // 20 kHz ultrasonic frequency
const int RESOLUTION = 8;    // 8-bit (0 - 255)

// ── Autonomous Speed Tuning ──
const uint8_t MIN_SPEED    = 60;   // Starting speed for forward acceleration
const uint8_t TURN_SPEED   = 150;  // Speed during turning (No acceleration applied)
const uint8_t NORMAL_SPEED = 70;   // Cruising speed baseline
const uint8_t RAM_SPEED    = 100;  // Max power when target is locked in front
const uint8_t ESCAPE_SPEED = 100;  // Maximum power used for ring recovery

// ── Smooth Acceleration Variables ──
unsigned long accelStartTime = 0;
const unsigned long ACCEL_DURATION = 400; // Time (ms) to transition from MIN_SPEED to RAM_SPEED
uint8_t lastTargetSpeed = 0;

// ── Startup Arc Variables ──
bool startupDone = false;
unsigned long startupStartTime = 0;
const unsigned long STARTUP_ARC_DURATION = 500; // 1 second opening move

// ── Sensor Thresholds ──
const int SHARP_THRESHOLD     = 200; 
const int IR_THRESHOLD        = 400;  // Value below indicates ring edge/white line
const int TRACK_MIN_THRESHOLD = 400;  // Lower limit for side tracking
const int EVADE_MAX_THRESHOLD = 1500; // Panic threshold for side evasion

// Forward Declarations
void moveForward(uint8_t speed);
void moveReverse(uint8_t speed);
void turnLeft(uint8_t leftSpeed, uint8_t rightSpeed);
void turnRight(uint8_t leftSpeed, uint8_t rightSpeed);
void stopMotors();
uint8_t calculateAcceleration(uint8_t targetSpeed);

void setup() {
  // Configure PWM channels and attach Motor pins
  ledcAttach(ML_RPWM_PIN, PWM_FREQ, RESOLUTION);
  ledcAttach(ML_LPWM_PIN, PWM_FREQ, RESOLUTION);
  ledcAttach(MR_RPWM_PIN, PWM_FREQ, RESOLUTION);
  ledcAttach(MR_LPWM_PIN, PWM_FREQ, RESOLUTION);

  // Configure Sensor Inputs
  pinMode(LEFT_SHARP_PIN, INPUT);
  pinMode(FRONT_SHARP_PIN, INPUT);
  pinMode(RIGHT_SHARP_PIN, INPUT);
  pinMode(LEFT_IR_PIN, INPUT);
  pinMode(RIGHT_IR_PIN, INPUT);
  pinMode(LEFT_EVADE_PIN, INPUT);
  pinMode(RIGHT_EVADE_PIN, INPUT);

  // Force safe startup state
  stopMotors();
  delay(1000);
  // Record the exact time the bot boots/starts matches
  startupStartTime = millis();
}

void loop() {
  // ── STARTUP STRATEGY: 1-Second Forward Left Arc ──
  if (!startupDone) {
    if (millis() - startupStartTime < STARTUP_ARC_DURATION) {
      // To arc forward-left, the left wheel moves forward slower than the right wheel.
      // Modulating left wheel down (e.g., 150) allows a smooth, fast sweeping arc at full 255 right power.
      // If you meant a hard spin on a dime instead, change this to: turnLeft(255, 255);
      ledcWrite(ML_RPWM_PIN, 0);
      ledcWrite(ML_LPWM_PIN, 150); // Left motor forward at partial speed
      ledcWrite(MR_RPWM_PIN, 0);
      ledcWrite(MR_LPWM_PIN, 255); // Right motor forward at maximum speed
      return;                      // Bypass all sensor checks during this initial 1 second
    } else {
      startupDone = true;          // Initial move finished, hand control over to normal routine
    }
  }

  // Read Edge/IR Sensors
  int leftIR  = analogRead(LEFT_IR_PIN);
  int rightIR = analogRead(RIGHT_IR_PIN);

  // ── PRIORITY 1: Edge Avoidance (Absolute Highest Priority) ──
  if (leftIR < IR_THRESHOLD || rightIR < IR_THRESHOLD) {
    lastTargetSpeed = 0; // Reset acceleration memory
    
    stopMotors();
    delay(5); // Ultra-short pause to protect motor drivers from back-EMF current spikes
    
    moveReverse(ESCAPE_SPEED);
    delay(130);
    stopMotors();
    delay(50);
    turnRight(ESCAPE_SPEED, ESCAPE_SPEED);
    delay(150);
    stopMotors();
    delay(5);
    return; 
  }

  // Read Side Evasion/Flank Sensors
  int leftEvadeVal  = analogRead(LEFT_EVADE_PIN);
  int rightEvadeVal = analogRead(RIGHT_EVADE_PIN);

  // ── PRIORITY 2: Absolute Side Evasion Zone (> 1500) ──
  if (leftEvadeVal >= EVADE_MAX_THRESHOLD || rightEvadeVal >= EVADE_MAX_THRESHOLD) {
    lastTargetSpeed = 0; 
    moveReverse(ESCAPE_SPEED);
    delay(100); // Quick escape execution burst
    return;
  }

  // Read Main Front/Diagonal Target Trackers
  int leftSharp  = analogRead(LEFT_SHARP_PIN);
  int frontSharp = analogRead(FRONT_SHARP_PIN);
  int rightSharp = analogRead(RIGHT_SHARP_PIN);

  // ── PRIORITY 3: Front Target Lock (Engage Ram Acceleration) ──
  if (frontSharp > SHARP_THRESHOLD) {
    uint8_t rampedSpeed = calculateAcceleration(RAM_SPEED);
    moveForward(rampedSpeed);
  } 
  // ── PRIORITY 4: Diagonal Target Tracking ──
  else if (leftSharp > SHARP_THRESHOLD) {
    lastTargetSpeed = 0; 
    turnLeft(TURN_SPEED, TURN_SPEED);
  } 
  else if (rightSharp > SHARP_THRESHOLD) { // Added missing check for the right sensor!
    lastTargetSpeed = 0;
    turnRight(TURN_SPEED, TURN_SPEED);
  }
  // ── PRIORITY 5: Side Flank Tracking Zone (400 to 1500) ──
  else if (leftEvadeVal > TRACK_MIN_THRESHOLD && leftEvadeVal < EVADE_MAX_THRESHOLD) {
    lastTargetSpeed = 0; 
    turnLeft(TURN_SPEED, TURN_SPEED);
  } 
  else if (rightEvadeVal > TRACK_MIN_THRESHOLD && rightEvadeVal < EVADE_MAX_THRESHOLD) {
    lastTargetSpeed = 0; 
    turnRight(TURN_SPEED, TURN_SPEED);
  } 
  // ── PRIORITY 6: Neutral Search Mode (Cruise Strategy) ──
  else {
    lastTargetSpeed = 0; 
    moveForward(NORMAL_SPEED);
  }

  delay(20); // Loop stability delay
}

// ── Non-Blocking Acceleration Profile ──
uint8_t calculateAcceleration(uint8_t targetSpeed) {
  unsigned long currentTime = millis();

  if (targetSpeed != lastTargetSpeed) {
    accelStartTime = currentTime;
    lastTargetSpeed = targetSpeed;
  }

  unsigned long elapsedTime = currentTime - accelStartTime;

  if (elapsedTime >= ACCEL_DURATION) {
    return targetSpeed;
  }

  if (targetSpeed <= MIN_SPEED) {
    return targetSpeed;
  }

  float progress = (float)elapsedTime / (float)ACCEL_DURATION;
  uint8_t calculatedSpeed = MIN_SPEED + (uint8_t)((targetSpeed - MIN_SPEED) * progress);

  return calculatedSpeed;
}

// ── Core Motor Driver Hardware Control ──

void moveReverse(uint8_t speed) {
  ledcWrite(ML_LPWM_PIN, 0);
  ledcWrite(MR_LPWM_PIN, 0);
  ledcWrite(ML_RPWM_PIN, speed);
  ledcWrite(MR_RPWM_PIN, speed);
}

void moveForward(uint8_t speed) {
  ledcWrite(ML_RPWM_PIN, 0);
  ledcWrite(MR_RPWM_PIN, 0);
  ledcWrite(ML_LPWM_PIN, speed);
  ledcWrite(MR_LPWM_PIN, speed);
}

void turnLeft(uint8_t leftSpeed, uint8_t rightSpeed) {
  ledcWrite(ML_RPWM_PIN, 0);
  ledcWrite(ML_LPWM_PIN, leftSpeed);  
  ledcWrite(MR_LPWM_PIN, 0);
  ledcWrite(MR_RPWM_PIN, rightSpeed); 
}

void turnRight(uint8_t leftSpeed, uint8_t rightSpeed) {
  ledcWrite(ML_LPWM_PIN, 0);
  ledcWrite(ML_RPWM_PIN, leftSpeed);  
  ledcWrite(MR_RPWM_PIN, 0);
  ledcWrite(MR_LPWM_PIN, rightSpeed); 
}

void stopMotors() {
  ledcWrite(ML_RPWM_PIN, 0);
  ledcWrite(ML_LPWM_PIN, 0);
  ledcWrite(MR_RPWM_PIN, 0);
  ledcWrite(MR_LPWM_PIN, 0);
}
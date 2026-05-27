#define MOTOR_A1_PIN 7
#define MOTOR_B1_PIN  8
#define MOTOR_A2_PIN 4
#define MOTOR_B2_PIN 9
#define PWM_MOTOR_1 5
#define PWM_MOTOR_2 6

// Speeds (0 to 255)
const int normalSpeed = 20; 
const int fastSpeed = 255;
const int turnSpeed = 25; 

// --- SENSOR CONFIGURATION VARIABLES ---
const int scanThreshold = 250;      // Sharp side sensor threshold
const int frontThreshold = 100;     // Front IR threshold (triggered when LESS than 100)

// --- DUAL SENSOR ACCELERATION VARIABLES ---
int boostSpeed = normalSpeed;       
unsigned long lastBoostTime = 0;
const int boostInterval = 10;       
const int boostStep = 5;            

void setup() {
  // Initialize motor pins as outputs
  pinMode(MOTOR_A1_PIN, OUTPUT);
  pinMode(MOTOR_B1_PIN, OUTPUT);
  pinMode(MOTOR_A2_PIN, OUTPUT);
  pinMode(MOTOR_B2_PIN, OUTPUT);
  pinMode(PWM_MOTOR_1, OUTPUT);
  pinMode(PWM_MOTOR_2, OUTPUT);

  // Ensure motors are completely stopped at startup
  analogWrite(PWM_MOTOR_1, 0);
  analogWrite(PWM_MOTOR_2, 0);

  // --- ACTIVE 5-SECOND SNAPSHOT WINDOW ---
  bool anySensorTriggeredDuringCountdown = false;
  unsigned long startupTimerStart = millis();

  // Actively monitor the surroundings for exactly 5000 milliseconds
  while (millis() - startupTimerStart < 5000) {
    int checkFront = analogRead(A5);
    int checkLeft = analogRead(A4);
    int checkRight = analogRead(A3);

    if ((checkFront < frontThreshold) || (checkLeft > scanThreshold) || (checkRight > scanThreshold)) {
      anySensorTriggeredDuringCountdown = true;
    }
    delay(10); 
  }

  // --- PATH B: BLOCKING FORWARD ACCELERATION SPRINT (500ms BLIND) ---
  unsigned long runStart = millis();
  int startSpeed = normalSpeed;
  
  // Smoothly step speed up to fastSpeed while driving blind for 500ms
  while (millis() - runStart < 500) {
    setForwardPins();
    analogWrite(PWM_MOTOR_1, startSpeed);
    analogWrite(PWM_MOTOR_2, startSpeed);
    
    delay(boostInterval); // Hard delay step for acceleration ramping
    if (startSpeed < fastSpeed) {
      startSpeed = min(startSpeed + boostStep, fastSpeed);
    }
  }
  
  // Terminate sprint with an active brake before passing to void loop()
  activeBrake(150); 
}

void loop() {
  // Read all three sensors
  int frontIR = analogRead(A5);
  int leftSharp = analogRead(A4);
  int rightSharp = analogRead(A3);

  // --- STANDARD NAVIGATION BEHAVIOR ---
  
  // --- CRITICAL CONDITION 1: Front obstacle emergency escape ---
  if (frontIR < frontThreshold) {
    activeBrake(20);                 // Sharp, quick tap on the brakes
    moveBackward(100, 200);          // Backup at speed 100 for 200ms
    activeBrake(20);                 // Hard stop
    turnRight(255, 255, 40);         // Hard spin right for 40ms
    boostSpeed = normalSpeed;        // Reset the boost tracker
  }
  
  // --- CONDITION 2: Both Side Sensors Detect Something [ACCELERATING] ---
  else if (leftSharp > scanThreshold && rightSharp > scanThreshold) {
    if (millis() - lastBoostTime >= boostInterval) {
      lastBoostTime = millis();
      if (boostSpeed < fastSpeed) {
        boostSpeed = min(boostSpeed + boostStep, fastSpeed);
      }
    }
    moveForward(boostSpeed, boostSpeed); 
  }
  
  // --- CONDITION 3: ONLY Left Sensor Detects Something (Turn Left) ---
  else if (leftSharp > scanThreshold) {
    boostSpeed = normalSpeed;        
    setLeftTurnPins();
    analogWrite(PWM_MOTOR_1, turnSpeed * 2);
    analogWrite(PWM_MOTOR_2, turnSpeed);
  }
  
  // --- CONDITION 4: ONLY Right Sensor Detects Something (Turn Right) ---
  else if (rightSharp > scanThreshold) {
    boostSpeed = normalSpeed;        
    setRightTurnPins();
    analogWrite(PWM_MOTOR_1, turnSpeed);
    analogWrite(PWM_MOTOR_2, turnSpeed * 2);
  }
  
  // --- CONDITION 5: Standard forward cruise (No sensors triggered) ---
  else {
    boostSpeed = normalSpeed;        
    moveForward(normalSpeed, normalSpeed);
  }
}

// ==========================================
// MOTOR DIRECTION CONTROL PIN SETTERS
// ==========================================

void setForwardPins() {
  digitalWrite(MOTOR_A1_PIN, LOW);
  digitalWrite(MOTOR_B1_PIN, HIGH);
  digitalWrite(MOTOR_A2_PIN, HIGH);
  digitalWrite(MOTOR_B2_PIN, LOW);
}

void setBackwardPins() {
  digitalWrite(MOTOR_A1_PIN, HIGH);
  digitalWrite(MOTOR_B1_PIN, LOW);
  digitalWrite(MOTOR_A2_PIN, LOW);
  digitalWrite(MOTOR_B2_PIN, HIGH);
}

void setLeftTurnPins() {
  digitalWrite(MOTOR_A1_PIN, LOW);
  digitalWrite(MOTOR_B1_PIN, HIGH);
  digitalWrite(MOTOR_A2_PIN, LOW);
  digitalWrite(MOTOR_B2_PIN, HIGH);
}

void setRightTurnPins() {
  digitalWrite(MOTOR_A1_PIN, HIGH);
  digitalWrite(MOTOR_B1_PIN, LOW);
  digitalWrite(MOTOR_A2_PIN, HIGH);
  digitalWrite(MOTOR_B2_PIN, LOW);
}

// ==========================================
// MOVEMENT EXECUTION FUNCTIONS
// ==========================================

void moveForward(int speed1, int speed2) {
  setForwardPins();
  analogWrite(PWM_MOTOR_1, speed1);
  analogWrite(PWM_MOTOR_2, speed2);
}

void moveBackward(int speed, int durationMs) {
  setBackwardPins();
  analogWrite(PWM_MOTOR_1, speed);
  analogWrite(PWM_MOTOR_2, speed);
  delay(durationMs);
}

void turnRight(int speed1, int speed2, int durationMs) {
  setRightTurnPins();
  analogWrite(PWM_MOTOR_1, speed1);
  analogWrite(PWM_MOTOR_2, speed2);
  delay(durationMs);
}

void activeBrake(int durationMs) {
  digitalWrite(MOTOR_A1_PIN, HIGH);
  digitalWrite(MOTOR_B1_PIN, HIGH);
  digitalWrite(MOTOR_A2_PIN, HIGH);
  digitalWrite(MOTOR_B2_PIN, HIGH);
  analogWrite(PWM_MOTOR_1, 255);
  analogWrite(PWM_MOTOR_2, 255);
  delay(durationMs);
}
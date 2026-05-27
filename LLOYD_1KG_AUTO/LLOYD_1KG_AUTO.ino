#define MOTOR_A1_PIN 7
#define MOTOR_B1_PIN 8
#define MOTOR_A2_PIN 4
#define MOTOR_B2_PIN 9
#define PWM_MOTOR_1 5
#define PWM_MOTOR_2 6

const int motorCorrection = 0;
const int arcSharpness  = 2;

const int frontSensor = A5;
const int leftSensor  = A4;
const int rightSensor = A3;
const int leftIR      = 2; 
const int rightIR     = A2;
const int frontRightSensor = A0;  
const int frontLeftSensor = A1;

const int sensorThreshold = 300;
const int closeRightThreshold = 650;
const int closeLeftThreshold = 450;
const int irThreshold = 100;

unsigned long sideDetectionTime = 0;

// --- Speed Constants ---
const int maxSpeed = 60;
const int turnSpeed = 100; //160
const int microTurnSpeed = 45;    

// --- Acceleration Variables ---
const int minPushSpeed = 50;   // Starting speed for attack
const int maxPushSpeed = 255;  // Peak speed for attack  
const int accelTime = 500;    // Time in ms to reach max speed 
unsigned long attackStartTime = 0; // Tracks when the front sensor first saw target

int arcMode = 0; 

void setup() {
  pinMode(MOTOR_A1_PIN, OUTPUT);
  pinMode(MOTOR_B1_PIN, OUTPUT);
  pinMode(MOTOR_A2_PIN, OUTPUT);
  pinMode(MOTOR_B2_PIN, OUTPUT);
  pinMode(PWM_MOTOR_1, OUTPUT);
  pinMode(PWM_MOTOR_2, OUTPUT);
  stopMotors();
  
  // --- 5 Second Active Monitoring Phase ---
  unsigned long startupTimer = millis();
  int detectedAttack = 0; // 0 = None, 1 = Front, 2 = Left, 3 = Right

  // This loop will run for exactly 1000ms based on your baseline condition
  while (millis() - startupTimer < 1000) {
    int valFront = analogRead(frontSensor);
    int valLeft  = analogRead(leftSensor);
    int valRight = analogRead(rightSensor);

    // Update the detected attack based on current sensor readings
    if (valFront > sensorThreshold) {
      detectedAttack = 1;
    } 
    else if (valLeft > (sensorThreshold - 120)) {
      detectedAttack = 2;
    } 
    else if (valRight > sensorThreshold) {
      detectedAttack = 3;
    }
    
    delay(500); // Stability delay
  }

  // --- Startup Timer is UP: Execute the Attack ---
  switch (detectedAttack) {
    case 1:
      // ----- ATTACK 1 (Front Detected) -----
      accelerate(3, 255, 70); 
      stopMotors();
      delay(300);  
      rampArc(true, 50, 255, 400, 2); 
      stopMotors();
      delay(400);
      accelerate(3, 255, 20);
      stopMotors();
      break;

    case 2:
      // ----- ATTACK 2 (Left Detected) -----
      accelerate(3, 255, 100);
      stopMotors();
      delay(300);
      moveForward(255);
      delay(200);
      stopMotors();
      delay(200);
      break;

    case 3:
      // ----- ATTACK 3 (Right Detected) -----
      accelerate(3, 255, 70); 
      stopMotors();
      delay(300);
      accelerate(1, 255, 50); 
      rampArc(true, 50, 255, 350, 3.3);
      stopMotors();
      break;

    default:
      // ----- DEFAULT (Nothing Detected) -----
      accelerate(3, 255, 110);
      stopMotors();
      delay(300);
      break;
  }
}


void loop() {
  int valFront      = analogRead(frontSensor);
  int valLeft       = analogRead(leftSensor);
  int valRight      = analogRead(rightSensor);
  int valFrontRight = analogRead(frontRightSensor);
  int valFrontLeft  = analogRead(frontLeftSensor);
  int valLeftIR     = digitalRead(leftIR);
  int valRightIR    = analogRead(rightIR);
  
  // 1. Safety/Edge Detection
  if (valLeftIR == LOW) {
    attackStartTime = 0; // Reset acceleration
    moveBackward(maxSpeed);
    delay(100);
    moveRight(255);
    delay(35);
    stopMotors();
    delay(200);
    arcMode = 1;
  }
  else if (valRightIR < irThreshold) {
    attackStartTime = 0; // Reset acceleration
    moveBackward(maxSpeed);
    delay(100);
    moveLeft(255);
    delay(35);
    stopMotors();
    delay(200);
    arcMode = 2;
  }
  else if (valRightIR < irThreshold && valLeftIR == LOW)  {
    attackStartTime = 0; // Reset acceleration
    moveBackward(maxSpeed);
    delay(100);
    moveLeft(255);
    delay(20);
    turnForwardLeftArc(maxSpeed, 2);
  }  
  
  // 2. Direct Front Detection (With Acceleration)
  if (valFront > sensorThreshold) {
    arcMode = 0;
    if (attackStartTime == 0) attackStartTime = millis();
    unsigned long elapsed = millis() - attackStartTime;
    int currentPushSpeed;
    if (elapsed >= accelTime) {
      currentPushSpeed = maxPushSpeed;
    } else {
      currentPushSpeed = minPushSpeed + (int)((float)elapsed / accelTime * (maxPushSpeed - minPushSpeed));
    }
    moveForward(currentPushSpeed);
  }

  // 3. Side & Front-Side Detection Logic
  else {
    attackStartTime = 0; 

    // --- LOGIC: SIDE SENSOR DETECTION ---
    if (valLeft > (sensorThreshold - 120) && valLeft < closeLeftThreshold) {
      sideDetectionTime = millis(); 
      moveLeft(turnSpeed);
      delay(40);
    }
    else if (valRight > sensorThreshold && valRight < closeRightThreshold) {
      sideDetectionTime = millis(); 
      moveRight(turnSpeed);
      delay(40);
    }
    
    // --- LOGIC: FRONT-SIDE SENSORS (With 1000ms Ignore Filter) ---
    else if (millis() - sideDetectionTime > 1000 && valFrontRight > (sensorThreshold  + 100)) {
      arcMode = 0;
      moveRight(microTurnSpeed);
    }
    else if (millis() - sideDetectionTime > 1000 && valFrontLeft > (sensorThreshold + 150)) {
      arcMode = 0;
      moveLeft(microTurnSpeed);
    }

    // 4. Default Navigation / Arc Modes
    else if (arcMode == 1) {
      turnForwardRightArc(maxSpeed, 2);
    }
    else if (arcMode == 2) {
      turnForwardLeftArc(maxSpeed, 2);
    }
    else if (valLeft > closeLeftThreshold || valRight > closeRightThreshold) {
      moveBackward(maxSpeed);
      delay(100);
    }
    else {
      moveForward(30);
    }
  }
}

// --- Arc Ramping Helper ---
void rampArc(bool isLeft, int startSpeed, int targetSpeed, int durationMs, int arcSharpness) {
  unsigned long startTime = millis();
  
  while (millis() - startTime < durationMs) {
    int currentSpeed = map(millis() - startTime, 0, durationMs, startSpeed, targetSpeed);
    
    if (isLeft) {
      turnForwardLeftArc(currentSpeed, arcSharpness);
    } else {
      turnForwardRightArc(currentSpeed, arcSharpness);
    }
    delay(5); 
  }
  
  if (isLeft) {
    turnForwardLeftArc(targetSpeed, arcSharpness);
  } else {
    turnForwardRightArc(targetSpeed, arcSharpness);
  }
}

// --- Acceleration Helper ---
void accelerate(int direction, int targetSpeed, int durationMs) {
  int startSpeed = 0; 
  unsigned long startTime = millis();
  
  while (millis() - startTime < durationMs) {
    int currentSpeed = map(millis() - startTime, 0, durationMs, startSpeed, targetSpeed);
    
    switch (direction) {
      case 1: moveForward(currentSpeed);  break;
      case 2: moveBackward(currentSpeed); break;
      case 3: moveLeft(currentSpeed);     break;
      case 4: moveRight(currentSpeed);    break;
    }
    delay(5); 
  }
  
  switch (direction) {
    case 1: moveForward(targetSpeed);  break;
    case 2: moveBackward(targetSpeed); break;
    case 3: moveLeft(targetSpeed);     break;
    case 4: moveRight(targetSpeed);    break;
  }
}

// --- CORRECTED MOVEMENT FUNCTIONS ---

void moveForward(int speed) {
  digitalWrite(MOTOR_A1_PIN, HIGH);
  digitalWrite(MOTOR_B1_PIN, LOW);
  digitalWrite(MOTOR_A2_PIN, LOW);
  digitalWrite(MOTOR_B2_PIN, HIGH);
  analogWrite(PWM_MOTOR_1, speed);
  analogWrite(PWM_MOTOR_2, speed - motorCorrection);
}

void moveBackward(int speed) {
  digitalWrite(MOTOR_A1_PIN, LOW);
  digitalWrite(MOTOR_B1_PIN, HIGH);
  digitalWrite(MOTOR_A2_PIN, HIGH);
  digitalWrite(MOTOR_B2_PIN, LOW);
  analogWrite(PWM_MOTOR_1, speed);
  analogWrite(PWM_MOTOR_2, speed - motorCorrection);
}

void moveLeft(int speed) {
  digitalWrite(MOTOR_A1_PIN, LOW);
  digitalWrite(MOTOR_B1_PIN, HIGH);
  digitalWrite(MOTOR_A2_PIN, LOW);
  digitalWrite(MOTOR_B2_PIN, HIGH);
  analogWrite(PWM_MOTOR_1, speed);
  analogWrite(PWM_MOTOR_2, speed - motorCorrection);
}

void moveRight(int speed) {
  digitalWrite(MOTOR_A1_PIN, HIGH);
  digitalWrite(MOTOR_B1_PIN, LOW);
  digitalWrite(MOTOR_A2_PIN, HIGH);
  digitalWrite(MOTOR_B2_PIN, LOW);
  analogWrite(PWM_MOTOR_1, speed);
  analogWrite(PWM_MOTOR_2, speed - motorCorrection);
}

// Adjusted to use the correct forward pin orientation
void turnForwardRightArc(int speed, int arcSharpness) {
  digitalWrite(MOTOR_A1_PIN, HIGH);
  digitalWrite(MOTOR_B1_PIN, LOW);
  digitalWrite(MOTOR_A2_PIN, LOW);
  digitalWrite(MOTOR_B2_PIN, HIGH);
  analogWrite(PWM_MOTOR_1, speed);
  analogWrite(PWM_MOTOR_2, speed / arcSharpness);
}

// Adjusted to use the correct forward pin orientation
void turnForwardLeftArc(int speed, int arcSharpness) {
  digitalWrite(MOTOR_A1_PIN, HIGH);
  digitalWrite(MOTOR_B1_PIN, LOW);
  digitalWrite(MOTOR_A2_PIN, LOW);
  digitalWrite(MOTOR_B2_PIN, HIGH);
  analogWrite(PWM_MOTOR_1, speed / arcSharpness);
  analogWrite(PWM_MOTOR_2, speed);
}

void stopMotors() {
  digitalWrite(MOTOR_A1_PIN, HIGH);
  digitalWrite(MOTOR_B1_PIN, HIGH);
  digitalWrite(MOTOR_A2_PIN, HIGH);
  digitalWrite(MOTOR_B2_PIN, LOW);
  analogWrite(PWM_MOTOR_1, 0);
  analogWrite(PWM_MOTOR_2, 0);
}
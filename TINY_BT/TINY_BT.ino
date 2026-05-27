#include <SoftwareSerial.h>

#define MOTOR_A1_PIN 7
#define MOTOR_B1_PIN  8
#define MOTOR_A2_PIN 4
#define MOTOR_B2_PIN 9
#define PWM_MOTOR_1 5
#define PWM_MOTOR_2 6

// SoftwareSerial (Rx on Arduino Pin 10, Tx on Arduino Pin 11)
// Connects to HC-05 (Tx, Rx) -> Don't forget the voltage divider on Arduino pin 11!
SoftwareSerial BTSerial(10, 11); 

// Speeds (0 to 255)
const int normalSpeed = 20; 
const int fastSpeed = 50;   
const int turnSlowSpeed = 5; 

// State variables
char btCommand = 'S';       // Stores current Bluetooth instruction (Default to Stop)
bool autonomousMode = false; // Starts in Manual/Bluetooth mode by default

void setup() {
  // Initialize motor pins as outputs
  pinMode(MOTOR_A1_PIN, OUTPUT);
  pinMode(MOTOR_B1_PIN, OUTPUT);
  pinMode(MOTOR_A2_PIN, OUTPUT);
  pinMode(MOTOR_B2_PIN, OUTPUT);
  pinMode(PWM_MOTOR_1, OUTPUT);
  pinMode(PWM_MOTOR_2, OUTPUT);
  
  // Initialize Bluetooth Serial
  BTSerial.begin(9600);
}

void loop() {
  // Check for incoming Bluetooth data from the app
  if (BTSerial.available()) {
    btCommand = BTSerial.read();
    
    // Toggle Modes if specific characters are received
    if (btCommand == 'X' || btCommand == 'x') {
      autonomousMode = true;
    } else if (btCommand == 'M' || btCommand == 'm') {
      autonomousMode = false;
      stopMotors(); // Safe stop when switching back to manual
    }
  }

  // Choose behavior based on active mode
  if (autonomousMode) {
    runAutonomousSensors();
  } else {
    runManualControl(btCommand);
  }

  delay(30); // Small delay for system stability
}

// --- MODE A: MANUAL BLUETOOTH CONTROL ---
// Standard direction mappings used by most Arduino Bluetooth Joypad Apps
void runManualControl(char command) {
  switch (command) {
    case 'F': // Move Forward
      digitalWrite(MOTOR_A1_PIN, HIGH);
      digitalWrite(MOTOR_B1_PIN, LOW);
      digitalWrite(MOTOR_A2_PIN, HIGH);
      digitalWrite(MOTOR_B2_PIN, LOW);
      analogWrite(PWM_MOTOR_1, fastSpeed);
      analogWrite(PWM_MOTOR_2, fastSpeed - 1.5);
      break;
      
    case 'B': // Move Backward
      digitalWrite(MOTOR_A1_PIN, LOW);
      digitalWrite(MOTOR_B1_PIN, HIGH);
      digitalWrite(MOTOR_A2_PIN, LOW);
      digitalWrite(MOTOR_B2_PIN, HIGH);
      analogWrite(PWM_MOTOR_1, fastSpeed);
      analogWrite(PWM_MOTOR_2, fastSpeed - 3);
      break;
      
    case 'L': // Hard Turn Left (Pivot)
      digitalWrite(MOTOR_A1_PIN, LOW);
      digitalWrite(MOTOR_B1_PIN, HIGH);
      digitalWrite(MOTOR_A2_PIN, HIGH);
      digitalWrite(MOTOR_B2_PIN, LOW);
      analogWrite(PWM_MOTOR_1, fastSpeed);
      analogWrite(PWM_MOTOR_2, fastSpeed - 3);
      break;
      
    case 'R': // Hard Turn Right (Pivot)
      digitalWrite(MOTOR_A1_PIN, HIGH);
      digitalWrite(MOTOR_B1_PIN, LOW);
      digitalWrite(MOTOR_A2_PIN, LOW);
      digitalWrite(MOTOR_B2_PIN, HIGH);
      analogWrite(PWM_MOTOR_1, fastSpeed);
      analogWrite(PWM_MOTOR_2, fastSpeed - 3);
      break;
      
    case 'S': // Stop
    default:
      stopMotors();
      break;
  }
}

// --- MODE B: AUTONOMOUS SENSOR CONTROL ---
void runAutonomousSensors() {
  // Read all three sensors
  int frontIR = analogRead(A5);
  int leftSharp = analogRead(A4);
  int rightSharp = analogRead(A3);

  // --- CRITICAL CONDITION 1: Front obstacle emergency escape ---
  if (frontIR < 100) {
    // 1. Move Backward (200ms)
    digitalWrite(MOTOR_A1_PIN, LOW);
    digitalWrite(MOTOR_B1_PIN, HIGH);
    digitalWrite(MOTOR_A2_PIN, LOW);
    digitalWrite(MOTOR_B2_PIN, HIGH);
    analogWrite(PWM_MOTOR_1, fastSpeed);
    analogWrite(PWM_MOTOR_2, fastSpeed - 3);
    delay(200);
    
    // 2. Hard Turn Right (200ms)
    digitalWrite(MOTOR_A1_PIN, HIGH);
    digitalWrite(MOTOR_B1_PIN, LOW);
    digitalWrite(MOTOR_A2_PIN, LOW);
    digitalWrite(MOTOR_B2_PIN, HIGH);
    analogWrite(PWM_MOTOR_1, fastSpeed);
    analogWrite(PWM_MOTOR_2, fastSpeed - 3);
    delay(200);
  }
  
  // --- CONDITION 2: Both Side Sensors Detect Something (> 250) ---
  else if (leftSharp > 250 && rightSharp > 250) {
    digitalWrite(MOTOR_A1_PIN, HIGH);
    digitalWrite(MOTOR_B1_PIN, LOW);
    digitalWrite(MOTOR_A2_PIN, HIGH);
    digitalWrite(MOTOR_B2_PIN, LOW);
    analogWrite(PWM_MOTOR_1, fastSpeed);
    analogWrite(PWM_MOTOR_2, fastSpeed - 1.5);
  }
  
  // --- CONDITION 3: ONLY Left Sensor Detects Something ---
  else if (leftSharp > 250) {
    digitalWrite(MOTOR_A1_PIN, HIGH);
    digitalWrite(MOTOR_B1_PIN, LOW);
    digitalWrite(MOTOR_A2_PIN, HIGH);
    digitalWrite(MOTOR_B2_PIN, LOW);
    analogWrite(PWM_MOTOR_1, fastSpeed - 25);
    analogWrite(PWM_MOTOR_2, fastSpeed);
  }
  
  // --- CONDITION 4: ONLY Right Sensor Detects Something ---
  else if (rightSharp > 250) {
    digitalWrite(MOTOR_A1_PIN, HIGH);
    digitalWrite(MOTOR_B1_PIN, LOW);
    digitalWrite(MOTOR_A2_PIN, HIGH);
    digitalWrite(MOTOR_B2_PIN, LOW);
    analogWrite(PWM_MOTOR_1, fastSpeed);
    analogWrite(PWM_MOTOR_2, fastSpeed - 25);
  }
  
  // --- CONDITION 5: Standard forward cruise ---
  else {
    digitalWrite(MOTOR_A1_PIN, HIGH);
    digitalWrite(MOTOR_B1_PIN, LOW);
    digitalWrite(MOTOR_A2_PIN, HIGH);
    digitalWrite(MOTOR_B2_PIN, LOW);
    analogWrite(PWM_MOTOR_1, normalSpeed);
    analogWrite(PWM_MOTOR_2, normalSpeed - 1.5);
  }
}

void stopMotors() {
  analogWrite(PWM_MOTOR_1, 0);
  analogWrite(PWM_MOTOR_2, 0);
}
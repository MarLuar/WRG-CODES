#include <esp_now.h>
#include <WiFi.h>

// ── Button Pins ──
#define BTN_FWD  26
#define BTN_BWD  17
#define BTN_LFT  27
#define BTN_RGT  25

// CC:DB:A7:2F:3F:44
uint8_t broadcastAddress[] = {0xCC, 0xDB, 0xA7, 0x2F, 0x3F, 0x44};

typedef struct struct_message {
    char command[16];
    int speed;
    int lBal;
    int rBal;
} struct_message;

struct_message myData;
esp_now_peer_info_t peerInfo;

// ── Speed & Acceleration Settings ──
const int minStartSpeed = 100;  
const int targetSpeed = 255; 
const int fixedTurnSpeed = 150;  // <-- This fixed speed now ONLY applies to pure LEFT and RIGHT spins

float currentAccelSpeed = 0;   
unsigned long lastUpdate = 0;
const float straightAccelRate = 0.8; // 0 to 255 in 500ms

int leftBalance = 0;    
int rightBalance = 0;

void setup() {
  Serial.begin(115200);
  pinMode(BTN_FWD, INPUT_PULLUP);
  pinMode(BTN_BWD, INPUT_PULLUP);
  pinMode(BTN_LFT, INPUT_PULLUP);
  pinMode(BTN_RGT, INPUT_PULLUP);

  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) return;

  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = 0;  
  peerInfo.encrypt = false;
  esp_now_add_peer(&peerInfo);
}

void loop() {
  unsigned long now = millis();
  unsigned long dt = now - lastUpdate;
  lastUpdate = now;

  // Read buttons (Inverted because of INPUT_PULLUP)
  bool fwd = !digitalRead(BTN_FWD);
  bool bwd = !digitalRead(BTN_BWD);
  bool lft = !digitalRead(BTN_LFT);
  bool rgt = !digitalRead(BTN_RGT);

  // --- MOVEMENT DETECTION TYPE ---
  bool isMoving = (fwd || bwd || lft || rgt);
  
  // A "Sharp Turn" is turning ONLY (no forward or backward component)
  bool isSharpTurn = (lft || rgt) && !fwd && !bwd; 

  if (isMoving) {
    if (isSharpTurn) {
      // 1. Pure Left/Right Spin: Instantly apply the fixed turn speed
      currentAccelSpeed = fixedTurnSpeed;
    } else {
      // 2. Straight or Diagonal Movements (FWD, BWD, FWD_LFT, BWD_RGT, etc.):
      // Use the smooth acceleration curve
      if (currentAccelSpeed < minStartSpeed) {
        currentAccelSpeed = minStartSpeed;
      }
      if (currentAccelSpeed < targetSpeed) {
        currentAccelSpeed += (straightAccelRate * dt);
        if (currentAccelSpeed > targetSpeed) currentAccelSpeed = targetSpeed;
      }
    }
  } else {
    // 3. Stopped
    currentAccelSpeed = 0;
  }

  // --- COMBINED COMMAND ASSIGNMENT ---
  if (fwd && lft) {
    strcpy(myData.command, "FWD_RIGHT");
  } else if (fwd && rgt) {
    strcpy(myData.command, "FWD_LEFT");
  } else if (bwd && lft) {
    strcpy(myData.command, "BWD_LEFT");
  } else if (bwd && rgt) {
    strcpy(myData.command, "BWD_RIGHT");
  } else if (lft) {
    strcpy(myData.command, "LEFT");
  } else if (rgt) {
    strcpy(myData.command, "RIGHT");
  } else if (fwd) {
    strcpy(myData.command, "FORWARD");
  } else if (bwd) {
    strcpy(myData.command, "BACKWARD");
  } else {
    strcpy(myData.command, "STOP");
  }

  // Pack and Send
  myData.speed = (int)currentAccelSpeed; 
  myData.lBal = leftBalance;
  myData.rBal = rightBalance;

  esp_now_send(broadcastAddress, (uint8_t *) &myData, sizeof(myData));
   
  Serial.print("Cmd: "); Serial.print(myData.command);
  Serial.print(" | Speed: "); Serial.println(myData.speed);

  delay(20); 
}
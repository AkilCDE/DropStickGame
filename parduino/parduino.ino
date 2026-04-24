

#include <Servo.h>

// ========== 7-SEGMENT DISPLAY SETUP (COMMON CATHODE) ==========
const byte SEG_A = A0;
const byte SEG_B = A1;
const byte SEG_C = A2;
const byte SEG_D = A3;
const byte SEG_E = A4;
const byte SEG_F = A5;
const byte SEG_G = 12;
const byte SEG_DP = 13;

const byte segmentPins[] = {SEG_A, SEG_B, SEG_C, SEG_D, SEG_E, SEG_F, SEG_G, SEG_DP};

const byte digits[10][8] = {
  {1,1,1,1,1,1,0,0}, // 0
  {0,1,1,0,0,0,0,0}, // 1
  {1,1,0,1,1,0,1,0}, // 2
  {1,1,1,1,0,0,1,0}, // 3
  {0,1,1,0,0,1,1,0}, // 4
  {1,0,1,1,0,1,1,0}, // 5
  {1,0,1,1,1,1,1,0}, // 6
  {1,1,1,0,0,0,0,0}, // 7
  {1,1,1,1,1,1,1,0}, // 8
  {1,1,1,1,0,1,1,0}  // 9
};

Servo sticks[6];
const byte servoPins[6] = {3, 5, 6, 9, 10, 11};
const byte buttonPin = 2;

const byte STANDING = 90;
const byte DROPPED = 0;

const unsigned int dropSpeed = 500;
const unsigned long gameTimer = 20000;

// Game state - SIMPLIFIED
bool gameStarted = false;
bool timerRunning = false;
bool gameActive = false;
bool isScheduled = false;

byte currentStick = 0;
byte dropStep = 0;
byte droppedCount = 0;
byte dropOrderIndex = 0;

unsigned long currentMillis = 0;
unsigned long gameStartTime = 0;
unsigned long nextDropTime = 0;
unsigned long timerStartTime = 0;
unsigned long lastSecond = 0;

byte droppedMask = 0;
byte sticksDroppedList[6];

// Button variables
bool buttonPressed = false;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50;

// Display
unsigned long lastDisplayRefresh = 0;
byte displayNumber = 5;
bool displayDP = false;
byte countdownTimer = 5;

// Function prototypes
void updateDisplay();
void updateDisplayNow();
void setDisplay(byte number, bool dp = false);
void startCountdown();
void startGame();
void scheduleNextDrop();
void runDropSequence();
void resetGame();

void setup() {
  // Initialize display
  for (byte i = 0; i < 8; i++) {
    pinMode(segmentPins[i], OUTPUT);
    digitalWrite(segmentPins[i], LOW);
  }
  
  // Initialize servos
  for (byte i = 0; i < 6; i++) {
    sticks[i].attach(servoPins[i]);
    sticks[i].write(STANDING);
  }
  
  pinMode(buttonPin, INPUT_PULLUP);
  
  Serial.begin(9600);
  Serial.println(F("=== DROP STICK GAME ==="));
  Serial.println(F("Ready! Press button to start!"));
  
  // Show 5 on display
  setDisplay(5, false);
  
  randomSeed(analogRead(A0));
}

void loop() {
  currentMillis = millis();
  
  // CHECK BUTTON - Simple and direct
  if (digitalRead(buttonPin) == LOW) {
    if (!buttonPressed) {
      buttonPressed = true;
      
      if (!gameStarted && !timerRunning && !gameActive) {
        Serial.println(F("🎮 BUTTON PRESSED!"));
        startCountdown();
      }
    }
    delay(50); // Simple debounce
  } else {
    buttonPressed = false;
  }
  
  // Run countdown timer
  if (timerRunning) {
    if (currentMillis - lastSecond >= 1000) {
      lastSecond = currentMillis;
      countdownTimer--;
      setDisplay(countdownTimer, true);
      
      Serial.print(F("⏰ Timer: "));
      Serial.println(countdownTimer);
      
      if (countdownTimer == 0) {
        timerRunning = false;
        startGame();
      }
    }
  }
  
  // Run game
  if (gameActive) {
    if (currentMillis - gameStartTime >= gameTimer) {
      // Game timeout
      gameActive = false;
      gameStarted = false;
      Serial.println(F("=== TIME'S UP! ==="));
      resetGame();
    } else {
      runDropSequence();
      
      // Update display with remaining game time
      unsigned long timeLeft = (gameTimer - (currentMillis - gameStartTime)) / 1000;
      setDisplay(timeLeft, false);
    }
  }
  
  updateDisplay();
}

void updateDisplay() {
  if (currentMillis - lastDisplayRefresh >= 5) {
    lastDisplayRefresh = currentMillis;
    updateDisplayNow();
  }
}

void updateDisplayNow() {
  byte num = displayNumber;
  bool dp = displayDP;
  
  if (num > 9) num = 9;
  
  for (byte i = 0; i < 8; i++) {
    digitalWrite(segmentPins[i], digits[num][i]);
  }
  
  digitalWrite(SEG_DP, dp ? 1 : 0);
}

void setDisplay(byte number, bool dp) {
  displayNumber = number;
  displayDP = dp;
}

void startCountdown() {
  gameStarted = true;
  timerRunning = true;
  countdownTimer = 5;
  lastSecond = currentMillis;
  
  setDisplay(5, true);
  
  Serial.println();
  Serial.println(F("🎮 TIMER STARTED! 5 seconds..."));
  Serial.println(F("========================"));
}

void startGame() {
  gameActive = true;
  timerRunning = false;
  gameStartTime = currentMillis;
  
  setDisplay(20, false);
  
  Serial.println(F("🚀 GO!!! SERVOS MOVING!"));
  Serial.println(F("========================"));
  
  // Reset game variables
  droppedMask = 0;
  droppedCount = 0;
  dropOrderIndex = 0;
  dropStep = 0;
  isScheduled = false;
  
  // Reset all servos to standing
  for (byte i = 0; i < 6; i++) {
    sticks[i].write(STANDING);
  }
  
  // Schedule first drop
  scheduleNextDrop();
}

void scheduleNextDrop() {
  if (droppedCount >= 6) {
    return;
  }
  
  // Find available sticks
  byte availableSticks[6];
  byte availableCount = 0;
  for (byte i = 0; i < 6; i++) {
    if (!(droppedMask & (1 << i))) {
      availableSticks[availableCount++] = i;
    }
  }
  
  if (availableCount > 0) {
    // Pick random stick
    byte randomIndex = random(0, availableCount);
    currentStick = availableSticks[randomIndex];
    
    // Mark as dropped
    droppedMask |= (1 << currentStick);
    sticksDroppedList[dropOrderIndex++] = currentStick;
    droppedCount++;
    
    // Random delay between 1.5 and 4 seconds
    unsigned int randomDelay = random(1500, 4000);
    nextDropTime = currentMillis + randomDelay;
    isScheduled = true;
    
    Serial.print(F("⏳ ["));
    Serial.print(droppedCount);
    Serial.print(F("/6] Stick #"));
    Serial.print(currentStick + 1);
    Serial.print(F(" will drop in "));
    Serial.print(randomDelay / 1000.0, 1);
    Serial.println(F("s"));
  }
}

void runDropSequence() {
  static unsigned long dropStartTime = 0;
  
  switch (dropStep) {
    case 0: // Waiting for next drop
      if (isScheduled && currentMillis >= nextDropTime) {
        dropStep = 1;
        dropStartTime = currentMillis;
        isScheduled = false;
        Serial.println(F("   ↓↓↓ DROPPING! ↓↓↓"));
      }
      break;
      
    case 1: // Dropping
      sticks[currentStick].write(DROPPED);
      if (currentMillis - dropStartTime >= dropSpeed) {
        dropStep = 2;
        dropStartTime = currentMillis;
        sticks[currentStick].write(STANDING);
        
        Serial.print(F("   💥 Stick #"));
        Serial.print(currentStick + 1);
        Serial.print(F(" dropped! ("));
        Serial.print(droppedCount);
        Serial.println(F("/6)"));
      }
      break;
      
    case 2: // Pause between drops
      if (currentMillis - dropStartTime >= 500) {
        if (droppedCount >= 6) {
          // All sticks dropped!
          gameActive = false;
          gameStarted = false;
          Serial.println();
          Serial.println(F("=== ALL STICKS DROPPED! ==="));
          resetGame();
        } else {
          scheduleNextDrop();
          dropStep = 0;
        }
      }
      break;
  }
}

void resetGame() {
  gameActive = false;
  timerRunning = false;
  gameStarted = false;
  dropStep = 0;
  isScheduled = false;
  
  // Show score on display
  setDisplay(droppedCount, false);
  
  Serial.println();
  Serial.println(F("===================="));
  Serial.print(F("🏆 GAME OVER - Score: "));
  Serial.print(droppedCount);
  Serial.println(F("/6"));
  
  Serial.print(F("Dropped order: "));
  for (byte i = 0; i < dropOrderIndex; i++) {
    Serial.print('#');
    Serial.print(sticksDroppedList[i] + 1);
    if (i < dropOrderIndex - 1) Serial.print(F(" → "));
  }
  Serial.println();
  Serial.println(F("===================="));
  Serial.println(F("Press button to play again"));
  Serial.println();
  
  // Flash score
  for (byte i = 0; i < 6; i++) {
    setDisplay(droppedCount, true);
    delay(200);
    setDisplay(droppedCount, false);
    delay(200);
  }
  
  delay(2000);
  
  // Reset servos
  for (byte i = 0; i < 6; i++) {
    sticks[i].write(STANDING);
  }
  
  // Reset display to 5
  setDisplay(5, false);
  countdownTimer = 5;
}
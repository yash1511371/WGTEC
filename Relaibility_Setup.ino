#include <LiquidCrystal.h>
#include <EEPROM.h>

// ============================================================================
// PIN DEFINITIONS
// ============================================================================
const int RELAY_1 = 54;       // Valve 1 Relay Pin
const int RELAY_2 = 55;       // Valve 2 Relay Pin
const int RELAY_3 = 56;       // Startup Relay Pin
const int SWITCH_PIN = 13;    // Trigger Switch Pin
const int RESET_PIN = 11;     // Reset Button Pin

// LCD Pins: RS = 12, E = 6, D4 = 5, D5 = 4, D6 = 3, D7 = 2
LiquidCrystal lcd(12, 6, 5, 4, 3, 2);

// ============================================================================
// EEPROM ADDRESS DEFINITIONS
// ============================================================================
const int EEPROM_ADDR_C1 = 0; // EEPROM Address for Counter 1
const int EEPROM_ADDR_C2 = 4; // EEPROM Address for Counter 2

// ============================================================================
// TIMING CONFIGURATION
// ============================================================================
const unsigned long SWITCH_DELAY = 120000; // 3 seconds per phase

#define RELAY_ON  LOW
#define RELAY_OFF HIGH

// Global Variables
int counter1 = 0;
int counter2 = 0;

enum CyclePhase { PHASE_IDLE, PHASE_1, PHASE_2 };
CyclePhase currentPhase = PHASE_IDLE;
unsigned long phaseStartTime = 0;

void updateLCDDisplay(String statusText) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("C1:");
  lcd.print(counter1);
  lcd.print(" | C2:");
  lcd.print(counter2);

  lcd.setCursor(0, 1);
  lcd.print("Status: ");
  lcd.print(statusText);
}

void checkResetButton() {
  static bool lastButtonState = HIGH;
  bool currentButtonState = digitalRead(RESET_PIN);

  // Trigger reset on button press edge
  if (lastButtonState == HIGH && currentButtonState == LOW) {
    counter1 = 0;
    counter2 = 0;
    EEPROM.put(EEPROM_ADDR_C1, counter1);
    EEPROM.put(EEPROM_ADDR_C2, counter2);
    
    updateLCDDisplay("RESET DONE");
    Serial.println("COUNTERS_RESET");
    delay(200); // Small debounce
  }
  lastButtonState = currentButtonState;
}

void setup() {
  pinMode(RELAY_1, OUTPUT);
  pinMode(RELAY_2, OUTPUT);
  pinMode(RELAY_3, OUTPUT);
  
  pinMode(SWITCH_PIN, INPUT_PULLUP);
  pinMode(RESET_PIN, INPUT_PULLUP);

  // Set initial state: Switch is assumed OFF at startup
  digitalWrite(RELAY_1, RELAY_OFF);
  digitalWrite(RELAY_2, RELAY_OFF);
  digitalWrite(RELAY_3, RELAY_ON);

  Serial.begin(9600);

  EEPROM.get(EEPROM_ADDR_C1, counter1);
  EEPROM.get(EEPROM_ADDR_C2, counter2);

  if (counter1 < 0) counter1 = 0;
  if (counter2 < 0) counter2 = 0;

  lcd.begin(16, 2);
  updateLCDDisplay("IDLE (R3 ON)");
}

void loop() {
  checkResetButton();

  bool switchIsOn = (digitalRead(SWITCH_PIN) == LOW);

  // IMMEDIATE STOP: If switch is OFF, turn off Relays 1 & 2 and turn on Relay 3 instantly
  if (!switchIsOn) {
    if (currentPhase != PHASE_IDLE) {
      digitalWrite(RELAY_1, RELAY_OFF);
      digitalWrite(RELAY_2, RELAY_OFF);
      digitalWrite(RELAY_3, RELAY_ON);
      currentPhase = PHASE_IDLE;
      updateLCDDisplay("IDLE (R3 ON)");
    }
    return; // Exit loop step immediately
  }

  // CYCLE LOGIC: Runs non-blocking while switch is ON
  switch (currentPhase) {
    
    case PHASE_IDLE:
      // Start Phase 1 immediately when switch turns ON
      digitalWrite(RELAY_3, RELAY_OFF);
      digitalWrite(RELAY_2, RELAY_OFF);
      digitalWrite(RELAY_1, RELAY_ON);
      
      counter1++;
      EEPROM.put(EEPROM_ADDR_C1, counter1);
      
      updateLCDDisplay("R1 ON");
      Serial.println("R1_ON");
      
      phaseStartTime = millis();
      currentPhase = PHASE_1;
      break;

    case PHASE_1:
      // Wait non-blocking for SWITCH_DELAY to elapse
      if (millis() - phaseStartTime >= SWITCH_DELAY) {
        // Transition to Phase 2
        digitalWrite(RELAY_1, RELAY_OFF);
        digitalWrite(RELAY_2, RELAY_ON);
        
        counter2++;
        EEPROM.put(EEPROM_ADDR_C2, counter2);
        
        updateLCDDisplay("R2 ON");
        Serial.println("R2_ON");
        
        phaseStartTime = millis();
        currentPhase = PHASE_2;
      }
      break;

    case PHASE_2:
      // Wait non-blocking for SWITCH_DELAY to elapse
      if (millis() - phaseStartTime >= SWITCH_DELAY) {
        // Loop back to Phase 1 for continuous cycling while switch stays ON
        digitalWrite(RELAY_2, RELAY_OFF);
        digitalWrite(RELAY_1, RELAY_ON);
        
        counter1++;
        EEPROM.put(EEPROM_ADDR_C1, counter1);
        
        updateLCDDisplay("R1 ON");
        Serial.println("R1_ON");
        
        phaseStartTime = millis();
        currentPhase = PHASE_1;
      }
      break;
  }
}
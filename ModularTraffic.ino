#include <Arduino.h>
#include "Config.h"
#include "TrafficControl.h"
#include "TrafficDisplay.h"

void setup() {
  Serial.begin(115200);
  delay(1000);
  
  initializeHardware();
  initializeTrafficDisplays();
  
  Serial.println("\n=================================================================================================");
  Serial.println("System Initialized: Stable Polled 4-Way Adaptive Controller");
  Serial.println("=================================================================================================");

  // Initialize intersection directly into the smart safe idle condition state
  transitionTo(STATE_ALL_RED_IDLE);
}

void loop() {
  processSensors();     // Safely scans sensors via polling without electrical glitching
  updateStateMachine(); // Handles timers and transitions seamlessly
}

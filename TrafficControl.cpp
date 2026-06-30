#include "TrafficControl.h"
#include "TrafficDisplay.h"

// --- MAP THE 4 LANES INTO OPPOSITE COOPERATIVE INDICES ---
LanePair lanePairs[TOTAL_PAIRS] = {
  {
    1, 26, 27, 14, // Pair 1 / Module 1 (North-South): green, yellow, red
    {"North", 4,  2, 0, HIGH, HIGH},  // Lane North
    {"South", 13, 12, 0, HIGH, HIGH}  // Lane South
  },
  {
    2, 32, 33, 25, // Pair 2 / Module 2 (East-West): green, yellow, red
    {"East",  35, 34, 0, HIGH, HIGH},  // Lane East
    {"West",  23, 22, 0, HIGH, HIGH}   // Lane West
  }
};

// --- STATE MACHINE PARAMETERS ---
int activePairIndex = 0; 
TrafficState systemState = STATE_ALL_RED_IDLE; // Start at All-Red Idle Rest State
static unsigned long stateStartTime = 0;
static unsigned long currentPhaseDuration = 0; 
static unsigned long lastTelemetryUpdate = 0;

void initializeHardware() {
  for (int i = 0; i < TOTAL_PAIRS; i++) {
    pinMode(lanePairs[i].greenLedPin, OUTPUT);
    pinMode(lanePairs[i].yellowLedPin, OUTPUT);
    pinMode(lanePairs[i].redLedPin, OUTPUT);

    pinMode(lanePairs[i].laneA.inflowPin, INPUT_PULLUP);
    pinMode(lanePairs[i].laneA.outflowPin, INPUT_PULLUP);
    pinMode(lanePairs[i].laneB.inflowPin, INPUT_PULLUP);
    pinMode(lanePairs[i].laneB.outflowPin, INPUT_PULLUP);

    // Read initial states to prevent startup false counts
    lanePairs[i].laneA.lastInflowStatus = digitalRead(lanePairs[i].laneA.inflowPin);    // HIGH or LOW
    lanePairs[i].laneA.lastOutflowStatus = digitalRead(lanePairs[i].laneA.outflowPin);
    lanePairs[i].laneB.lastInflowStatus = digitalRead(lanePairs[i].laneB.inflowPin);
    lanePairs[i].laneB.lastOutflowStatus = digitalRead(lanePairs[i].laneB.outflowPin);

    setPairSignal(lanePairs[i], STATE_RED_CLEARANCE);
  }
}

// --- SAFE POLLED SENSOR SCANNING WITH STABLE DEBOUNCING ---
void processSensors() {
  static unsigned long lastDebounceTime = 0;
  if (millis() - lastDebounceTime < 50) return; // 50ms software noise filter

  bool stateChanged = false;

  for (int i = 0; i < TOTAL_PAIRS; i++) {
    // --- SCAN LANE A ---
    int currentInA = digitalRead(lanePairs[i].laneA.inflowPin);
    int currentOutA = digitalRead(lanePairs[i].laneA.outflowPin);

    if (currentInA != lanePairs[i].laneA.lastInflowStatus) {
      if (currentInA == LOW) { lanePairs[i].laneA.vehicleCount++; stateChanged = true; }
      lanePairs[i].laneA.lastInflowStatus = currentInA;
    }
    if (currentOutA != lanePairs[i].laneA.lastOutflowStatus) {
      if (currentOutA == LOW) { if (lanePairs[i].laneA.vehicleCount > 0) lanePairs[i].laneA.vehicleCount--; stateChanged = true; }
      lanePairs[i].laneA.lastOutflowStatus = currentOutA;
    }

    // --- SCAN LANE B ---
    int currentInB = digitalRead(lanePairs[i].laneB.inflowPin);
    int currentOutB = digitalRead(lanePairs[i].laneB.outflowPin);

    if (currentInB != lanePairs[i].laneB.lastInflowStatus) {
      if (currentInB == LOW) { lanePairs[i].laneB.vehicleCount++; stateChanged = true; }
      lanePairs[i].laneB.lastInflowStatus = currentInB;
    }
    if (currentOutB != lanePairs[i].laneB.lastOutflowStatus) {
      if (currentOutB == LOW) { if (lanePairs[i].laneB.vehicleCount > 0) lanePairs[i].laneB.vehicleCount--; stateChanged = true; }
      lanePairs[i].laneB.lastOutflowStatus = currentOutB;
    }
  }

  if (stateChanged) lastDebounceTime = millis();
}

int getTotalIntersectionQueue() {
  int total = 0;
  for (int i = 0; i < TOTAL_PAIRS; i++) {
    total += lanePairs[i].laneA.vehicleCount;
    total += lanePairs[i].laneB.vehicleCount;
  }
  return total;
}

int getDemandPairIndex() {
  int nextPair = (activePairIndex + 1) % TOTAL_PAIRS;
  if (lanePairs[nextPair].laneA.vehicleCount > 0 || lanePairs[nextPair].laneB.vehicleCount > 0) {
    return nextPair;
  }
  if (lanePairs[activePairIndex].laneA.vehicleCount > 0 || lanePairs[activePairIndex].laneB.vehicleCount > 0) {
    return activePairIndex;
  }
  return -1; 
}

void updateStateMachine() {
  unsigned long currentTime = millis();
  unsigned long elapsedInState = currentTime - stateStartTime;
  LanePair &currentPair = lanePairs[activePairIndex];

  updateTrafficDisplays(elapsedInState, currentPhaseDuration);

  if (currentTime - lastTelemetryUpdate >= 1000) {
    renderTableTelemetry(elapsedInState);
    lastTelemetryUpdate = currentTime;
  }

  switch (systemState) {
    case STATE_GREEN:
      if (elapsedInState < T_MIN) return;

      if (elapsedInState >= currentPhaseDuration) {
        transitionTo(STATE_YELLOW);
      }
      else if (currentPair.laneA.vehicleCount == 0 && currentPair.laneB.vehicleCount == 0) {
        transitionTo(STATE_YELLOW); 
      }
      break;

    case STATE_YELLOW:
      if (elapsedInState >= T_YELLOW) {
        setPairSignal(currentPair, STATE_RED_CLEARANCE);
        transitionTo(STATE_RED_CLEARANCE);
      }
      break;

    case STATE_RED_CLEARANCE:
      if (elapsedInState >= T_CLEARANCE) {
        int demandingPair = getDemandPairIndex();
        
        if (demandingPair == -1) {
          transitionTo(STATE_ALL_RED_IDLE);
        } else {
          activePairIndex = demandingPair;
          transitionTo(STATE_GREEN);
        }
      }
      break;

    case STATE_ALL_RED_IDLE:
      int targetPair = getDemandPairIndex();
      if (targetPair != -1) {
        activePairIndex = targetPair;
        transitionTo(STATE_GREEN);
      }
      break;
  }
}

void transitionTo(TrafficState newState) {
  systemState = newState;
  stateStartTime = millis();
  LanePair &currentPair = lanePairs[activePairIndex];

  Serial.println("\n=================================================================================================");
  Serial.println("Timestamp    | Module Group      | Light Phase | Time Limit | Intersection Active Density");
  Serial.println("=================================================================================================");

  if (systemState == STATE_GREEN) {
    currentPhaseDuration = calculateDynamicGreenTime(currentPair.laneA.vehicleCount, currentPair.laneB.vehicleCount);
    setPairSignal(currentPair, STATE_GREEN);
    
    Serial.printf("[%010lu] | Pair %d (N-S/E-W)  | GREEN       | %lus        | Queues: [N:%d, S:%d, E:%d, W:%d]\n", 
                  millis(), currentPair.id, currentPhaseDuration / 1000,
                  lanePairs[0].laneA.vehicleCount, lanePairs[0].laneB.vehicleCount,
                  lanePairs[1].laneA.vehicleCount, lanePairs[1].laneB.vehicleCount);
  } 
  else if (systemState == STATE_YELLOW) {
    setPairSignal(currentPair, STATE_YELLOW);
    
    Serial.printf("[%010lu] | Pair %d (N-S/E-W)  | YELLOW      | %lus        | Queues: [N:%d, S:%d, E:%d, W:%d]\n", 
                  millis(), currentPair.id, T_YELLOW / 1000,
                  lanePairs[0].laneA.vehicleCount, lanePairs[0].laneB.vehicleCount,
                  lanePairs[1].laneA.vehicleCount, lanePairs[1].laneB.vehicleCount);
  }
  else if (systemState == STATE_RED_CLEARANCE) {
    for (int i = 0; i < TOTAL_PAIRS; i++) setPairSignal(lanePairs[i], STATE_RED_CLEARANCE);
    
    Serial.printf("[%010lu] | ALL INTERSECTION  | CLEARANCE   | %lus        | Queues: [N:%d, S:%d, E:%d, W:%d]\n", 
                  millis(), T_CLEARANCE / 1000,
                  lanePairs[0].laneA.vehicleCount, lanePairs[0].laneB.vehicleCount,
                  lanePairs[1].laneA.vehicleCount, lanePairs[1].laneB.vehicleCount);
  }
  else if (systemState == STATE_ALL_RED_IDLE) {
    for (int i = 0; i < TOTAL_PAIRS; i++) setPairSignal(lanePairs[i], STATE_RED_CLEARANCE);
    
    Serial.printf("[%010lu] | ALL INTERSECTION  | REST-IN-RED | INDEFINITE | Queues: [N:%d, S:%d, E:%d, W:%d]\n", 
                  millis(),
                  lanePairs[0].laneA.vehicleCount, lanePairs[0].laneB.vehicleCount,
                  lanePairs[1].laneA.vehicleCount, lanePairs[1].laneB.vehicleCount);
  }
}

unsigned long calculateDynamicGreenTime(int countA, int countB) {
  int maxDensity = max(countA, countB);
  if (maxDensity <= 0) return T_MIN;

  unsigned long calculatedTime = (maxDensity * SECOND_MULTIPLIER);
  return constrain(calculatedTime, T_MIN, T_MAX);
}

void setPairSignal(LanePair &pair, TrafficState state) {
  digitalWrite(pair.greenLedPin,  (state == STATE_GREEN)  ? HIGH : LOW);
  digitalWrite(pair.yellowLedPin, (state == STATE_YELLOW) ? HIGH : LOW);
  digitalWrite(pair.redLedPin,    (state == STATE_RED_CLEARANCE || state == STATE_ALL_RED_IDLE) ? HIGH : LOW);
}

void renderTableTelemetry(unsigned long elapsed) {
  long remainingSeconds = 0;
  String phraseLabel = "";

  if (systemState == STATE_GREEN) {
    remainingSeconds = ((long)currentPhaseDuration - (long)elapsed) / 1000;
    phraseLabel = "GREEN ";
  } else if (systemState == STATE_YELLOW) {
    remainingSeconds = ((long)T_YELLOW - (long)elapsed) / 1000;
    phraseLabel = "YELLOW";
  } else if (systemState == STATE_RED_CLEARANCE) {
    remainingSeconds = ((long)T_CLEARANCE - (long)elapsed) / 1000;
    phraseLabel = "ALL-RED";
  } else if (systemState == STATE_ALL_RED_IDLE) {
    remainingSeconds = 0;
    phraseLabel = "IDLE_RD";
  }

  if (remainingSeconds < 0) remainingSeconds = 0;

  Serial.printf("[%010lu] | Module Pair %d     | %s     | %lds        | Queues: [N:%d, S:%d, E:%d, W:%d]\n", 
                millis(),
                lanePairs[activePairIndex].id, 
                phraseLabel.c_str(), 
                remainingSeconds,
                lanePairs[0].laneA.vehicleCount, lanePairs[0].laneB.vehicleCount,
                lanePairs[1].laneA.vehicleCount, lanePairs[1].laneB.vehicleCount);
}

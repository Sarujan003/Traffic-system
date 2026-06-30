#ifndef TRAFFIC_CONTROL_H
#define TRAFFIC_CONTROL_H

#include "Config.h"

// External references for system accessibility
extern LanePair lanePairs[TOTAL_PAIRS];
extern int activePairIndex;
extern TrafficState systemState;

// Core Functional Interfaces
void initializeHardware();
void processSensors(); // Brought back for safe, polled tracking
void updateStateMachine();
void setPairSignal(LanePair &pair, TrafficState state);
void transitionTo(TrafficState newState);
unsigned long calculateDynamicGreenTime(int countA, int countB);
void renderTableTelemetry(unsigned long elapsed);
int getTotalIntersectionQueue();
int getDemandPairIndex();

#endif
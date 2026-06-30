#ifndef TRAFFIC_DISPLAY_H
#define TRAFFIC_DISPLAY_H

#include <Arduino.h>
#include "Config.h"

void initializeTrafficDisplays();
void updateTrafficDisplays(unsigned long elapsedInState, unsigned long activePhaseDuration);

#endif

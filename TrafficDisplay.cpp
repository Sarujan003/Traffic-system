#include "TrafficDisplay.h"

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "TrafficControl.h"

const int SCREEN_WIDTH = 128;
const int SCREEN_HEIGHT = 64;
const uint8_t DISPLAY_ADDRESS = 0x3C;

const uint8_t DISPLAY1_SDA = 21;
const uint8_t DISPLAY1_SCL = 19;
const uint8_t DISPLAY2_SDA = 18;
const uint8_t DISPLAY2_SCL = 5;

Adafruit_SSD1306 moduleDisplay1(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
Adafruit_SSD1306 moduleDisplay2(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire1, -1);
Adafruit_SSD1306 *moduleDisplays[TOTAL_PAIRS] = { &moduleDisplay1, &moduleDisplay2 };

static bool displaysReady = false;
static bool displayReady[TOTAL_PAIRS] = { false, false };
static unsigned long lastDisplayUpdate = 0;

static unsigned long remainingSeconds(unsigned long duration, unsigned long elapsed) {
  if (elapsed >= duration) return 0;
  return (duration - elapsed + 999) / 1000;
}

static const char *statusForPair(int pairIndex) {
  if (systemState == STATE_ALL_RED_IDLE) return "STOP";
  if (systemState == STATE_RED_CLEARANCE) return "STOP";
  if (pairIndex != activePairIndex) return "STOP";
  if (systemState == STATE_GREEN) return "GO";
  if (systemState == STATE_YELLOW) return "SLOW";
  return "STOP";
}

static unsigned long countdownForPair(int pairIndex, unsigned long elapsedInState, unsigned long activePhaseDuration) {
  if (systemState == STATE_ALL_RED_IDLE) return 0;

  if (systemState == STATE_GREEN) {
    unsigned long greenRemaining = remainingSeconds(activePhaseDuration, elapsedInState);
    if (pairIndex == activePairIndex) return greenRemaining;
    return greenRemaining + (T_YELLOW / 1000) + (T_CLEARANCE / 1000);
  }

  if (systemState == STATE_YELLOW) {
    unsigned long yellowRemaining = remainingSeconds(T_YELLOW, elapsedInState);
    if (pairIndex == activePairIndex) return yellowRemaining;
    return yellowRemaining + (T_CLEARANCE / 1000);
  }

  if (systemState == STATE_RED_CLEARANCE) {
    return remainingSeconds(T_CLEARANCE, elapsedInState);
  }

  return 0;
}

static void renderModuleDisplay(Adafruit_SSD1306 &display, const LanePair &pair, const char *statusText, unsigned long countdownValue) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(10, 0);
  display.print("MODULE ");
  display.print(pair.id);
  display.print(" ");
  display.print(pair.laneA.label);
  display.print("-");
  display.print(pair.laneB.label);
  display.drawFastHLine(0, 10, SCREEN_WIDTH, SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(0, 28);
  display.print(statusText);

  display.setTextSize(3);
  display.setCursor(82, 20);
  if (countdownValue < 10) display.print("0");
  display.print(countdownValue);

  display.display();
}

void initializeTrafficDisplays() {
  Wire.begin(DISPLAY1_SDA, DISPLAY1_SCL);
  Wire1.begin(DISPLAY2_SDA, DISPLAY2_SCL);

  displayReady[0] = moduleDisplay1.begin(SSD1306_SWITCHCAPVCC, DISPLAY_ADDRESS);
  displayReady[1] = moduleDisplay2.begin(SSD1306_SWITCHCAPVCC, DISPLAY_ADDRESS);
  displaysReady = displayReady[0] || displayReady[1];

  if (!displaysReady) {
    Serial.println("OLED display initialization failed. Traffic control will continue without displays.");
    return;
  }

  for (int i = 0; i < TOTAL_PAIRS; i++) {
    if (!displayReady[i]) continue;
    moduleDisplays[i]->clearDisplay();
    moduleDisplays[i]->display();
  }
}

void updateTrafficDisplays(unsigned long elapsedInState, unsigned long activePhaseDuration) {
  if (!displaysReady) return;

  unsigned long now = millis();
  if (now - lastDisplayUpdate < 250) return;
  lastDisplayUpdate = now;

  for (int i = 0; i < TOTAL_PAIRS; i++) {
    if (!displayReady[i]) continue;
    renderModuleDisplay(
      *moduleDisplays[i],
      lanePairs[i],
      statusForPair(i),
      countdownForPair(i, elapsedInState, activePhaseDuration)
    );
  }
}

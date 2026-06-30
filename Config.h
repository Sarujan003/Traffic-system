#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// --- SYSTEM ARCHITECTURE LIMITS ---
const int TOTAL_PAIRS = 2;                    // 2 Core Pairs: (North-South) and (East-West)
const unsigned long T_MIN = 5000;             // Minimum safety green time (5s)
const unsigned long T_MAX = 60000;            // Maximum green cap ceiling (60s)
const unsigned long T_YELLOW = 3000;          // Yellow phase transition (3s)
const unsigned long T_CLEARANCE = 2000;       // Safe intersection clearance buffer (All Red)
const unsigned long SECOND_MULTIPLIER = 2000; // 2 seconds allocated per queued vehicle

enum TrafficState { STATE_GREEN, STATE_YELLOW, STATE_RED_CLEARANCE, STATE_ALL_RED_IDLE };

// --- DATA STRUCTURE FOR ENCAPSULATING SINGLE LANE SENSORS ---
struct Lane {
  String label;             // "North", "South", "East", "West"
  uint8_t inflowPin;        // Entry sensor GPIO
  uint8_t outflowPin;       // Exit sensor GPIO
  int vehicleCount;
  bool lastInflowStatus;    // Added for software tracking
  bool lastOutflowStatus;   // Added for software tracking
};

// --- STRUCTURE PAIRING OPPOSITE LANES SHARING A TRAFFIC MODULE SIGNAL ---
struct LanePair {
  int id;                   // 1 = North-South, 2 = East-West
  uint8_t greenLedPin;      // Combined Signal Pins
  uint8_t yellowLedPin;
  uint8_t redLedPin;
  Lane laneA;               // First opposite lane
  Lane laneB;               // Second opposite lane
};

#endif
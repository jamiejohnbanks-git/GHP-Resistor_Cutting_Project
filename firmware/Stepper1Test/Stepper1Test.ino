#include <Arduino.h>
#include <stdlib.h>
#include <string.h>

// MR Innovative PCB: first A4988 socket, CN1/STP1.
// ENABLE is shared by both A4988 sockets through the PCB EN link.
// No automatic motion; cutter servos and TFT are not operated.
const uint8_t DIR_PIN = A0;
const uint8_t STEP_PIN = A1;
const uint8_t ENABLE_PIN = 12;  // Active LOW; verify physical EN link.
const uint8_t L298_ENABLE_PIN = 9;  // LOW disables both unused L298N bridges.
const bool FORWARD_LEVEL = HIGH;   // Change to LOW to invert forward/reverse.
const unsigned long PULSE_US = 20;
const long MAX_MOVE = 10000;

bool enabled = false;
bool moving = false;
bool pulseHigh = false;
int8_t direction = 1;
unsigned long rate = 100;  // STEP pulses per second, not RPM.
unsigned long periodUs = 1000000UL / 100;
unsigned long lastRise = 0;
unsigned long pulsesLeft = 0;
long commandedPosition = 0;  // Open-loop pulse count, not measured position.

char line[40];
uint8_t used = 0;
bool overflowed = false;

void printStatus() {
  Serial.print(enabled ? F("ENABLED") : F("DISABLED"));
  Serial.print(moving ? F(" MOVING") : F(" IDLE"));
  Serial.print(F(" | pulses/s="));
  Serial.print(rate);
  Serial.print(F(" | pulses left="));
  Serial.print(pulsesLeft);
  Serial.print(F(" | commanded position="));
  Serial.println(commandedPosition);
}

void stopMotor() {
  // Disable outputs first; this removes holding torque from BOTH A4988s.
  digitalWrite(ENABLE_PIN, HIGH);
  digitalWrite(STEP_PIN, LOW);
  enabled = false;
  moving = false;
  pulseHigh = false;
  pulsesLeft = 0;
}

void printHelp() {
  Serial.println(F("enable     Energize driver; no STEP pulses"));
  Serial.println(F("f 100      Forward 100 STEP pulses (f alone = 1)"));
  Serial.println(F("r 100      Reverse 100 STEP pulses (r alone = 1)"));
  Serial.println(F("rate 100   Set 20..500 STEP pulses/second, idle only"));
  Serial.println(F("stop       Cancel and DISABLE both A4988 outputs"));
  Serial.println(F("disable    Same as stop; holding torque is removed"));
  Serial.println(F("status / help"));
  Serial.println(F("Counts depend on microstep jumpers. No distance calibration."));
}

bool parseNumber(const char *s, long minimum, long maximum, long &value) {
  if (!s || !*s) return false;
  for (const char *p = s; *p; ++p) {
    if (*p < '0' || *p > '9') return false;
  }
  char *end;
  value = strtol(s, &end, 10);
  return *end == '\0' && value >= minimum && value <= maximum;
}

void handleCommand() {
  char *command = strtok(line, " \t");
  char *argument = strtok(NULL, " \t");
  char *extra = strtok(NULL, " \t");
  if (!command) return;
  if (extra) {
    Serial.println(F("Rejected: too many arguments."));
    return;
  }

  if ((!strcmp(command, "stop") || !strcmp(command, "disable")) && !argument) {
    stopMotor();
    printStatus();
  } else if (!strcmp(command, "status") && !argument) {
    printStatus();
  } else if (!strcmp(command, "help") && !argument) {
    printHelp();
  } else if (!strcmp(command, "enable") && !argument) {
    digitalWrite(ENABLE_PIN, LOW);
    enabled = true;
    printStatus();
  } else if (!strcmp(command, "rate")) {
    long value;
    if (moving || !parseNumber(argument, 20, 500, value)) {
      Serial.println(F("Rejected: idle only; use rate 20..500."));
      return;
    }
    rate = value;
    periodUs = 1000000UL / rate;
    printStatus();
  } else if (!strcmp(command, "f") || !strcmp(command, "r")) {
    long count = 1;
    if (argument && !parseNumber(argument, 1, MAX_MOVE, count)) {
      Serial.println(F("Rejected: use 1..10000 pulses."));
      return;
    }
    if (!enabled || moving) {
      Serial.println(F("Rejected: enable first; wait for idle or send stop."));
      return;
    }
    direction = command[0] == 'f' ? 1 : -1;
    digitalWrite(DIR_PIN, direction > 0 ? FORWARD_LEVEL : !FORWARD_LEVEL);
    digitalWrite(STEP_PIN, LOW);
    pulseHigh = false;
    pulsesLeft = (unsigned long)count;
    lastRise = micros();  // Wait a full period before first pulse / direction setup.
    moving = true;
    printStatus();
  } else {
    Serial.println(F("Unknown command/arguments. Type help."));
  }
}

void serviceMotion() {
  if (!moving) return;
  unsigned long now = micros();

  if (pulseHigh) {
    if ((unsigned long)(now - lastRise) >= PULSE_US) {
      digitalWrite(STEP_PIN, LOW);
      pulseHigh = false;
      if (!pulsesLeft) {
        moving = false;
        Serial.println(F("Move complete. Driver still enabled / holding."));
        printStatus();
      }
    }
  } else if (pulsesLeft && (unsigned long)(now - lastRise) >= periodUs) {
    digitalWrite(STEP_PIN, HIGH);
    lastRise = now;  // No catch-up bursts if servicing was delayed.
    pulseHigh = true;
    --pulsesLeft;
    commandedPosition += direction;
  }
}

void setup() {
  digitalWrite(ENABLE_PIN, HIGH);
  pinMode(ENABLE_PIN, OUTPUT);
  digitalWrite(L298_ENABLE_PIN, LOW);
  pinMode(L298_ENABLE_PIN, OUTPUT);
  digitalWrite(7, LOW); pinMode(7, OUTPUT);
  digitalWrite(8, LOW); pinMode(8, OUTPUT);
  digitalWrite(10, LOW); pinMode(10, OUTPUT);
  digitalWrite(11, LOW); pinMode(11, OUTPUT);

  digitalWrite(STEP_PIN, LOW); pinMode(STEP_PIN, OUTPUT);
  digitalWrite(A3, LOW); pinMode(A3, OUTPUT);  // No STEP pulses to second driver.
  digitalWrite(DIR_PIN, FORWARD_LEVEL); pinMode(DIR_PIN, OUTPUT);
  // A hardware ENABLE pull-up is needed during reset/bootloader execution.
  Serial.begin(115200);
  Serial.println(F("Stepper 1 test: disabled, no automatic motion."));
  Serial.println(F("Shared ENABLE: isolate the unused second motor."));
  printHelp();
  printStatus();
}

void loop() {
  serviceMotion();
  // Limit serial work per pass; long input must not starve pulse timing.
  for (uint8_t i = 0; i < 8 && Serial.available(); ++i) {
    char ch = Serial.read();
    if (ch == '\r' || ch == '\n') {
      if (overflowed) {
        Serial.println(F("Rejected: command too long."));
      } else if (used) {
        line[used] = '\0';
        handleCommand();
      }
      used = 0;
      overflowed = false;
    } else if (!overflowed) {
      if (used < sizeof(line) - 1) line[used++] = ch;
      else overflowed = true;
    }
  }
}

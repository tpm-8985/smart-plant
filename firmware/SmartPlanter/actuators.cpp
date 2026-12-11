// actuators.cpp — 水泵、風扇與蜂鳴器
//
// 水泵：LR7843 MOSFET 模組，控制腳輸出觸發電位時水泵運轉
// 風扇：馬達驅動模組，INA = LOW、INB = HIGH 時運轉，兩腳都 LOW 時停止
// 蜂鳴器：有源蜂鳴器模組
#include "config.h"
#include "interfaces.h"

static bool pumpRunning = false;
static bool fanRunning  = false;

static uint8_t pumpLevel(bool on) {
  return (on != PUMP_ACTIVE_LOW) ? HIGH : LOW;
}

static uint8_t buzzerLevel(bool on) {
  return (on != BUZZER_ACTIVE_LOW) ? HIGH : LOW;
}

// 先寫入「關閉」電位再設為輸出，避免開機瞬間致動器誤動作
void actuatorsInit() {
  digitalWrite(PIN_PUMP, pumpLevel(false));
  pinMode(PIN_PUMP, OUTPUT);

  digitalWrite(PIN_FAN_INA, LOW);
  digitalWrite(PIN_FAN_INB, LOW);
  pinMode(PIN_FAN_INA, OUTPUT);
  pinMode(PIN_FAN_INB, OUTPUT);

  digitalWrite(PIN_BUZZER, buzzerLevel(false));
  pinMode(PIN_BUZZER, OUTPUT);

  pumpRunning = false;
  fanRunning  = false;
}

void pumpOn() {
  digitalWrite(PIN_PUMP, pumpLevel(true));
  pumpRunning = true;
}

void pumpOff() {
  digitalWrite(PIN_PUMP, pumpLevel(false));
  pumpRunning = false;
}

bool isPumpOn() {
  return pumpRunning;
}

void fanOn() {
  digitalWrite(PIN_FAN_INA, LOW);
  digitalWrite(PIN_FAN_INB, HIGH);
  fanRunning = true;
}

void fanOff() {
  digitalWrite(PIN_FAN_INA, LOW);
  digitalWrite(PIN_FAN_INB, LOW);
  fanRunning = false;
}

bool isFanOn() {
  return fanRunning;
}

void buzzerOn() {
  digitalWrite(PIN_BUZZER, buzzerLevel(true));
}

void buzzerOff() {
  digitalWrite(PIN_BUZZER, buzzerLevel(false));
}

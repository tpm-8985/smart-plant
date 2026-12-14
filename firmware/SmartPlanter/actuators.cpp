// actuators.cpp — 水泵、風扇與蜂鳴器
//
// 水泵：LR7843 MOSFET 模組，控制腳輸出觸發電位時水泵運轉
// 風扇：馬達驅動模組，INA = LOW、INB = HIGH 時運轉，兩腳都 LOW 時停止
// 蜂鳴器：有源蜂鳴器模組
//
// 手動控制：
//   每個致動器都有「自動 / 手動開 / 手動關」三種模式，由 Serial 指令設定，任何狀態下都有效。
//   pumpOn()、fanOn()、buzzerOn() 等函式是自動邏輯（控制狀態機、安全保護）的「要求」，
//   實際輸出 = 手動模式時依手動設定，自動模式時依自動邏輯的要求。
//   例外（安全優先）：
//     - 低水位時水泵一律關閉，手動也無法開啟，避免水泵空轉
//     - 手動開水泵最多 MANUAL_PUMP_MAX_MS，時間到自動關閉並回到自動模式，避免忘記關造成淹水
#include "config.h"
#include "interfaces.h"

// 自動邏輯的要求
static bool autoPump   = false;
static bool autoFan    = false;
static bool autoBuzzer = false;

// 手動模式
static ManualMode pumpMode   = ManualMode::Auto;
static ManualMode fanMode    = ManualMode::Auto;
static ManualMode buzzerMode = ManualMode::Auto;
static unsigned long manualPumpSince = 0;

// 實際輸出
static bool pumpRunning   = false;
static bool fanRunning    = false;
static bool buzzerRunning = false;

static uint8_t pumpLevel(bool on) {
  return (on != PUMP_ACTIVE_LOW) ? HIGH : LOW;
}

static uint8_t buzzerLevel(bool on) {
  return (on != BUZZER_ACTIVE_LOW) ? HIGH : LOW;
}

static bool resolve(ManualMode mode, bool autoRequest) {
  if (mode == ManualMode::On)  return true;
  if (mode == ManualMode::Off) return false;
  return autoRequest;
}

// 依模式與自動要求計算實際輸出並寫入腳位
static void applyPump() {
  const bool on = resolve(pumpMode, autoPump) && isPumpAllowed();
  digitalWrite(PIN_PUMP, pumpLevel(on));
  pumpRunning = on;
}

static void applyFan() {
  const bool on = resolve(fanMode, autoFan);
  digitalWrite(PIN_FAN_INA, LOW);
  digitalWrite(PIN_FAN_INB, on ? HIGH : LOW);
  fanRunning = on;
}

static void applyBuzzer() {
  const bool on = resolve(buzzerMode, autoBuzzer);
  digitalWrite(PIN_BUZZER, buzzerLevel(on));
  buzzerRunning = on;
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

  autoPump = autoFan = autoBuzzer = false;
  pumpMode = fanMode = buzzerMode = ManualMode::Auto;
  pumpRunning = fanRunning = buzzerRunning = false;
}

// 每圈呼叫：處理手動水泵逾時，並依目前水位重新套用水泵輸出
void actuatorsUpdate() {
  if (pumpMode == ManualMode::On && millis() - manualPumpSince >= MANUAL_PUMP_MAX_MS) {
    pumpMode = ManualMode::Auto;
    Serial.println("Manual pump timed out; back to auto");
  }
  applyPump();
}

// ---------- 自動邏輯的要求 ----------
void pumpOn()    { autoPump = true;    applyPump(); }
void pumpOff()   { autoPump = false;   applyPump(); }
void fanOn()     { autoFan = true;     applyFan(); }
void fanOff()    { autoFan = false;    applyFan(); }
void buzzerOn()  { autoBuzzer = true;  applyBuzzer(); }
void buzzerOff() { autoBuzzer = false; applyBuzzer(); }

// ---------- 實際輸出 ----------
bool isPumpOn()   { return pumpRunning; }
bool isFanOn()    { return fanRunning; }
bool isBuzzerOn() { return buzzerRunning; }

// ---------- 手動模式 ----------
void setPumpManual(ManualMode mode) {
  pumpMode = mode;
  if (mode == ManualMode::On) manualPumpSince = millis();
  applyPump();
}
void setFanManual(ManualMode mode)    { fanMode = mode;    applyFan(); }
void setBuzzerManual(ManualMode mode) { buzzerMode = mode; applyBuzzer(); }

ManualMode pumpManual()   { return pumpMode; }
ManualMode fanManual()    { return fanMode; }
ManualMode buzzerManual() { return buzzerMode; }

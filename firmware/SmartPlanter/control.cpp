// control.cpp — 控制狀態機
//
// 狀態：
//   IDLE      待機：依濕度決定是否澆水或風乾
//   WATERING  澆水：水泵運轉，時間到或水位不足就停止
//   SOAKING   等待滲透：水泵、風扇關閉，固定等待 SOAK_WAIT_MS 後回到待機
//   DRYING    風乾：土壤過濕時開啟風扇，濕度回到門檻以下就關閉
//   FAULT     感測器異常：水泵、風扇全部關閉，讀值恢復後先等待滲透時間再回到待機
//
// 澆水：
//   濕度持續低於 MOISTURE_DRY 滿 PUMP_ON_DELAY_MS 才澆一輪。每輪依缺水量計算澆水時間，
//   澆完等待 SOAK_WAIT_MS，回到待機後若仍持續低於門檻，再計時、再澆一輪；回到門檻以上即完成。
//   連續澆滿 MAX_WATERING_ROUNDS 輪仍未達標時暫停自動澆水，避免感測器脫落時一直抽水。
//
// 風扇：
//   濕度持續高於 MOISTURE_WET 滿 FAN_ON_DELAY_MS 才開風扇，降到 MOISTURE_WET（含）以下就關閉。
//
// 手動控制（Serial 指令）在 actuators.cpp 處理，會蓋過這裡的開關要求，狀態機本身照常運作。
//
// 所有計時都使用 millis()，不使用 delay()，確保安全檢查與通知能持續執行。
#include "config.h"
#include "interfaces.h"

enum ControlState {
  STATE_IDLE,
  STATE_WATERING,
  STATE_SOAKING,
  STATE_DRYING,
  STATE_FAULT
};

static ControlState currentState = STATE_IDLE;
static unsigned long stateStartTime = 0;      // 進入目前狀態的時間
static unsigned long wateringDurationMs = 0;  // 本輪澆水時間
static uint8_t wateringRound = 0;             // 本次補水進行到第幾輪；0 表示未在補水
static bool wateringPaused = false;           // 澆滿輪數仍未達目標，暫停自動澆水
static unsigned long wateringPausedAt = 0;

// 持續確認計時：待機中濕度開始低於 / 高於門檻的時間；中途回到門檻內就重新計時
static bool dryPending = false;
static unsigned long drySince = 0;
static bool wetPending = false;
static unsigned long wetSince = 0;

static void enterState(ControlState nextState) {
  currentState = nextState;
  stateStartTime = millis();
  dryPending = false;   // 換狀態後重新計時
  wetPending = false;
}

static void stopPumpAndFan() {
  pumpOff();
  fanOff();
}

// 計算本輪澆水時間（毫秒）
//   固定模式：每輪固定 FIXED_WATER_MS
//   自適應模式：MIN +（MAX − MIN）×（目標 − 目前濕度）÷ 目標，越乾澆越久
static unsigned long calculateWateringDuration(int moisture) {
  if (WATERING_MODE == WateringMode::Fixed) {
    return FIXED_WATER_MS;
  }

  long percentage = ((long)(TARGET_MOISTURE - moisture) * 100L) / TARGET_MOISTURE;
  percentage = constrain(percentage, 0L, 100L);
  return ADAPTIVE_MIN_WATER_MS
       + ((ADAPTIVE_MAX_WATER_MS - ADAPTIVE_MIN_WATER_MS) * (unsigned long)percentage) / 100UL;
}

static void finishWatering(const char* reason, int moisture) {
  Serial.print(reason);
  Serial.print(moisture);
  Serial.print("%, rounds ");
  Serial.println((int)wateringRound);
  wateringRound = 0;
}

// 待機：依濕度決定下一步
static void updateIdle(int moisture, unsigned long now) {
  pumpOff();
  fanOff();

  // 暫停期滿，允許重新嘗試自動澆水
  if (wateringPaused && now - wateringPausedAt >= WATERING_RETRY_MS) {
    wateringPaused = false;
  }

  // ---------- 太乾：持續低於門檻滿 PUMP_ON_DELAY_MS 才澆水 ----------
  if (moisture < MOISTURE_DRY) {
    wetPending = false;
    if (!dryPending) {
      dryPending = true;
      drySince = now;
      return;
    }
    if (now - drySince < PUMP_ON_DELAY_MS || wateringPaused) {
      return;
    }

    // 已澆滿輪數仍未達目標：暫停自動澆水，避免感測器異常時一直抽水
    if (wateringRound >= MAX_WATERING_ROUNDS) {
      finishWatering("Watering paused (max rounds) at ", moisture);
      wateringPaused = true;
      wateringPausedAt = now;
      dryPending = false;
      return;
    }

    // 水位不足時不開泵，等補水後再繼續（計時保留，補水後立即澆）
    if (!isPumpAllowed()) {
      return;
    }

    wateringDurationMs = calculateWateringDuration(moisture);
    wateringRound++;

    Serial.print("Watering round ");
    Serial.print((int)wateringRound);
    Serial.print(", moisture ");
    Serial.print(moisture);
    Serial.print("%, water ");
    Serial.print(wateringDurationMs);
    Serial.println(" ms");

    fanOff();
    pumpOn();
    enterState(STATE_WATERING);
    return;
  }

  // 回到門檻以上：補水完成
  dryPending = false;
  if (wateringRound > 0) {
    finishWatering("Watering done at ", moisture);
  }

  // ---------- 太濕：持續高於門檻滿 FAN_ON_DELAY_MS 才開風扇 ----------
  if (moisture > MOISTURE_WET) {
    if (!wetPending) {
      wetPending = true;
      wetSince = now;
    } else if (now - wetSince >= FAN_ON_DELAY_MS) {
      fanOn();
      enterState(STATE_DRYING);
    }
  } else {
    wetPending = false;
  }
}

void controlInit() {
  stopPumpAndFan();
  wateringDurationMs = 0;
  wateringRound = 0;
  wateringPaused = false;
  dryPending = false;
  wetPending = false;
  stateStartTime = millis();
  currentState = STATE_IDLE;
}

void controlUpdate(int moisture) {
  const unsigned long now = millis();

  // 最優先：感測器讀值異常時立即停止水泵與風扇
  if (moisture < 0 || moisture > 100) {
    stopPumpAndFan();
    wateringRound = 0;
    if (currentState != STATE_FAULT) {
      enterState(STATE_FAULT);
    }
    return;
  }

  // 讀值恢復：先等待一段時間，避免讀值時好時壞造成水泵反覆開關
  if (currentState == STATE_FAULT) {
    stopPumpAndFan();
    enterState(STATE_SOAKING);
    return;
  }

  switch (currentState) {
    case STATE_IDLE:
      updateIdle(moisture, now);
      break;

    case STATE_WATERING:
      // 水位不足或澆水時間到：停止澆水，進入等待滲透
      if (!isPumpAllowed() || now - stateStartTime >= wateringDurationMs) {
        stopPumpAndFan();
        enterState(STATE_SOAKING);
      }
      break;

    case STATE_SOAKING:
      stopPumpAndFan();
      if (now - stateStartTime >= SOAK_WAIT_MS) {
        enterState(STATE_IDLE);
      }
      break;

    case STATE_DRYING:
      pumpOff();
      fanOn();
      if (moisture <= MOISTURE_WET) {
        fanOff();
        enterState(STATE_IDLE);
      }
      break;

    case STATE_FAULT:
      stopPumpAndFan();
      break;
  }
}

// 狀態名稱；不含逗號與空白，可直接寫入 CSV
const char* controlStateName() {
  switch (currentState) {
    case STATE_IDLE:
      if (dryPending) return "IDLE_WAIT_WATER";   // 持續過乾計時中
      if (wetPending) return "IDLE_WAIT_FAN";     // 持續過濕計時中
      return "IDLE";
    case STATE_WATERING: return "WATERING";
    case STATE_SOAKING:  return "SOAKING";
    case STATE_DRYING:   return "DRYING";
    case STATE_FAULT:    return "FAULT";
  }
  return "UNKNOWN";
}

int controlWateringRound() {
  return wateringRound;
}

// control.cpp — 控制狀態機
//
// 狀態：
//   IDLE      待機：依濕度決定是否澆水或風乾
//   WATERING  澆水：水泵運轉，時間到或水位不足就停止
//   SOAKING   等待滲透：水泵、風扇關閉，等水分到達感測器、讀值平穩後回到待機
//   DRYING    風乾：土壤過濕時開啟風扇，濕度降低後關閉（遲滯）
//   FAULT     感測器異常：水泵、風扇全部關閉，讀值恢復後先等待讀值穩定
//
// 自適應澆水：
//   連續 CONFIRM_SAMPLES 次讀值都低於 MOISTURE_DRY 時開始補水。每一輪依缺水量計算澆水時間，
//   澆完後等待滲透再重新判斷，仍然連續低於 TARGET_MOISTURE 就再澆一輪；只要有讀值達到目標即停止。
//   每輪只補缺水量的一部分、等水分滲透後再量，可避免讀值延遲上升造成澆水過量。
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
static bool manualFan = false;                // Serial 指令開啟的手動風扇（僅待機時有效）

static void enterState(ControlState nextState) {
  currentState = nextState;
  stateStartTime = millis();
}

static void stopPumpAndFan() {
  pumpOff();
  fanOff();
}

// 計算本輪澆水時間（毫秒）
//   固定模式：每輪固定 FIXED_WATER_MS
//   自適應模式：
//     1. 土壤非常乾時用短脈衝，讓表層先吸水
//     2. 其他情況依缺水量計算：ADAPTIVE_MS_PER_PERCENT ×（目標 − 目前濕度），
//        並限制在 ADAPTIVE_MIN_WATER_MS 到 ADAPTIVE_MAX_WATER_MS 之間
static unsigned long calculateWateringDuration(int moisture) {
  if (WATERING_MODE == WateringMode::Fixed) {
    return FIXED_WATER_MS;
  }

  if (moisture < VERY_DRY_MOISTURE) {
    return VERY_DRY_PULSE_MS;
  }

  const long deficit = TARGET_MOISTURE - moisture;
  unsigned long duration = ADAPTIVE_MS_PER_PERCENT * (unsigned long)max(deficit, 0L);
  if (duration < ADAPTIVE_MIN_WATER_MS) duration = ADAPTIVE_MIN_WATER_MS;
  if (duration > ADAPTIVE_MAX_WATER_MS) duration = ADAPTIVE_MAX_WATER_MS;
  return duration;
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
  if (manualFan) fanOn();
  else fanOff();

  // 最近 CONFIRM_SAMPLES 次讀值是否都低於門檻（開機後資料不足時為 false）
  const bool belowDry    = soilRecentAllBelow(MOISTURE_DRY);
  const bool belowTarget = soilRecentAllBelow(TARGET_MOISTURE);

  // 補水中且已不再連續低於目標：本次補水完成
  if (wateringRound > 0 && !belowTarget) {
    finishWatering("Watering done at ", moisture);
  }

  // 尚未補水時，要低於 MOISTURE_DRY 才開始；補水中則持續到達成 TARGET_MOISTURE
  const bool needWater = (wateringRound > 0) ? belowTarget : belowDry;

  // 暫停期滿，允許重新嘗試自動澆水
  if (wateringPaused && now - wateringPausedAt >= WATERING_RETRY_MS) {
    wateringPaused = false;
  }

  if (needWater && !wateringPaused) {
    // 已澆滿輪數仍未達目標：暫停自動澆水，避免感測器異常時一直抽水
    if (wateringRound >= MAX_WATERING_ROUNDS) {
      finishWatering("Watering paused (max rounds) at ", moisture);
      wateringPaused = true;
      wateringPausedAt = now;
      return;
    }

    // 水位不足時不開泵，等補水後再繼續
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

  // 濕度過高且讀值平穩才開風扇；剛澆完水時讀值會暫時衝高，不能當成過濕
  if (moisture > MOISTURE_WET && isMoistureStable()) {
    fanOn();
    enterState(STATE_DRYING);
  }
}

void controlInit() {
  stopPumpAndFan();
  wateringDurationMs = 0;
  wateringRound = 0;
  wateringPaused = false;
  manualFan = false;
  stateStartTime = millis();
  currentState = STATE_IDLE;
}

void controlSetManualFan(bool on) {
  manualFan = on;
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

  // 讀值恢復：先等待讀值穩定，避免讀值時好時壞造成水泵反覆開關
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

    case STATE_SOAKING: {
      stopPumpAndFan();
      const unsigned long waited = now - stateStartTime;
      if ((waited >= SOAK_MIN_WAIT_MS && isMoistureStable()) || waited >= SOAK_MAX_WAIT_MS) {
        enterState(STATE_IDLE);
      }
      break;
    }

    case STATE_DRYING: {
      pumpOff();
      fanOn();
      // 遲滯：降到 MOISTURE_WET − DRYING_HYSTERESIS 以下才關風扇，避免在門檻附近頻繁開關
      if (moisture <= MOISTURE_WET - DRYING_HYSTERESIS) {
        fanOff();
        enterState(STATE_IDLE);
      }
      break;
    }

    case STATE_FAULT:
      stopPumpAndFan();
      break;
  }
}

const char* controlStateName() {
  switch (currentState) {
    case STATE_IDLE:     return "IDLE";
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

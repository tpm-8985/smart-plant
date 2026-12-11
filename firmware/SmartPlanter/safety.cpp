// safety.cpp — 水位偵測與低水位保護
//
// 紅外線感測器的光束被遮斷代表水箱已低於安全水位。
// 進入與解除低水位都需要持續確認一段時間，避免水面晃動造成誤判：
//   正常 → 低水位：光束持續被遮斷 LOW_CONFIRM_MS
//   低水位 → 正常：光束持續恢復 RECOVER_CONFIRM_MS（期間再被遮斷就重新計時）
// 低水位期間水泵保持關閉、禁止開泵，蜂鳴器間歇鳴叫。
#include "config.h"
#include "interfaces.h"

static bool lowWater = true;                 // 開機時先禁止開泵，第一次檢查時再依實際讀值決定
static bool firstCheck = true;
static bool lowPending = false;              // 正在確認是否低水位
static unsigned long lowPendingSince = 0;
static bool recoverPending = false;          // 正在確認是否已補水
static unsigned long recoverPendingSince = 0;

void safetyInit() {
  pinMode(PIN_WATER_LEVEL, INPUT_PULLUP);
  pumpOff();
  lowWater = true;
  firstCheck = true;
  lowPending = false;
  recoverPending = false;
}

bool isLowWater() {
#if SIMULATE_SENSORS
  return simLowWater;
#else
  const int value = digitalRead(PIN_WATER_LEVEL);
  return WATER_LEVEL_ACTIVE_LOW ? value == LOW : value == HIGH;
#endif
}

bool checkWaterSafety() {
  const unsigned long now = millis();
  const bool raw = isLowWater();

  // 開機後第一次檢查直接採用目前讀值，水位正常時不必等待確認
  if (firstCheck) {
    firstCheck = false;
    lowWater = raw;
    if (!lowWater) buzzerOff();
  }

  if (!lowWater) {
    if (raw) {
      if (!lowPending) {
        lowPending = true;
        lowPendingSince = now;
      } else if (now - lowPendingSince >= LOW_CONFIRM_MS) {
        lowWater = true;
        lowPending = false;
        recoverPending = false;
        pumpOff();
      }
    } else {
      lowPending = false;
    }
  } else {
    if (!raw) {
      if (!recoverPending) {
        recoverPending = true;
        recoverPendingSince = now;
      } else if (now - recoverPendingSince >= RECOVER_CONFIRM_MS) {
        lowWater = false;
        recoverPending = false;
        buzzerOff();
      }
    } else {
      recoverPending = false;
    }
  }

  if (lowWater) {
    pumpOff();
    if ((now / BEEP_HALF_MS) % 2 == 0) buzzerOn();
    else buzzerOff();
  }
  return lowWater;
}

bool isPumpAllowed() {
  return !lowWater;
}

// soil_sensor.cpp — 土壤濕度感測
//
// 讀取 FC-28 土壤濕度感測器的類比輸出，依乾、濕兩個校正端點換算成 0–100%。
// 每次量測都存入歷史紀錄，用來確認濕度是否持續低於目標，以及判斷讀值是否平穩。
#include "config.h"
#include "interfaces.h"

// 最近 STABLE_WINDOW 次量測的環狀緩衝區
static int history[STABLE_WINDOW];
static uint8_t histCount = 0;   // 目前有效筆數
static uint8_t histHead  = 0;   // 下一筆要寫入的位置
static int lastRaw = -1;

// 最近 FAN_AVERAGE_SAMPLES 次量測，用來計算風扇判斷用的平均濕度
static int avgHistory[FAN_AVERAGE_SAMPLES];
static uint8_t avgCount = 0;
static uint8_t avgHead  = 0;
static long    avgSum   = 0;

void soilInit() {
#if !SIMULATE_SENSORS
  analogReadResolution(SOIL_ADC_BITS);
  pinMode(PIN_SOIL_SENSOR, INPUT);
#endif
}

// 連續讀取 SOIL_RAW_SAMPLES 次取平均，降低雜訊。
// 讀到 0 或最大值代表感測器未接好或短路，回傳 -1。
int readSoilRaw() {
  long sum = 0;
  for (uint8_t i = 0; i < SOIL_RAW_SAMPLES; ++i) {
    const int value = analogRead(PIN_SOIL_SENSOR);
    if (value <= 0 || value >= SOIL_ADC_MAX) {
      return -1;
    }
    sum += value;
  }
  return (sum + SOIL_RAW_SAMPLES / 2) / SOIL_RAW_SAMPLES;
}

// 量測一次並換算成濕度百分比；讀值異常回傳 -1
static int measureMoisture() {
#if SIMULATE_SENSORS
  lastRaw = -1;
  return simMoisture;
#else
  lastRaw = readSoilRaw();
  if (lastRaw < 0) {
    return -1;
  }
  const long range = (long)SOIL_RAW_DRY - SOIL_RAW_WET;
  const long moisture = (((long)SOIL_RAW_DRY - lastRaw) * 100 + range / 2) / range;
  return (int)constrain(moisture, 0L, 100L);
#endif
}

// 量測一次並寫入歷史紀錄。讀值異常時清空紀錄，恢復後重新累積。
int readSoilMoisture() {
  const int moisture = measureMoisture();
  if (moisture < 0) {
    histCount = 0;
    avgCount = 0;
    avgSum = 0;
    return -1;
  }
  history[histHead] = moisture;
  histHead = (histHead + 1) % STABLE_WINDOW;
  if (histCount < STABLE_WINDOW) {
    histCount++;
  }

  // 平均用的紀錄：緩衝區已滿時先減掉最舊的一筆
  if (avgCount == FAN_AVERAGE_SAMPLES) {
    avgSum -= avgHistory[avgHead];
  } else {
    avgCount++;
  }
  avgHistory[avgHead] = moisture;
  avgSum += moisture;
  avgHead = (avgHead + 1) % FAN_AVERAGE_SAMPLES;
  return moisture;
}

// 最近 FAN_AVERAGE_SAMPLES 次讀值的平均濕度 (%)。
// 資料不足（開機或讀值異常恢復後未滿 FAN_AVERAGE_SAMPLES 次）時回傳 -1。
float soilRecentAverage() {
  if (avgCount < FAN_AVERAGE_SAMPLES) {
    return -1.0f;
  }
  return (float)avgSum / FAN_AVERAGE_SAMPLES;
}

int soilLastRaw() {
  return lastRaw;
}

// 最近 CONFIRM_SAMPLES 次讀值是否每一次都低於 threshold。
// 資料不足（開機或讀值異常恢復後未滿 CONFIRM_SAMPLES 次）時回傳 false。
bool soilRecentAllBelow(int threshold) {
  if (histCount < CONFIRM_SAMPLES) {
    return false;
  }
  for (uint8_t k = 1; k <= CONFIRM_SAMPLES; ++k) {
    if (history[(histHead + STABLE_WINDOW - k) % STABLE_WINDOW] >= threshold) {
      return false;
    }
  }
  return true;
}

// 最近 STABLE_WINDOW 次的最高與最低值相差不超過 STABLE_MAX_RANGE 時視為平穩。
// 剛澆完水時讀值會先上升或衝高，期間會判定為不平穩。
bool isMoistureStable() {
  if (histCount < STABLE_WINDOW) {
    return false;
  }
  int lo = history[0];
  int hi = history[0];
  for (uint8_t i = 1; i < STABLE_WINDOW; ++i) {
    if (history[i] < lo) lo = history[i];
    if (history[i] > hi) hi = history[i];
  }
  return hi - lo <= STABLE_MAX_RANGE;
}

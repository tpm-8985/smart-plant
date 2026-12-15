// SmartPlanter.ino — 智慧澆水盆栽主程式
//
// 硬體：Arduino UNO R4 WiFi、FC-28 土壤濕度感測器、紅外線水位感測器、
//       微型水泵（LR7843 MOSFET 模組）、風扇（馬達驅動模組）、有源蜂鳴器
//
// 主迴圈每一圈依序執行：
//   1. 安全檢查：確認水位，低水位時停泵並鳴叫
//   2. 量測：每 SAMPLE_INTERVAL_MS 量一次土壤濕度
//   3. 控制：狀態機依濕度決定澆水、等待滲透或風乾
//   4. 顯示：LED 點陣顯示濕度與狀態，Serial 輸出紀錄
//   5. 通知：依異常狀態排入 Email 通知，並處理 Wi-Fi 與寄信
// 整個迴圈不使用 delay()，安全檢查每一圈都會執行。
#include "config.h"
#include "interfaces.h"

// 模擬模式的假資料（SIMULATE_SENSORS 為 1 時由 Serial 指令設定）
int simMoisture = SIM_INITIAL_MOISTURE;
bool simLowWater = SIM_INITIAL_LOW_WATER;

int latestMoisture = -1;          // 最新一次量測的濕度；-1 表示讀值異常
unsigned long lastSampleAt = 0;   // 上次量測時間
bool lastLowWater = false;        // 本圈安全檢查的結果
String serialLine;                // Serial 指令緩衝區

void updateAlerts(bool lowWater, int moisture);
void printStatus();
void handleSerialCommands();

void setup() {
  Serial.begin(SERIAL_BAUD);
  const unsigned long t0 = millis();
  while (!Serial && millis() - t0 < SERIAL_STARTUP_WAIT_MS) {}   // 未接電腦時不會一直等待

  // 最先初始化致動器，確保開機時水泵與風扇都是關閉的
  actuatorsInit();
  soilInit();
  safetyInit();
  controlInit();
  displayInit();
  wifiInit();
  mailInit();

  latestMoisture = readSoilMoisture();
  lastSampleAt = millis();

  Serial.println("Smart Planter started");
  Serial.print("Watering mode: ");
  Serial.print(WATERING_MODE == WateringMode::Adaptive ? "adaptive" : "fixed");
  Serial.print(", target ");
  Serial.print(TARGET_MOISTURE);
  Serial.println("%");
#if CSV_LOG
  Serial.println("time_s,raw,moisture,stable,state,pump,fan,low_water");
#endif
#if SIMULATE_SENSORS
  Serial.println("Simulation mode: M=20 set moisture, W=1 / W=0 low water on / off");
#endif
  Serial.println("Commands: F=1 / F=0 manual fan on / off (idle only)");

  printStatus();
}

void loop() {
  handleSerialCommands();

  // 1. 安全檢查
  const bool lowWater = checkWaterSafety();
  lastLowWater = lowWater;

  // 2. 定時量測
  const unsigned long now = millis();
  bool newSample = false;
  if (now - lastSampleAt >= SAMPLE_INTERVAL_MS) {
    lastSampleAt = now;
    latestMoisture = readSoilMoisture();
    newSample = true;
  }

  // 3. 控制
  controlUpdate(latestMoisture);

  // 4. 顯示與紀錄
  displayUpdate(latestMoisture, lowWater);
#if DEBUG_PRINT
  if (newSample) {
    printStatus();
  }
#endif

  // 5. 通知
  updateAlerts(lowWater, latestMoisture);

  // 建立 Wi-Fi 或 SSL 連線可能卡住數秒，只在水泵關閉時執行，確保不會延誤關泵
  if (!isPumpOn()) {
    wifiUpdate();
    mailUpdate();
  }
}

// 依目前狀態排入或解除 Email 通知；同一異常只寄一次，由 mail_service 負責
void updateAlerts(bool lowWater, int moisture) {
  if (lowWater) sendAlert(ALERT_LOW_WATER);
  else clearAlert(ALERT_LOW_WATER);

  const bool sensorFault = moisture < 0 || moisture > 100;
  if (sensorFault) sendAlert(ALERT_SENSOR_FAULT);
  else clearAlert(ALERT_SENSOR_FAULT);

  // 過濕：與風扇使用相同的判斷，最近 1 分鐘的平均濕度達到門檻且讀值平穩時通知，
  // 降到關風扇的門檻以下才重置，避免平均濕度在門檻附近時重複寄信
  if (!sensorFault) {
    const float average = soilRecentAverage();
    if (average >= MOISTURE_WET && isMoistureStable()) sendAlert(ALERT_TOO_WET);
    else if (average >= 0 && average <= MOISTURE_WET - DRYING_HYSTERESIS) clearAlert(ALERT_TOO_WET);
  }
}

// 輸出一筆系統狀態。CSV 欄位：
//   開機後秒數, 原始值, 濕度, 是否平穩, 狀態, 水泵, 風扇, 低水位
// 濕度為 -1 表示讀值異常
void printStatus() {
#if CSV_LOG
  Serial.print(millis() / 1000.0, 1);       Serial.print(',');
  Serial.print(soilLastRaw());               Serial.print(',');
  Serial.print(latestMoisture);              Serial.print(',');
  Serial.print(isMoistureStable() ? 1 : 0);  Serial.print(',');
  Serial.print(controlStateName());          Serial.print(',');
  Serial.print(isPumpOn() ? 1 : 0);          Serial.print(',');
  Serial.print(isFanOn() ? 1 : 0);           Serial.print(',');
  Serial.println(lastLowWater ? 1 : 0);
#else
  Serial.print("Moisture: ");
  if (latestMoisture < 0) {
    Serial.print("SENSOR_FAULT");
  } else {
    Serial.print(latestMoisture);
    Serial.print('%');
  }
  Serial.print(isMoistureStable() ? " stable" : " changing");
  Serial.print(" | Low water: ");
  Serial.print(lastLowWater ? "YES" : "no");
  Serial.print(" | Pump: ");
  Serial.print(isPumpOn() ? "ON" : "off");
  Serial.print(" | Fan: ");
  Serial.print(isFanOn() ? "ON" : "off");
  Serial.print(" | State: ");
  Serial.print(controlStateName());
  Serial.print(" | Round: ");
  Serial.println(controlWateringRound());
#endif
}

// 讀取 Serial 指令（一行一個指令，只處理已收到的字元，不會等待輸入）
//   M=數字  設定模擬濕度（僅模擬模式）
//   W=1/0   設定模擬低水位（僅模擬模式）
//   F=1/0   待機時手動開關風扇
void handleSerialCommands() {
  while (Serial.available() > 0) {
    const char c = Serial.read();

    if (c != '\n' && c != '\r') {
      if (serialLine.length() < SERIAL_COMMAND_MAX_LENGTH) serialLine += c;
      continue;
    }
    if (serialLine.length() == 0) continue;

    serialLine.trim();
    if (serialLine.startsWith("M=")) {
      const String num = serialLine.substring(2);
      const int value = num.toInt();
      const bool isNumber = num.length() > 0 && (isDigit(num[0]) || num == "-1");
      if (isNumber && value >= -1 && value <= 100) {
        simMoisture = value;
        Serial.print("Set moisture: ");
        Serial.println(simMoisture);
      } else {
        Serial.println("Invalid moisture");
      }
    } else if (serialLine == "W=1") {
      simLowWater = true;
      Serial.println("Low water simulated");
    } else if (serialLine == "W=0") {
      simLowWater = false;
      Serial.println("Water level normal");
    } else if (serialLine == "F=1") {
      controlSetManualFan(true);
      Serial.println("Manual fan ON");
    } else if (serialLine == "F=0") {
      controlSetManualFan(false);
      Serial.println("Manual fan OFF");
    } else {
      Serial.println("Unknown command");
    }
    serialLine = "";
  }
}

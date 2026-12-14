// interfaces.h — 各模組對外提供的函式
//
// 系統分為以下模組，每個模組的實作在對應的 .cpp 檔：
//   soil_sensor  土壤濕度量測、連續確認與平穩判斷
//   actuators    水泵、風扇、蜂鳴器
//   safety       水位偵測與低水位保護
//   control      控制狀態機（自適應澆水、等待滲透、風乾）
//   display      LED 點陣顯示濕度與系統狀態
//   wifi_service / mail_service  Wi-Fi 連線與 Email 通知
#pragma once
#include <Arduino.h>

// ---------- 土壤濕度感測 soil_sensor.cpp ----------
void soilInit();                         // 初始化感測器腳位
int  readSoilRaw();                      // 讀取原始類比值（多次平均）；讀值異常回傳 -1
int  readSoilMoisture();                 // 量測一次並回傳濕度 0–100 (%)；讀值異常回傳 -1
int  soilLastRaw();                      // 最近一次量測的原始值
bool soilRecentAllBelow(int threshold);  // 最近 CONFIRM_SAMPLES 次讀值是否每一次都低於 threshold
bool isMoistureStable();                 // 最近 STABLE_WINDOW 次的讀值是否平穩

// ---------- 致動器 actuators.cpp ----------
// pumpOn() 等函式是自動邏輯的「要求」；手動模式不是 Auto 時，實際輸出依手動設定。
// isPumpOn() 等函式回傳實際輸出。
enum class ManualMode : uint8_t { Auto, On, Off };

void actuatorsInit();          // 初始化，所有致動器設為關閉、自動模式
void actuatorsUpdate();        // 每圈呼叫：手動水泵逾時、依水位重新套用水泵輸出
void pumpOn();
void pumpOff();
bool isPumpOn();
void fanOn();
void fanOff();
bool isFanOn();
void buzzerOn();
void buzzerOff();
bool isBuzzerOn();
void setPumpManual(ManualMode mode);     // Serial 指令 P=1 / P=0 / P=A
void setFanManual(ManualMode mode);      // Serial 指令 F=1 / F=0 / F=A
void setBuzzerManual(ManualMode mode);   // Serial 指令 B=1 / B=0 / B=A
ManualMode pumpManual();
ManualMode fanManual();
ManualMode buzzerManual();

// ---------- 水位與安全 safety.cpp ----------
void safetyInit();
bool isLowWater();             // 感測器目前是否偵測到低水位（尚未確認）
bool checkWaterSafety();       // 每圈最先呼叫：確認水位、低水位時停泵並鳴叫；回傳是否低水位
bool isPumpAllowed();          // 目前是否允許開啟水泵

// ---------- 控制狀態機 control.cpp ----------
void controlInit();
void controlUpdate(int moisture);    // 每圈呼叫一次；moisture 為最新的單次濕度，用於故障判斷
const char* controlStateName();      // 目前狀態名稱
int  controlWateringRound();         // 目前補水進行到第幾輪；0 表示未在補水

// ---------- LED 點陣顯示 display.cpp ----------
void displayInit();
void displayUpdate(int moisture, bool lowWater);   // 每圈呼叫；畫面有變化時才重新繪製

// ---------- Wi-Fi 與 Email ----------
#include "wifi_service.h"
#include "mail_service.h"

// ---------- 模擬模式的假資料 SmartPlanter.ino ----------
extern int  simMoisture;
extern bool simLowWater;

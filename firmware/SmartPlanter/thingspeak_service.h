#pragma once
// thingspeak_service.h — 定期把系統狀態上傳到 ThingSpeak
// setup 呼叫 thingspeakInit()；loop 每圈呼叫 thingspeakUpdate(最新濕度)。
//
// 欄位對應（ThingSpeak channel 要開 Field 1–8）：
//   1 土壤濕度 %（讀值異常時不送）   2 原始類比值 Raw
//   3 控制狀態 0 IDLE（含等待計時）1 WATERING 2 SOAKING 3 DRYING 4 FAULT
//   4 開機後累計澆水秒數              5 開機後累計開風扇秒數
//   6 水箱低水位 0/1                  7 最近一次澆水長度（秒）
//   8 開機時間 uptime（秒）
void thingspeakInit();
void thingspeakUpdate(int moisture);

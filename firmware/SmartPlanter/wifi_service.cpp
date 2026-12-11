// wifi_service.cpp — Wi-Fi 連線管理
//
// Wi-Fi 名稱與密碼寫在 secrets.h；沒有 secrets.h 或名稱留空時不會嘗試連線，
// 系統的量測、澆水與安全保護仍會正常運作，只是無法寄送 Email。
// 注意：WiFi.begin() 為同步呼叫，連線失敗時可能卡住數秒，
// 因此主程式只在水泵關閉時呼叫 wifiUpdate()。
#include "config.h"
#include "wifi_service.h"
#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD ""
#endif
#include <WiFiS3.h>

namespace {
unsigned long lastAttempt = 0;
bool attempted = false;
bool wasConnected = false;
}

void wifiInit() {
  attempted = false;
  wasConnected = false;
}

bool wifiIsConnected() {
  return WiFi.status() == WL_CONNECTED;
}

void wifiUpdate() {
  const bool connected = wifiIsConnected();

  // 連線狀態改變時輸出訊息
  if (connected != wasConnected) {
    if (connected) {
      Serial.print("WiFi connected. IP: ");
      Serial.println(WiFi.localIP());
    } else {
      Serial.println("WiFi disconnected.");
    }
    wasConnected = connected;
  }
  if (connected || !WIFI_SSID[0]) {
    return;
  }

  // 未連線：第一次立即連線，之後每隔 WIFI_RETRY_MS 重試
  if (!attempted || millis() - lastAttempt >= WIFI_RETRY_MS) {
    attempted = true;
    Serial.println("Connecting to WiFi...");
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    lastAttempt = millis();
  }
}

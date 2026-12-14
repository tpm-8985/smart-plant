// thingspeak_service.cpp — 定期把系統狀態上傳到 ThingSpeak
//
// 欄位定義見 thingspeak_service.h。Write API Key 預設用 config.h 的共用 Key；
// secrets.h 有定義 THINGSPEAK_WRITE_API_KEY 時以它為準（設成 "" 則不上傳）。
//
// 設計重點：
//   - 澆水、開風扇用「累計秒數」：上傳間隔 30 秒，但一次澆水只有幾秒，
//     只傳 0/1 很容易剛好錯過；累計值往上跳就代表有澆，跳多少就是澆多久。
//   - 連線（connect）是同步呼叫，會卡住約 1–2 秒，所以水泵開著時不上傳（主程式也只在水泵關閉時呼叫），
//     避免耽誤低水位保護；也不和 Email 同時連線。
//   - 回應用非阻塞方式逐圈讀取。
#include "thingspeak_service.h"
#include "config.h"
#include "interfaces.h"
#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef THINGSPEAK_WRITE_API_KEY
#define THINGSPEAK_WRITE_API_KEY DEFAULT_THINGSPEAK_WRITE_API_KEY   // config.h 的共用 Key
#endif
#include <WiFiS3.h>
#include <string.h>

namespace {
// 【可更改】上傳間隔；ThingSpeak 免費帳號每個 channel 至少間隔 15 秒
constexpr unsigned long UPLOAD_INTERVAL_MS = 30000UL;
constexpr unsigned long RESPONSE_MS = 5000UL;
const char* HOST = "api.thingspeak.com";

WiFiClient client;
bool busy = false;
bool uploadedOnce = false;
unsigned long lastUploadAt = 0;
unsigned long requestAt = 0;
String reply;

// 致動器統計
unsigned long lastTick = 0;
unsigned long pumpMs = 0;
unsigned long fanMs = 0;
unsigned long pumpStartedAt = 0;
unsigned long lastWaterMs = 0;
bool wasPumpOn = false;

int stateCode() {
  const char* s = controlStateName();
  if (strncmp(s, "IDLE", 4) == 0)     return 0;
  if (strncmp(s, "WATERING", 8) == 0) return 1;
  if (strncmp(s, "SOAKING", 7) == 0)  return 2;
  if (strncmp(s, "DRYING", 6) == 0)   return 3;
  if (strncmp(s, "FAULT", 5) == 0)    return 4;
  return -1;
}

void trackActuators(unsigned long now) {
  const unsigned long dt = now - lastTick;
  lastTick = now;
  const bool pump = isPumpOn();
  if (pump) pumpMs += dt;
  if (isFanOn()) fanMs += dt;
  if (pump && !wasPumpOn) pumpStartedAt = now;
  if (!pump && wasPumpOn) lastWaterMs = now - pumpStartedAt;
  wasPumpOn = pump;
}

void startUpload(int moisture) {
  String url = String("/update?api_key=") + THINGSPEAK_WRITE_API_KEY;
  if (moisture >= 0 && moisture <= 100) url += String("&field1=") + moisture;
  const int raw = soilLastRaw();   // 最近一次量測的原始值，不另外再讀感測器
  if (raw >= 0) url += String("&field2=") + raw;
  url += String("&field3=") + stateCode();
  url += String("&field4=") + (pumpMs / 1000UL);
  url += String("&field5=") + (fanMs / 1000UL);
  url += String("&field6=") + (isLowWater() ? 1 : 0);
  url += String("&field7=") + (lastWaterMs / 1000.0f);
  url += String("&field8=") + (millis() / 1000UL);

  lastUploadAt = millis();
  uploadedOnce = true;
  if (!client.connect(HOST, 80)) {
    Serial.println("ThingSpeak: connect failed; retry next interval.");
    return;
  }
  // HTTP/1.0：回應不會用 chunked 編碼，主體就是 entry id（0 代表失敗）
  client.print(String("GET ") + url + " HTTP/1.0\r\nHost: " + HOST + "\r\nConnection: close\r\n\r\n");
  busy = true;
  requestAt = millis();
  reply = "";
}

void readReply() {
  for (int n = 0; n < 128 && client.available(); ++n) {
    char c = client.read();
    if (reply.length() < 600) reply += c;
  }
  const bool done = !client.connected() && !client.available();
  if (!done && millis() - requestAt < RESPONSE_MS) return;

  client.stop();
  busy = false;
  const int bodyAt = reply.indexOf("\r\n\r\n");
  const long entry = bodyAt >= 0 ? reply.substring(bodyAt + 4).toInt() : 0;
  if (entry > 0) {
    Serial.print("ThingSpeak: uploaded entry ");
    Serial.println(entry);
  } else {
    Serial.println("ThingSpeak: upload rejected or timed out (check API key / interval).");
  }
}
}  // namespace

void thingspeakInit() {
  busy = false;
  uploadedOnce = false;
  lastTick = millis();
  pumpMs = fanMs = lastWaterMs = 0;
  wasPumpOn = false;
  Serial.println(THINGSPEAK_WRITE_API_KEY[0] ? "ThingSpeak ready." : "ThingSpeak disabled (THINGSPEAK_WRITE_API_KEY is empty).");
}

void thingspeakUpdate(int moisture) {
  const unsigned long now = millis();
  trackActuators(now);

  if (busy) { readReply(); return; }
  if (!THINGSPEAK_WRITE_API_KEY[0]) return;
  if (uploadedOnce && now - lastUploadAt < UPLOAD_INTERVAL_MS) return;
  if (isPumpOn() || mailIsBusy()) return;  // 澆水中、寄信中先不連線
  if (!wifiIsConnected()) return;
  startUpload(moisture);
}

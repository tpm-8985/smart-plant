// mail_service.cpp — Email 異常通知
//
// 透過 Gmail SMTP（SSL，連接埠 465）寄送三種異常通知：低水位、土壤過濕、感測器異常。
// 寄信流程拆成多個步驟，每圈只處理一步（送出指令或讀取一段伺服器回應），
// 不會長時間佔用主迴圈；但建立 SSL 連線本身仍為同步呼叫，可能短暫阻塞。
// 帳號與 Gmail 應用程式密碼寫在 secrets.h；未設定密碼時不寄信。
#include "config.h"
#include "mail_service.h"
#include "wifi_service.h"
#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef GOOGLE_APP_PASSWORD
#define GOOGLE_APP_PASSWORD ""
#endif
#ifndef ALERT_EMAIL_FROM
#define ALERT_EMAIL_FROM ""
#endif
#ifndef ALERT_EMAIL_TO
#define ALERT_EMAIL_TO ""
#endif
#ifndef SMTP_HOST
#define SMTP_HOST DEFAULT_SMTP_HOST
#endif
#ifndef SMTP_PORT
#define SMTP_PORT DEFAULT_SMTP_PORT
#endif
#include <WiFiSSLClient.h>

namespace {
// 信件內容（固定的 ASCII 文字）
const char* subjects[] = {"Low water", "Soil too wet", "Soil sensor fault"};
const char* bodies[] = {
  "Water tank is low. Please refill the tank.",
  "Soil is too wet. Please check drainage and ventilation.",
  "Soil sensor reading is invalid. Please check wiring and calibration."
};

WiFiSSLClient client;
bool pending[ALERT_COUNT] = {};          // 等待寄出
bool sent[ALERT_COUNT] = {};             // 已寄出，恢復前不再寄
bool tried[ALERT_COUNT] = {};            // 曾經嘗試過（用於重試間隔）
unsigned long lastAttempt[ALERT_COUNT] = {};
int active = -1;                         // 目前正在寄的通知；-1 表示沒有
int step = 0;                            // SMTP 流程進行到第幾步
unsigned long waitingSince = 0;
String line;                             // 目前讀到的伺服器回應

bool valid(AlertType type) {
  return type >= ALERT_LOW_WATER && type < ALERT_COUNT;
}

// AUTH LOGIN 需要以 Base64 傳送帳號與密碼
String base64(const char* input) {
  const char* alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  String out;
  uint32_t bits = 0;
  int count = -6;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(input); *p; ++p) {
    bits = (bits << 8) | *p;
    count += 8;
    while (count >= 0) {
      out += alphabet[(bits >> count) & 63];
      count -= 6;
    }
  }
  if (count > -6) out += alphabet[((bits << 8) >> (count + 8)) & 63];
  while (out.length() % 4) out += '=';
  return out;
}

// 結束本次寄信；失敗時在 SMTP_RETRY_MS 後重試
void finish(bool success) {
  client.stop();
  if (active >= 0) {
    tried[active] = true;
    lastAttempt[active] = millis();
    if (success) {
      sent[active] = true;
      pending[active] = false;
    }
  }
  if (success) {
    Serial.println("SMTP accepted alert.");
  } else {
    Serial.print("SMTP failed; retry after ");
    Serial.print(SMTP_RETRY_MS / 1000);
    Serial.println(" s.");
  }
  active = -1;
  line = "";
}

// 送出一行 SMTP 指令（不輸出到 Serial，避免洩漏帳密）
void command(const String& value) {
  client.println(value);
  waitingSince = millis();
}

// 讀取伺服器回應，回傳三位數回應碼；尚未讀完回傳 0；逾時或錯誤回傳 -1。
// 多行回應以「250-」開頭，最後一行為「250 」，只取最後一行的代碼。
int response() {
  for (int n = 0; n < SMTP_RESPONSE_BYTES_PER_UPDATE && client.available(); ++n) {
    const char c = client.read();
    if (c == '\n') {
      int code = 0;
      if (line.length() >= 4 && isDigit(line[0]) && isDigit(line[1]) && isDigit(line[2]) && line[3] == ' ') {
        code = (line[0] - '0') * 100 + (line[1] - '0') * 10 + (line[2] - '0');
      }
      line = "";
      if (code) return code;
    } else if (c != '\r') {
      if (line.length() >= SMTP_RESPONSE_MAX_LINE_LENGTH) return -1;
      line += c;
    }
  }
  if (millis() - waitingSince >= SMTP_RESPONSE_MS || (!client.connected() && !client.available())) {
    return -1;
  }
  return 0;
}
}  // namespace

void mailInit() {
  client.stop();
  active = -1;
  line = "";
  for (int i = 0; i < ALERT_COUNT; ++i) {
    pending[i] = sent[i] = tried[i] = false;
    lastAttempt[i] = 0;
  }
  Serial.println(GOOGLE_APP_PASSWORD[0] ? "Mail ready." : "Mail disabled: set GOOGLE_APP_PASSWORD in secrets.h.");
}

bool mailIsBusy() {
  return active >= 0;
}

void sendAlert(AlertType type) {
  if (valid(type) && !sent[type]) pending[type] = true;
}

void clearAlert(AlertType type) {
  if (!valid(type)) return;
  if (active == type) {
    client.stop();
    active = -1;
    line = "";
  }
  pending[type] = sent[type] = tried[type] = false;
}

void mailUpdate() {
  if (!wifiIsConnected()) {
    if (active >= 0) finish(false);
    return;
  }
  if (!GOOGLE_APP_PASSWORD[0]) return;

  // 沒有正在寄的信：找下一封待寄的通知並建立連線
  if (active < 0) {
    for (int i = 0; i < ALERT_COUNT; ++i) {
      if (!pending[i] || sent[i] || (tried[i] && millis() - lastAttempt[i] < SMTP_RETRY_MS)) continue;
      active = i;
      step = 0;
      line = "";
      if (!client.connect(SMTP_HOST, SMTP_PORT)) {
        finish(false);
        return;
      }
      waitingSince = millis();
      return;
    }
    return;
  }

  // 正在寄信：等伺服器回應，回應碼正確才進行下一步
  const int code = response();
  if (!code) return;
  const int expected[] = {220, 250, 334, 334, 235, 250, 250, 354, 250};
  if (code != expected[step]) {
    Serial.print("SMTP response code: ");
    Serial.println(code);
    finish(false);
    return;
  }

  switch (step++) {
    case 0: command("EHLO smart-plant"); break;
    case 1: command("AUTH LOGIN"); break;
    case 2: command(base64(ALERT_EMAIL_FROM)); break;
    case 3: {
      // Google 顯示的應用程式密碼含空格，傳送前先去除
      String password = GOOGLE_APP_PASSWORD;
      password.replace(" ", "");
      command(base64(password.c_str()));
      break;
    }
    case 4: command(String("MAIL FROM:<") + ALERT_EMAIL_FROM + ">"); break;
    case 5: command(String("RCPT TO:<") + ALERT_EMAIL_TO + ">"); break;
    case 6: command("DATA"); break;
    case 7:
      client.println(String("From: Smart Plant <") + ALERT_EMAIL_FROM + ">");
      client.println(String("To: <") + ALERT_EMAIL_TO + ">");
      client.println(String("Subject: Smart Plant - ") + subjects[active]);
      client.println("MIME-Version: 1.0");
      client.println("Content-Type: text/plain; charset=UTF-8");
      client.println();
      client.println(bodies[active]);
      command(".");
      break;
    case 8:
      client.println("QUIT");
      finish(true);
      break;
  }
}

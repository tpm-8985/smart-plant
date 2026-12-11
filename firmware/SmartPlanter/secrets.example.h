// secrets.example.h — 帳密設定範本
//
// 複製一份並改名為 secrets.h，填入實際資料。
// secrets.h 含有密碼，不可上傳 GitHub，也不要隨程式繳交。
#pragma once

// Wi-Fi（UNO R4 WiFi 只支援 2.4 GHz）
#define WIFI_SSID      "your-wifi-name"
#define WIFI_PASSWORD  "your-wifi-password"

// Gmail：寄件帳號須開啟兩步驟驗證，並建立「應用程式密碼」
#define ALERT_EMAIL_FROM     "sender@gmail.com"
#define GOOGLE_APP_PASSWORD  "abcd efgh ijkl mnop"
#define ALERT_EMAIL_TO       "receiver@gmail.com"

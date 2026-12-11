// wifi_service.h — Wi-Fi 連線管理
#pragma once

void wifiInit();          // 開機時呼叫一次
void wifiUpdate();        // 每圈呼叫；斷線時每隔 WIFI_RETRY_MS 重新連線
bool wifiIsConnected();   // 目前是否已連上 Wi-Fi

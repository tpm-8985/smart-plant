// mail_service.h — Email 異常通知
#pragma once

enum AlertType { ALERT_LOW_WATER, ALERT_TOO_WET, ALERT_SENSOR_FAULT, ALERT_COUNT };

void mailInit();                  // 開機時呼叫一次（不會寄出開機通知）
void sendAlert(AlertType type);   // 將通知排入佇列；同一異常寄出成功後，恢復前不會重複寄送
void clearAlert(AlertType type);  // 異常已恢復：取消尚未寄出的通知，並允許下次再寄
void mailUpdate();                // 每圈呼叫；逐步完成 SMTP 寄信流程，一次只處理一封
bool mailIsBusy();                // 是否正在寄信

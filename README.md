# 智慧澆水盆栽 Smart Planter

以 Arduino UNO R4 WiFi 偵測土壤濕度，自動澆水維持目標濕度，並在 LED 點陣顯示濕度。

## 功能

- **自適應澆水**：連續 10 秒的讀值都低於 30% 時開始補水，目標補到 55%。每輪依缺水量計算澆水時間，
  澆完等待水分滲透、讀值平穩後再判斷，仍連續低於 55% 就再澆一輪，達到目標即停止。
- **LED 點陣顯示**：即時顯示平均濕度與系統狀態。
- **低水位保護**：水箱水位不足時停止水泵、蜂鳴器鳴叫，並寄 Email 通知。
- **過濕風乾**：最近 1 分鐘的平均濕度達到 80% 以上、且讀值平穩時開啟風扇，降到 75% 以下自動關閉（開、關門檻相差 5%，避免風扇反覆開關）。
- **感測器異常保護**：讀值異常時停止所有致動器並寄 Email 通知。

## 檔案

| 檔案 | 內容 |
|---|---|
| `SmartPlanter.ino` | 主程式：主迴圈、Serial 輸出與指令 |
| `config.h` | 所有腳位、校正值與控制參數 |
| `interfaces.h` | 各模組對外提供的函式 |
| `soil_sensor.cpp` | 土壤濕度量測、連續確認、平穩判斷 |
| `control.cpp` | 控制狀態機與自適應澆水演算法 |
| `display.cpp` | LED 點陣顯示 |
| `safety.cpp` | 水位偵測與低水位保護 |
| `actuators.cpp` | 水泵、風扇、蜂鳴器 |
| `wifi_service.*`、`mail_service.*` | Wi-Fi 連線與 Email 通知 |
| `secrets.example.h` | 帳密範本，複製為 `secrets.h` 後填入（`secrets.h` 不繳交） |
| `tools/log_serial.py` | 將 Serial 輸出存成 CSV，供實驗分析 |

## 切換澆水模式

修改 `config.h` 的 `WATERING_MODE` 後重新上傳：

```cpp
constexpr WateringMode WATERING_MODE = WateringMode::Adaptive;  // 自適應澆水（預設）
constexpr WateringMode WATERING_MODE = WateringMode::Fixed;     // 固定澆水，每輪 FIXED_WATER_MS
```

## LED 點陣說明

| 位置 | 意義 |
|---|---|
| 中間數字 | 土壤濕度，例如 `45%`；感測器異常時顯示 `--` |
| 右上角一點 | Wi-Fi 已連線 |
| 最下排左側 | 水泵運轉中 |
| 最下排中間 | 風扇運轉中 |
| 最下排右側（閃爍） | 水箱低水位 |

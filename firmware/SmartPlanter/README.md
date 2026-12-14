# 智慧澆水盆栽 Smart Planter

> 這份是程式模組的技術說明。安裝、接線、操作與常見問題請看 [專案首頁的使用說明](../../README.md)。

以 Arduino UNO R4 WiFi 偵測土壤濕度，自動澆水維持目標濕度，並在 LED 點陣顯示濕度。

## 功能

- **自適應澆水**：濕度持續低於 50% 滿 1 分鐘才澆一輪，越乾澆越久（1–5 秒）。
  澆完等待 1 分鐘讓水分滲透，仍持續低於 50% 就再澆一輪，回到 50% 以上即停止。
- **LED 點陣顯示**：即時顯示濕度與系統狀態。
- **低水位保護**：水箱水位不足時停止水泵、蜂鳴器鳴叫，並寄 Email 通知。
- **過濕風乾**：濕度持續高於 75% 滿 1 分鐘時開啟風扇，降到 75% 以下自動關閉。
- **ThingSpeak 雲端紀錄**：每 30 秒上傳濕度與系統狀態，不接電腦也能遠端查看。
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
| `thingspeak_service.*` | 定期上傳資料到 ThingSpeak |
| `secrets.example.h` | 帳密範本，複製為 `secrets.h` 後填入（`secrets.h` 不繳交） |
| `tools/log_serial.py` | 將 Serial 輸出存成 CSV，供實驗分析 |

## 手動控制（Serial 指令）

在 Serial Monitor（115200、換行選 Newline）輸入指令，**任何狀態下都有效**，會蓋過自動控制：

| 指令 | 作用 |
|---|---|
| `P=1` / `P=0` / `P=A` | 水泵 手動開 / 手動關 / 回到自動 |
| `F=1` / `F=0` / `F=A` | 風扇 手動開 / 手動關 / 回到自動 |
| `B=1` / `B=0` / `B=A` | 蜂鳴器 手動開 / 手動關 / 回到自動 |
| `A` | 全部回到自動 |

- 安全限制：**低水位時水泵無法手動開啟**（避免空轉）；手動開水泵最多 `MANUAL_PUMP_MAX_MS`（預設 10 秒），時間到自動關閉並回到自動。
- `F=0` 可做「不開風扇」的對照實驗：濕度過高時狀態仍會顯示 `DRYING`，但風扇實際不轉，ThingSpeak 的累計風扇秒數也不會增加。
- `B=0` 可在低水位時讓蜂鳴器靜音，LED 的低水位指示仍會閃爍。
- 控制狀態機照常運作，手動設定只改變實際輸出。Serial 狀態與 CSV 的 `manual` 欄會顯示目前的手動設定（例如 `F0`；都在自動時為 `-`）。
- 板子重新開機後全部回到自動。

## ThingSpeak 雲端紀錄

板子連上 Wi-Fi 後，每 30 秒把狀態上傳到 ThingSpeak（澆水中不上傳，避免連線卡住時延誤關泵）。

### 設定

預設上傳到全組共用的 channel，Write API Key 已寫在 `config.h` 的 `DEFAULT_THINGSPEAK_WRITE_API_KEY`，不需要另外設定。
上傳程式後，Serial 會出現 `ThingSpeak: uploaded entry N`。

- **同一時間只讓一塊板子上傳**：兩塊板子同時上傳到同一個 channel，數據會混在一起，也可能超過每 15 秒一筆的限制。
- **改傳到自己的 channel**：到 thingspeak.mathworks.com 建立 channel（勾選 Field 1–8），
  把它的 Write API Key 寫進 `secrets.h`，會覆蓋共用的 Key：
  ```cpp
  #define THINGSPEAK_WRITE_API_KEY "你的KEY"
  ```
- **不想上傳**：在 `secrets.h` 寫 `#define THINGSPEAK_WRITE_API_KEY ""`。

### 欄位

| Field | 內容 | 說明 |
|---|---|---|
| 1 | 土壤濕度 (%) | 讀值異常時不上傳 |
| 2 | 原始類比值 | 0–1023，越大越乾，用於校正 |
| 3 | 控制狀態 | 0 待機（含等待計時）/ 1 澆水 / 2 等待滲透 / 3 風扇乾燥 / 4 感測器異常 |
| 4 | 開機後累計澆水秒數 | 數值往上跳代表有澆水；上傳間隔比澆水時間長，用累計值才不會漏記 |
| 5 | 開機後累計開風扇秒數 | |
| 6 | 水箱低水位 | 1 代表需要加水 |
| 7 | 最近一次澆水長度（秒） | 用來驗證自適應澆水 |
| 8 | 開機時間（秒） | 歸零代表板子重新開機 |

板子重開機後 Field 4、5、8 會從 0 重新累計。

### 查看與匯出

- **Private View / Public View**：兩邊的圖表設定分開，各自用圖表右上角 ✏️ 調整。
  看較長區間時設定 **Days** 與 **Results**（最多 8000 筆）；濕度可設 **Average 10** 讓曲線平滑，狀態類欄位不要平均。
- **Sharing**：設為公開後，組員可直接用 Public View 網址查看。
- **Data Import / Export → Export**：下載 CSV，可放進 `data/` 做分析。
- **Channel Settings → Clear Channel**：清空所有數據（無法復原，請先匯出）。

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

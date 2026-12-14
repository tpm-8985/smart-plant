# 智慧澆水盆栽 Smart Planter

國立臺灣師範大學 嵌入式系統設計（CSC0027）第 8 組期末專題。

用一塊 **Arduino UNO R4 WiFi** 偵測盆栽的土壤濕度：太乾時依缺水程度自動澆水，太濕時開風扇吹乾，
水箱沒水時停止水泵並發出警報。濕度即時顯示在板子的 LED 點陣上，並每 30 秒上傳到 ThingSpeak，
不用接電腦也能從手機或網頁查看。

---

## 目錄

1. [系統一覽](#系統一覽)
2. [硬體與接線](#硬體與接線)
3. [快速開始](#快速開始)
4. [運作方式](#運作方式)
5. [看懂板子在做什麼](#看懂板子在做什麼)
6. [手動控制](#手動控制serial-指令)
7. [ThingSpeak 雲端紀錄](#thingspeak-雲端紀錄)
8. [Email 通知](#email-通知)
9. [做實驗與記錄數據](#做實驗與記錄數據)
10. [調整參數](#調整參數)
11. [常見問題](#常見問題)
12. [資料夾結構](#資料夾結構)
13. [分工](#分工)

---

## 系統一覽

| 功能 | 說明 |
|---|---|
| 自動澆水 | 濕度持續低於 **50%** 滿 1 分鐘才澆水，越乾澆越久（1–5 秒）；澆完等 1 分鐘讓水滲透，再決定要不要繼續澆 |
| 過濕風乾 | 濕度持續高於 **75%** 滿 1 分鐘才開風扇，降到 75% 就關閉 |
| 低水位保護 | 水箱水位不足時強制關閉水泵（手動也開不了）、蜂鳴器間歇鳴叫 |
| 感測器異常保護 | 讀值異常（例如線鬆脫）時，水泵和風扇全部關閉 |
| LED 點陣 | 顯示濕度 %、Wi-Fi、水泵、風扇、低水位 |
| 雲端紀錄 | 每 30 秒上傳 8 項數據到 ThingSpeak |
| Email 通知 | 低水位、過濕、感測器異常時寄信（需自行設定 Gmail） |
| 手動控制 | 用 Serial 指令隨時手動開關水泵、風扇、蜂鳴器 |

---

## 硬體與接線

| 元件 | 接腳 | 備註 |
|---|---|---|
| Arduino UNO R4 WiFi | — | 主控板，所有功能都在這塊板子上 |
| FC-28 土壤濕度感測器 | **A0** | 類比輸出 |
| 紅外線水位感測器 | **D2** | 光束被遮斷（低水位）時讀到 LOW |
| 微型水泵（LR7843 MOSFET 模組） | **D7** | 高電位觸發 |
| 風扇（馬達驅動模組） | **D10**（INA）、**D9**（INB） | INA = LOW、INB = HIGH 時運轉 |
| 有源蜂鳴器 | **D8** | 低電位觸發 |

腳位與觸發電位都定義在 [`firmware/SmartPlanter/config.h`](firmware/SmartPlanter/config.h)，換硬體時改那裡就好。

---

## 快速開始

### 1. 安裝軟體

1. 安裝 [Arduino IDE](https://www.arduino.cc/en/software)（2.x 版）。
2. 開啟 IDE，到 **開發板管理員** 搜尋並安裝 **Arduino UNO R4 Boards**。
   Wi-Fi、LED 點陣用到的函式庫都包含在裡面，不用另外安裝。

### 2. 下載程式

```bash
git clone https://github.com/tpm-8985/smart-plant.git
```

### 3. 設定 Wi-Fi

1. 把 `firmware/SmartPlanter/secrets.example.h` 複製一份，改名為 **`secrets.h`**（放在同一個資料夾）。
2. 填入 Wi-Fi 名稱與密碼：
   ```cpp
   #define WIFI_SSID      "your-wifi-name"
   #define WIFI_PASSWORD  "your-wifi-password"
   ```
   - UNO R4 WiFi **只支援 2.4 GHz**，需要網頁登入的 Wi-Fi（例如學校網路）無法使用，建議用手機熱點。
   - `secrets.h` 已列在 `.gitignore`，不會被上傳到 GitHub。
   - 沒有 `secrets.h` 也能編譯執行，只是不會連網（沒有 ThingSpeak 與 Email）。

### 4. 上傳到板子

1. 用 Arduino IDE 開啟 **`firmware/SmartPlanter/SmartPlanter.ino`**（同資料夾的其他檔案會自動出現在分頁）。
2. 開發板選 **Arduino UNO R4 WiFi**，連接埠選板子的 USB 埠。
3. 按 ✓（驗證）確認能編譯，再按 →（上傳）。

### 5. 確認運作

- **LED 點陣**出現濕度數字，例如 `45%`。
- 打開 **Serial Monitor**（右上角放大鏡圖示），鮑率選 **115200**，每秒會出現一行狀態。
- 連上 Wi-Fi 後，LED 右上角會亮一點，Serial 出現 `WiFi connected`，大約 30 秒後出現 `ThingSpeak: uploaded entry N`。

板子之後可以改用 USB 充電器或行動電源供電，不用接著電腦。

---

## 運作方式

系統的核心是一個**狀態機**，同一時間只會在一個狀態，所以澆水和吹風不會同時發生：

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> WATERING : 持續低於 50% 滿 1 分鐘，且水箱有水
    WATERING --> SOAKING : 澆水時間到，或途中低水位
    SOAKING --> IDLE : 等待 1 分鐘
    IDLE --> DRYING : 持續高於 75% 滿 1 分鐘
    DRYING --> IDLE : 降到 75% 以下
    IDLE --> FAULT : 讀值異常
    WATERING --> FAULT : 讀值異常
    SOAKING --> FAULT : 讀值異常
    DRYING --> FAULT : 讀值異常
    FAULT --> SOAKING : 讀值恢復（先觀察 1 分鐘）
```

| 狀態 | 意思 | 水泵 | 風扇 |
|---|---|---|---|
| `IDLE` | 待機，濕度正常 | 關 | 關 |
| `IDLE_WAIT_WATER` | 待機，濕度低於 50%，正在計時 1 分鐘 | 關 | 關 |
| `IDLE_WAIT_FAN` | 待機，濕度高於 75%，正在計時 1 分鐘 | 關 | 關 |
| `WATERING` | 澆水中 | **開** | 關 |
| `SOAKING` | 等待水分滲透到感測器（1 分鐘） | 關 | 關 |
| `DRYING` | 風乾中 | 關 | **開** |
| `FAULT` | 感測器讀值異常 | 關 | 關 |

### 為什麼要「持續 1 分鐘」才動作

感測器讀值會有雜訊，濕度在門檻附近時可能一下 49%、一下 51%。
要求持續 1 分鐘才動作，可以避免水泵、風扇一直開開關關。

### 為什麼澆完要等

水澆下去後，大約要 1 分鐘才會滲到感測器的位置。如果不等就重新判斷，讀值還沒上升，系統會以為還太乾而繼續澆，造成澆水過量。

### 每次澆多久

```
澆水秒數 = 1 秒 + 4 秒 ×（50 − 目前濕度）÷ 50
```

| 目前濕度 | 49% | 45% | 40% | 30% | 20% | 10% | 0% |
|---|---|---|---|---|---|---|---|
| 澆水秒數 | 1.1 | 1.4 | 1.8 | 2.6 | 3.4 | 4.2 | 5.0 |

澆完一輪若仍低於 50%，會再計時、再澆一輪。連續澆滿 25 輪仍未達標（例如感測器沒插在土裡），
會暫停自動澆水 30 分鐘，避免一直抽水。

---

## 看懂板子在做什麼

### LED 點陣（12 × 8）

```
第 0 列  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  ·  ●   ← 右上角：Wi-Fi 已連線
第 1–5 列     5  0  %                         ← 土壤濕度
第 7 列  ●  ●  ●  ·  ●  ●  ●  ·  ·  ●  ●  ●   ← 水泵 ｜ 風扇 ｜ 低水位（閃爍）
```

| 位置 | 意思 |
|---|---|
| 中間數字 | 土壤濕度，例如 `50%`；100% 顯示 `100`；感測器異常顯示 `--` |
| 右上角一點 | Wi-Fi 已連線 |
| 最下排左側 3 點 | 水泵運轉中 |
| 最下排中間 3 點 | 風扇運轉中 |
| 最下排右側 3 點（閃爍） | 水箱低水位，需要加水 |

### Serial 輸出

預設是 CSV 格式（每秒一行），方便存檔分析：

```
time_s,raw,moisture,stable,state,pump,fan,low_water,wifi,manual
125.0,391,51,1,IDLE,0,0,0,1,-
```

| 欄位 | 意思 |
|---|---|
| `time_s` | 開機後秒數 |
| `raw` | 感測器原始值（0–1023，越大越乾） |
| `moisture` | 土壤濕度 %（-1 代表讀值異常） |
| `stable` | 最近 20 秒讀值是否平穩（1 = 平穩） |
| `state` | 目前狀態（見[運作方式](#運作方式)） |
| `pump` / `fan` | 水泵、風扇實際是否運轉（1 = 運轉） |
| `low_water` | 1 = 水箱低水位 |
| `wifi` | 1 = Wi-Fi 已連線 |
| `manual` | 手動設定，例如 `F0` = 風扇被手動關閉；`-` = 全部自動 |

想看比較好讀的文字格式，把 `config.h` 的 `CSV_LOG` 改成 `0`：

```
Moisture: 51% | Raw: 391 stable | Low water: no | Pump: off | Fan: off | WiFi: ON | State: IDLE | Round: 0 | Manual: -
```

---

## 手動控制（Serial 指令）

在 Serial Monitor 下方輸入指令並送出（右下角換行設定選 **Newline**）。**任何狀態下都有效**，會蓋過自動控制：

| 指令 | 作用 |
|---|---|
| `P=1` / `P=0` / `P=A` | 水泵：手動開 / 手動關 / 回到自動 |
| `F=1` / `F=0` / `F=A` | 風扇：手動開 / 手動關 / 回到自動 |
| `B=1` / `B=0` / `B=A` | 蜂鳴器：手動開 / 手動關 / 回到自動 |
| `A` | 全部回到自動 |

- **安全限制**：低水位時水泵無法手動開啟（避免空轉）；手動開水泵最多 10 秒，時間到自動關閉並回到自動。
- **不開風扇的對照實驗**：輸入 `F=0`。濕度過高時狀態仍會顯示 `DRYING`，但風扇不會轉。
- **低水位時靜音**：輸入 `B=0`，LED 的低水位指示仍會閃爍。
- 狀態機照常運作，手動設定只改變實際輸出；板子重新開機後全部回到自動。

---

## ThingSpeak 雲端紀錄

板子連上 Wi-Fi 後，每 30 秒把數據上傳到全組共用的 ThingSpeak channel（Write API Key 已寫在 `config.h`，不用另外設定）。
澆水中不上傳，避免網路連線卡住時延誤關水泵。

### 上傳的欄位

| Field | 內容 | 說明 |
|---|---|---|
| 1 | 土壤濕度 (%) | 讀值異常時不上傳 |
| 2 | 原始值 | 0–1023，越大越乾 |
| 3 | 狀態 | 0 待機（含等待計時）/ 1 澆水 / 2 等待滲透 / 3 風乾 / 4 感測器異常 |
| 4 | 開機後累計澆水秒數 | 數值往上跳就代表有澆水 |
| 5 | 開機後累計開風扇秒數 | |
| 6 | 低水位 | 1 = 需要加水 |
| 7 | 最近一次澆水長度（秒） | |
| 8 | 開機時間（秒） | 歸零代表板子重新開機過 |

> 澆水只有 1–5 秒，比上傳間隔短很多，所以 Field 4 用「累計秒數」而不是「現在有沒有開」，才不會漏記。

### 注意事項

- **同一時間只讓一塊板子上傳**。兩塊板子同時上傳會讓數據混在一起，也可能超過每 15 秒一筆的限制。
- **改傳到自己的 channel**：在 ThingSpeak 建立 channel（勾選 Field 1–8），把它的 Write API Key 寫進 `secrets.h`：
  ```cpp
  #define THINGSPEAK_WRITE_API_KEY "你的KEY"
  ```
  不想上傳就寫 `""`。
- **看較長時間的圖表**：點圖表右上角 ✏️，設定 **Days**（天數）與 **Results**（筆數，最多 8000）；
  濕度可加 **Average 10** 讓曲線平滑，狀態類欄位不要平均。Private View 與 Public View 要各自設定。
- **匯出數據**：Data Import / Export → Export，下載 CSV。
- **清空數據**：Channel Settings → Clear Channel（無法復原，請先匯出）。

---

## Email 通知

在 `secrets.h` 填入 Gmail 帳號與**應用程式密碼**（不是登入密碼，要先開啟兩步驟驗證才能建立）：

```cpp
#define ALERT_EMAIL_FROM     "sender@gmail.com"
#define GOOGLE_APP_PASSWORD  "abcd efgh ijkl mnop"
#define ALERT_EMAIL_TO       "receiver@gmail.com"
```

會在以下情況寄信，同一種異常在恢復前只寄一次：

| 通知 | 條件 |
|---|---|
| Low water | 水箱低水位 |
| Soil too wet | 濕度高於 75% 且讀值平穩 |
| Soil sensor fault | 感測器讀值異常 |

沒填密碼時不寄信，其他功能照常運作。

---

## 做實驗與記錄數據

### 用電腦記錄每秒數據

[`tools/log_serial.py`](firmware/SmartPlanter/tools/log_serial.py) 會把 Serial 輸出存成 CSV：

```bash
pip install pyserial
```

```bash
python firmware/SmartPlanter/tools/log_serial.py /dev/cu.usbmodem1101 run1.csv
```

- 先**關閉 Arduino IDE 的 Serial Monitor**，否則序列埠會被佔用。
- 連接埠名稱在 Arduino IDE 的「工具 → 連接埠」查看（Windows 是 `COM3` 這類名稱）。
- 會產生 `run1.csv`（每秒一行）與 `run1_events.txt`（澆水輪次、手動指令、Wi-Fi 等訊息）。按 Ctrl+C 結束。

### 不接電腦時

用 ThingSpeak 記錄（每 30 秒一筆），實驗結束後匯出 CSV。

### 沒有硬體時測試流程

把 `config.h` 的 `SIMULATE_SENSORS` 改成 `1`，用 Serial 指令輸入假的感測值：

| 指令 | 作用 |
|---|---|
| `M=數字` | 設定模擬濕度，例如 `M=30`；`M=-1` 模擬感測器異常 |
| `W=1` / `W=0` | 模擬低水位 / 水位正常 |

### 實驗數據

過去的實驗數據與分析整理在 [`data/experiment_data.md`](data/experiment_data.md)。

---

## 調整參數

所有參數都在 [`firmware/SmartPlanter/config.h`](firmware/SmartPlanter/config.h)，改完重新上傳即可。常用的有：

| 參數 | 目前值 | 意思 |
|---|---|---|
| `MOISTURE_DRY` | 50 | 低於此濕度 (%) 開始澆水，也是澆水目標 |
| `MOISTURE_WET` | 75 | 高於此濕度 (%) 開風扇 |
| `PUMP_ON_DELAY_MS` | 60000 | 持續低於門檻多久才澆水（毫秒）；澆完的等待時間也是這個值 |
| `FAN_ON_DELAY_MS` | 60000 | 持續高於門檻多久才開風扇（毫秒） |
| `ADAPTIVE_MIN_WATER_MS` / `ADAPTIVE_MAX_WATER_MS` | 1000 / 5000 | 每次澆水的最短 / 最長時間（毫秒） |
| `WATERING_MODE` | `Adaptive` | 改成 `Fixed` 則每次固定澆 `FIXED_WATER_MS` |
| `SOIL_RAW_DRY` / `SOIL_RAW_WET` | 487 / 300 | 感測器校正值，見下方 |
| `MANUAL_PUMP_MAX_MS` | 10000 | 手動開水泵的最長時間（毫秒） |

### 校正感測器

不同的感測器、土壤、板子，讀值會不同，換了任何一樣都建議重新校正：

1. 上傳程式，觀察 Serial 的 `raw` 欄位。
2. 感測器放在**乾土**（或空氣中），記下 raw 值，填入 `SOIL_RAW_DRY`。
3. 感測器插進**泡水的濕土**，記下 raw 值，填入 `SOIL_RAW_WET`。
4. 重新上傳。

---

## 常見問題

| 狀況 | 可能原因與解法 |
|---|---|
| LED 顯示 `--`、狀態 `FAULT` | 感測器讀值異常：檢查 A0 與電源接線是否鬆脫 |
| 濕度一直很低，但水泵不動 | 1. 還在計時：狀態是 `IDLE_WAIT_WATER` 時要等 1 分鐘<br>2. 低水位：LED 最下排右側在閃，請加水<br>3. 澆滿 25 輪後暫停中：等 30 分鐘或重新開機 |
| 濕度很高，但風扇不轉 | 還在計時（`IDLE_WAIT_FAN`），或曾輸入 `F=0`（Serial 的 `manual` 欄會顯示 `F0`，輸入 `F=A` 恢復） |
| Serial Monitor 出現亂碼 | 鮑率要選 115200 |
| 上傳失敗、找不到連接埠 | 關閉 Serial Monitor 與 `log_serial.py`（它們會佔用序列埠），重新插拔 USB |
| Wi-Fi 一直連不上 | 確認 `secrets.h` 的名稱密碼正確、網路是 2.4 GHz；斷線時每 30 秒會自動重試 |
| ThingSpeak 出現 `rejected` | Key 錯誤，或兩塊板子同時上傳超過頻率限制 |
| Arduino IDE 沒看到新增的檔案分頁 | 關閉 IDE 後重新開啟 `SmartPlanter.ino` |

---

## 資料夾結構

```
smart-plant/
├── README.md                  使用說明（本文件）
├── firmware/SmartPlanter/     Arduino 程式，用 Arduino IDE 開啟 SmartPlanter.ino
│   ├── SmartPlanter.ino       主程式：主迴圈、Serial 輸出與指令
│   ├── config.h               所有腳位、校正值與控制參數
│   ├── interfaces.h           各模組對外提供的函式
│   ├── soil_sensor.cpp        土壤濕度量測與平穩判斷
│   ├── control.cpp            控制狀態機與自適應澆水
│   ├── actuators.cpp          水泵、風扇、蜂鳴器與手動控制
│   ├── safety.cpp             水位偵測與低水位保護
│   ├── display.cpp            LED 點陣顯示
│   ├── wifi_service.*         Wi-Fi 連線
│   ├── mail_service.*         Email 通知
│   ├── thingspeak_service.*   ThingSpeak 上傳
│   ├── secrets.example.h      帳密範本（複製成 secrets.h 後填入）
│   ├── README.md              程式模組的技術說明
│   └── tools/                 log_serial.py 與實驗一的原始數據
├── docs/main-flow.md          主迴圈流程圖與狀態機設計
└── data/                      實驗數據與分析（實驗二在 data/exp2/）
```

---

## 分工

| 成員 | 負責 |
|---|---|
| 建瑄 | 主程式、系統整合 |
| 承儒 | Wi-Fi、Email 通知 |
| 淯瑋 | 土壤感測、校正、ThingSpeak |
| 明杰 | 控制狀態機 |
| 玟君 | 水泵、風扇、致動器 |
| 娟華 | 水位偵測、蜂鳴器、安全保護 |

// config.h — 系統參數設定
//
// 所有腳位、校正值與控制參數集中在這個檔案。
// 調整系統行為時只需要修改這裡，再重新編譯上傳即可。
#pragma once
#include <Arduino.h>

// ============================================================
// 功能開關
// ============================================================
#define SIMULATE_SENSORS 0   // 1：以 Serial 指令輸入假的感測值，不接感測器也能測試流程
#define DEBUG_PRINT      1   // 1：每次量測後在 Serial 輸出系統狀態
#define CSV_LOG          1   // 1：狀態以 CSV 格式輸出，供 tools/log_serial.py 記錄；0：一般文字格式

// ============================================================
// 澆水模式
//   Adaptive：自適應澆水，依「目標濕度與目前濕度的差距」計算每輪澆水時間（預設）
//   Fixed   ：固定澆水，每輪都澆 FIXED_WATER_MS（對照實驗用）
// 兩種模式的判斷流程相同：濕度持續低於 MOISTURE_DRY 滿 PUMP_ON_DELAY_MS 才澆一輪，
// 每輪澆完等待滲透 SOAK_WAIT_MS 後再判斷，仍持續低於門檻就再澆一輪；差別只在每輪澆多久。
// ============================================================
enum class WateringMode { Adaptive, Fixed };
constexpr WateringMode WATERING_MODE = WateringMode::Adaptive;

constexpr unsigned long FIXED_WATER_MS = 3000UL;   // 固定澆水模式每輪的澆水時間

// ============================================================
// 補水門檻與自適應澆水參數
// 只用一個數字：濕度低於 MOISTURE_DRY 就補水，補水目標也是 MOISTURE_DRY。
// 「持續低於門檻滿 PUMP_ON_DELAY_MS 才澆」與「澆完等 SOAK_WAIT_MS」可避免在門檻附近反覆啟動。
// ============================================================
constexpr int MOISTURE_DRY    = 50;             // 開始補水的門檻，也是補水目標 (%)
constexpr int TARGET_MOISTURE = MOISTURE_DRY;   // 目標與門檻相同，不另外設定

// 每輪澆水時間（自適應）= MIN +（MAX − MIN）×（目標 − 目前濕度）÷ 目標
// 越乾澆越久，濕度 0% 時澆滿 MAX。
constexpr unsigned long ADAPTIVE_MIN_WATER_MS = 1000UL;
constexpr unsigned long ADAPTIVE_MAX_WATER_MS = 5000UL;

// 持續確認時間：濕度要「持續」低於 MOISTURE_DRY 這麼久才澆水（中途回到門檻以上就重新計時）
constexpr unsigned long PUMP_ON_DELAY_MS = 60000UL;   // 1 分鐘

// 澆水後等待水分滲透到感測器的時間，與持續確認時間相同
constexpr unsigned long SOAK_WAIT_MS = PUMP_ON_DELAY_MS;

// 安全上限：連續澆滿 MAX_WATERING_ROUNDS 輪仍未達目標（例如感測器沒有插在土裡），
// 就暫停自動澆水 WATERING_RETRY_MS 後再嘗試，避免一直抽水。
constexpr uint8_t       MAX_WATERING_ROUNDS = 25;
constexpr unsigned long WATERING_RETRY_MS   = 1800000UL;   // 30 分鐘

// ============================================================
// 過濕與風扇
// 濕度持續高於 MOISTURE_WET 滿 FAN_ON_DELAY_MS 才開風扇，降到 MOISTURE_WET（含）以下就關閉。
// 開啟前的持續確認可避免濕度在門檻附近跳動時風扇反覆開關。
// ============================================================
constexpr int           MOISTURE_WET    = 75;        // (%)；通知模組也用這個值判斷「過濕」
constexpr unsigned long FAN_ON_DELAY_MS = 60000UL;   // 1 分鐘

// ============================================================
// 腳位
// ============================================================
constexpr uint8_t PIN_SOIL_SENSOR = A0;   // 土壤濕度感測器類比輸出
constexpr uint8_t PIN_WATER_LEVEL = 2;    // 紅外線水位感測器
constexpr uint8_t PIN_BUZZER      = 8;    // 有源蜂鳴器
constexpr uint8_t PIN_PUMP        = 7;    // 水泵控制（LR7843 MOSFET 模組）
constexpr uint8_t PIN_FAN_INA     = 10;   // 風扇馬達驅動模組 INA
constexpr uint8_t PIN_FAN_INB     = 9;    // 風扇馬達驅動模組 INB

constexpr bool WATER_LEVEL_ACTIVE_LOW = true;    // 光束被遮斷（低水位）時讀到 LOW
constexpr bool BUZZER_ACTIVE_LOW      = true;    // 蜂鳴器模組為低電位觸發
constexpr bool PUMP_ACTIVE_LOW        = false;   // LR7843 為高電位觸發；改用低電位觸發繼電器時設 true

// ============================================================
// 土壤感測器
// ============================================================
constexpr uint8_t SOIL_ADC_BITS    = 10;                          // 類比讀值範圍 0–1023
constexpr long    SOIL_ADC_MAX     = (1L << SOIL_ADC_BITS) - 1;
constexpr uint8_t SOIL_RAW_SAMPLES = 8;                           // 每次量測連續讀取並平均的次數
constexpr int     SOIL_RAW_DRY     = 487;                         // 乾燥端點的原始讀值（0%）
constexpr int     SOIL_RAW_WET     = 300;                         // 濕潤端點的原始讀值（100%）
// 註：data/experiment_data.md 的實驗一、二是用舊校正值 450 / 250 換算的

constexpr unsigned long SAMPLE_INTERVAL_MS = 1000UL;   // 每 1 秒量測一次

// 連續確認：soilRecentAllBelow() 檢查最近 CONFIRM_SAMPLES 次讀值是否「每一次」都低於門檻。
// 目前控制邏輯改用 PUMP_ON_DELAY_MS 計時，這個函式保留供實驗分析使用。
constexpr uint8_t CONFIRM_SAMPLES = 10;                // 即最近 10 秒

// 讀值是否平穩：最近 STABLE_WINDOW 次量測的最高與最低值相差不超過 STABLE_MAX_RANGE
constexpr uint8_t STABLE_WINDOW    = 20;               // 即最近 20 秒
constexpr int     STABLE_MAX_RANGE = 5;                // (%)；需大於感測器本身的雜訊幅度

// ============================================================
// 水位安全
// ============================================================
constexpr unsigned long LOW_CONFIRM_MS     = 1000UL;   // 光束持續被遮斷多久才判定低水位
constexpr unsigned long RECOVER_CONFIRM_MS = 5000UL;   // 光束持續恢復多久才解除低水位
constexpr unsigned long BEEP_HALF_MS       = 500UL;    // 低水位時蜂鳴器響、停各多久

// ============================================================
// Serial 與模擬模式
// ============================================================
constexpr unsigned long SERIAL_BAUD               = 115200UL;
constexpr unsigned long SERIAL_STARTUP_WAIT_MS    = 2000UL;   // 開機時最多等待電腦連線的時間
constexpr unsigned int  SERIAL_COMMAND_MAX_LENGTH = 40;
constexpr int           SIM_INITIAL_MOISTURE      = 50;
constexpr unsigned long MANUAL_PUMP_MAX_MS        = 10000UL;   // 手動開水泵最多幾毫秒，時間到自動關閉
constexpr bool          SIM_INITIAL_LOW_WATER     = false;

// ============================================================
// 網路與 Email 通知
// Wi-Fi 帳密與 Gmail 應用程式密碼寫在 secrets.h（不上傳、不繳交）。
// ============================================================
constexpr const char*   DEFAULT_SMTP_HOST              = "smtp.gmail.com";
constexpr uint16_t      DEFAULT_SMTP_PORT              = 465;
constexpr unsigned long WIFI_RETRY_MS                  = 30000UL;   // Wi-Fi 斷線時的重連間隔
constexpr unsigned long SMTP_RETRY_MS                  = 60000UL;   // 寄信失敗時的重試間隔
constexpr unsigned long SMTP_RESPONSE_MS               = 8000UL;    // 等待郵件伺服器回應的逾時
constexpr int           SMTP_RESPONSE_BYTES_PER_UPDATE = 128;
constexpr unsigned int  SMTP_RESPONSE_MAX_LINE_LENGTH  = 512;

// ThingSpeak：全組共用 channel 的 Write API Key（免費帳號，經組員同意公開在 repo）。
// 想上傳到自己的 channel 時，在 secrets.h 定義 THINGSPEAK_WRITE_API_KEY 即可覆蓋；設成 "" 則不上傳。
// 注意：同時有兩塊板子上傳到同一個 channel 時，數據會混在一起，也可能超過每 15 秒一筆的限制。
constexpr const char*   DEFAULT_THINGSPEAK_WRITE_API_KEY = "7LYB82ENGBZ6DH5Q";

// ============================================================
// 編譯時檢查參數是否合理
// ============================================================
static_assert(SOIL_RAW_DRY > SOIL_RAW_WET, "SOIL_RAW_DRY must be greater than SOIL_RAW_WET");
static_assert(SOIL_RAW_SAMPLES > 0, "SOIL_RAW_SAMPLES must be positive");
static_assert(CONFIRM_SAMPLES > 0 && CONFIRM_SAMPLES <= STABLE_WINDOW,
              "CONFIRM_SAMPLES must be between 1 and STABLE_WINDOW");
static_assert(ADAPTIVE_MIN_WATER_MS <= ADAPTIVE_MAX_WATER_MS, "Invalid adaptive watering range");
static_assert(FIXED_WATER_MS > 0, "FIXED_WATER_MS must be positive");
static_assert(0 < MOISTURE_DRY && MOISTURE_DRY <= TARGET_MOISTURE && TARGET_MOISTURE < MOISTURE_WET,
              "Thresholds must satisfy 0 < MOISTURE_DRY <= TARGET_MOISTURE < MOISTURE_WET");

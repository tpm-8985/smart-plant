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
// 兩種模式的判斷流程相同：連續 CONFIRM_SAMPLES 次讀值都低於 MOISTURE_DRY 時開始補水，
// 每輪澆完等待滲透後再判斷，仍連續低於 TARGET_MOISTURE 就再澆一輪，
// 直到不再連續低於目標為止；差別只在每輪澆多久。
// ============================================================
enum class WateringMode { Adaptive, Fixed };
constexpr WateringMode WATERING_MODE = WateringMode::Adaptive;

constexpr unsigned long FIXED_WATER_MS = 3000UL;   // 固定澆水模式每輪的澆水時間

// ============================================================
// 補水門檻與自適應澆水參數
// 使用兩個門檻形成遲滯：濕度降到 MOISTURE_DRY 以下才開始補水，一次補到 TARGET_MOISTURE。
// 兩者之間的緩衝可減少水泵開關次數，也避免讀值雜訊使系統在門檻附近反覆啟動。
// ============================================================
constexpr int MOISTURE_DRY    = 30;                // 開始補水的門檻 (%)
constexpr int TARGET_MOISTURE = 55;                // 補水的目標濕度 (%)

// 每輪澆水時間 = ADAPTIVE_BASE_MS + ADAPTIVE_RANGE_MS ×（目標濕度 − 目前濕度）÷ 目標濕度
// 濕度越低澆越久：濕度 0% 時為 1 + 4 = 5 秒，接近目標時趨近 1 秒。
constexpr unsigned long ADAPTIVE_BASE_MS  = 1000UL;   // 基本澆水時間
constexpr unsigned long ADAPTIVE_RANGE_MS = 4000UL;   // 依缺水程度增加的最大時間

// 澆水後等待水分滲透到感測器：至少等 SOAK_MIN_WAIT_MS，讀值平穩後結束；
// 讀值一直不平穩時，最多等 SOAK_MAX_WAIT_MS。實測水分約需 1 分鐘才會到達感測器。
constexpr unsigned long SOAK_MIN_WAIT_MS = 60000UL;
constexpr unsigned long SOAK_MAX_WAIT_MS = 90000UL;

// 安全上限：連續澆滿 MAX_WATERING_ROUNDS 輪仍未達目標（例如感測器沒有插在土裡），
// 就暫停自動澆水 WATERING_RETRY_MS 後再嘗試，避免一直抽水。
constexpr uint8_t       MAX_WATERING_ROUNDS = 25;
constexpr unsigned long WATERING_RETRY_MS   = 1800000UL;   // 30 分鐘

// ============================================================
// 過濕與風扇
// 用最近 FAN_AVERAGE_SAMPLES 次讀值的平均判斷（每秒量一次，即最近 1 分鐘），避免單筆讀值跳動造成誤判。
// 平均濕度達到 MOISTURE_WET 以上、且讀值平穩時開啟風扇，降到 MOISTURE_WET − DRYING_HYSTERESIS 以下才關閉。
// 開、關使用不同門檻：實驗二的舊版程式開、關都在約 80%，讀值在門檻附近跳動，
// 風扇第一次自動停止後的 8 小時內反覆開關約 185 次。
// ============================================================
constexpr int     MOISTURE_WET        = 80;   // 開風扇的門檻 (%)
constexpr int     DRYING_HYSTERESIS   = 5;    // 降到 80 − 5 = 75% 以下關風扇 (%)
constexpr uint8_t FAN_AVERAGE_SAMPLES = 60;   // 即最近 60 秒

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
constexpr int     SOIL_RAW_DRY     = 450;                         // 乾燥端點的原始讀值（0%）
constexpr int     SOIL_RAW_WET     = 280;                         // 濕潤端點的原始讀值（100%）

constexpr unsigned long SAMPLE_INTERVAL_MS = 1000UL;   // 每 1 秒量測一次

// 連續確認：最近 CONFIRM_SAMPLES 次讀值「每一次」都低於目標才判定需要澆水。
// 讀值偶爾會突然跳高，用逐筆確認而不取平均，跳高的讀值不會被平均進去而影響判斷；
// 只要其中有一次不低於目標，就不澆水。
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

// ============================================================
// 編譯時檢查參數是否合理
// ============================================================
static_assert(SOIL_RAW_DRY > SOIL_RAW_WET, "SOIL_RAW_DRY must be greater than SOIL_RAW_WET");
static_assert(SOIL_RAW_SAMPLES > 0, "SOIL_RAW_SAMPLES must be positive");
static_assert(CONFIRM_SAMPLES > 0 && CONFIRM_SAMPLES <= STABLE_WINDOW,
              "CONFIRM_SAMPLES must be between 1 and STABLE_WINDOW");
static_assert(FIXED_WATER_MS > 0, "FIXED_WATER_MS must be positive");
static_assert(SOAK_MIN_WAIT_MS <= SOAK_MAX_WAIT_MS, "SOAK_MIN_WAIT_MS must not exceed SOAK_MAX_WAIT_MS");
static_assert(0 < MOISTURE_DRY && MOISTURE_DRY < TARGET_MOISTURE && TARGET_MOISTURE < MOISTURE_WET,
              "Thresholds must satisfy 0 < MOISTURE_DRY < TARGET_MOISTURE < MOISTURE_WET");
static_assert(FAN_AVERAGE_SAMPLES > 0, "FAN_AVERAGE_SAMPLES must be positive");
static_assert(DRYING_HYSTERESIS > 0 && MOISTURE_WET - DRYING_HYSTERESIS > TARGET_MOISTURE,
              "Fan off threshold must be above TARGET_MOISTURE");

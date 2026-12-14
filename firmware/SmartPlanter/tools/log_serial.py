"""log_serial.py — 將 Arduino 每秒輸出的 CSV 紀錄存成檔案

使用前請先關閉 Arduino IDE 的 Serial Monitor（否則序列埠會被佔用）：
    pip install pyserial
    python log_serial.py COM3 run1.csv                 # Windows
    python log_serial.py /dev/cu.usbmodem1101 run1.csv  # macOS

序列埠名稱可在 Arduino IDE 的「工具 → 連接埠」查看，按 Ctrl+C 結束紀錄。
開啟序列埠時 Arduino 會重新開機，紀錄從開機開始。

輸出檔案：
    run1.csv         每秒一列：電腦時間、開機後秒數、原始值、濕度、
                     是否平穩、狀態、水泵、風扇、低水位、Wi-Fi、手動設定
    run1_events.txt  其他訊息（每輪澆水時間、Wi-Fi、寄信等），附電腦時間
"""
import argparse
import csv
from datetime import datetime

HEADER = "time_s,raw,moisture,stable,state,pump,fan,low_water,wifi,manual"
N_COLS = len(HEADER.split(","))


def is_data_row(line: str) -> bool:
    parts = line.split(",")
    if len(parts) != N_COLS:
        return False
    try:
        float(parts[0])
        return True
    except ValueError:
        return False


def main() -> None:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("port", help="序列埠，例如 COM3")
    parser.add_argument("out_path", help="輸出的 CSV 檔名")
    parser.add_argument("--baud", type=int, default=115200, help="鮑率，預設 115200")
    args = parser.parse_args()
    events_path = args.out_path.rsplit(".", 1)[0] + "_events.txt"

    import serial

    with serial.Serial(args.port, args.baud, timeout=2) as ser, \
         open(args.out_path, "w", newline="", encoding="utf-8") as f_csv, \
         open(events_path, "w", encoding="utf-8") as f_evt:
        print(f"Logging {args.port} -> {args.out_path}  (Ctrl+C to stop)")
        writer = csv.writer(f_csv)
        writer.writerow(["pc_time"] + HEADER.split(","))
        rows = 0
        try:
            while True:
                raw = ser.readline()
                if not raw:
                    continue
                line = raw.decode("utf-8", errors="replace").strip()
                if not line or line == HEADER:
                    continue
                now = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
                if is_data_row(line):
                    writer.writerow([now] + line.split(","))
                    f_csv.flush()   # 每列立即寫入，中途中斷也不會遺失
                    rows += 1
                    t, raw_v, moist, stable, state, pump, fan, low, wifi, manual = line.split(",")
                    print(f"[{rows}] {t}s | raw {raw_v} | moisture {moist}% | "
                          f"{'stable' if stable == '1' else 'changing'} | {state} | "
                          f"pump {'ON' if pump == '1' else 'off'} | "
                          f"fan {'ON' if fan == '1' else 'off'} | "
                          f"low water {'YES' if low == '1' else 'no'} | "
                          f"wifi {'ON' if wifi == '1' else 'OFF'} | manual {manual}")
                else:
                    f_evt.write(f"{now}  {line}\n")
                    f_evt.flush()
                    print(f"  >> {line}")
        except KeyboardInterrupt:
            pass
    print(f"\nSaved {rows} rows to {args.out_path}; events in {events_path}")


if __name__ == "__main__":
    main()

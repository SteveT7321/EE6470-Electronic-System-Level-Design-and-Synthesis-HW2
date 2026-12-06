# 2023 EE6470 HW2 — Median and Mean Filter with TLM 2.0

| 目錄 | 內容 |
|---|---|
| `mmfilter_tlm` | Testbench（initiator）透過 TLM socket 直接連 filter（target），每筆交易後立刻 `wait(delay)` |
| `mmfilter_qk` | 同上，但 initiator 加 **quantum keeper**（temporal decoupling），延遲先累積、超過 global quantum 才同步 |
| `mmfilter_tlm_bus` | Testbench → **SimpleBus** → filter，filter 位於位址 `0x90000000`，並統計 filter 收到的讀寫次數 |

三個目錄的 `Filter`、`Initiator`、`Testbench`、`main.cpp` 是同一份程式，差別只在 `CMakeLists.txt` 的編譯旗標：`QUANTUM_KEEPER`、`USE_BUS`。

## 結果圖

三個版本（`mmfilter_tlm`、`mmfilter_qk`、`mmfilter_tlm_bus`）的輸出完全相同，都與 `reference/mm_reference.py` 逐位元一致（2026-12-06 在 Ubuntu 20.04 重跑）。左：輸入（有椒鹽雜訊）；右：輸出；下排是紅框放大。白點被 median 去掉，mean 讓畫面稍微平滑；邊緣一圈略暗是因為影像外補 0（題目定義，參考模型也一樣）。

![house](images/house.png)
![cameraman](images/cameraman.png)

## 演算法

與 HW1 相同：每個通道先做 3×3 median，再對 3×3 個 median 做加權平均（mask `[[1,1,1],[1,2,1],[1,1,1]]`／10），影像外補 0。一個輸出像素依賴 5×5 輸入視窗。Filter 內部沿用 HW1 的 data buffer：每列第一個像素收 25 個像素，其餘只收新的一行 5 個像素。

## 2023 年版本的問題與修正

| # | 問題 | 會讓結果算錯？ | 狀態 |
|---|---|---|---|
| 1 | Mean filter 沒有作用（從 HW1 沿用） | **會**：三個版本的輸出都只有 median | 已修正 |
| 2 | Bus 版基底位址宣告成 `int` | 在 Linux 上不會；換到 Windows 會位址解碼失敗 | 已修正 |
| 3 | 三個版本的程式碼各自分岔 | 不會，只是難維護 | 已整理 |

HW2 本身要練習的部分，也就是 TLM socket、quantum keeper、SimpleBus 的連接，在 2023 年就是能動的：三個版本在 Ubuntu 上都正常跑完，quantum keeper 版的 simulated time（13,906,724 ns）也跟沒有 quantum keeper 的版本（13,927,424 ns）不同，代表它有作用。真正讓結果算錯的只有第 1 點的濾波演算法。下面的「實測」都是把 2023 年的程式碼（commit `ab78c3b`）在 Ubuntu 20.04 上實際編譯執行得到的。

### 1. Mean filter 沒有作用（bug）

與 HW1 相同：只算出一個 median，再乘 9 個權重除以 10，結果永遠等於 median 本身，詳見 HW1 README。

實測：三個版本處理 house_noise.bmp 的輸出，都與純 3×3 median **完全相同**；與正確結果相比，48.4% 的 RGB 值不同，最大差 82。

HW1 data buffer 版還有一個 `k++` 索引錯誤，HW2 的 filter 也用了 data buffer，但這裡已經寫成 `flattened_r[k] = …; … k = k + 1;`，**沒有那個 bug**，所以 median 是對的。

修正：改用 5×5 視窗、對 9 個 median 取加權平均，與 HW1 相同。

### 2. Bus 版的基底位址宣告成 `int`（只在 Windows 出錯）

```cpp
const int SOBEL_MM_BASE = 0x90000000;   // 超過 int 上限，實際值是 -1879048192
```

這個負數在兩個地方被轉成較寬的型別：

- 匯流排設定位址範圍時，轉成 `Addr`（64 位元）：符號延伸成 `0xFFFFFFFF90000000`。
- Testbench 送交易時，轉成 `unsigned long`：
  - 64 位元 Linux 的 `unsigned long` 是 64 位元，同樣得到 `0xFFFFFFFF90000000`，跟匯流排一致。實測 2023 年的 bus 版在 Ubuntu 上正常跑完。
  - Windows 的 `unsigned long` 只有 32 位元，得到 `0x90000000`，跟匯流排的範圍對不上，位址解碼失敗。

修正：memory map 一律用 `Addr`（64 位元無號）定義。名稱也從課程範例沿用的 `SOBEL_*` 改成 `MM_FILTER_*`。

### 3. 三個版本的程式碼各自分岔（整理）

舊版 `mmfilter_tlm` 和 `mmfilter_qk` 的 filter、testbench、main 完全相同，`mmfilter_tlm_bus` 則是另一份分開修改的版本。修正後三個目錄的這些檔案內容完全一樣，差別只在 `CMakeLists.txt` 的編譯旗標 `QUANTUM_KEEPER`、`USE_BUS`，修一個 bug 不用改三個地方。

## Filter 暫存器

| Offset | 方向 | 內容 |
|---|---|---|
| `0x0` `MM_FILTER_R_ADDR` | write | 一個像素 `{R, G, B, flag}`；flag = 1 表示新的 5×5 視窗開始（接著共 25 個像素），flag = 0 表示新的一行（共 5 個像素） |
| `0x4` `MM_FILTER_RESULT_ADDR` | read | 一個結果像素 `{R, G, B, 0}` |
| `0x8` `MM_FILTER_CHECK_ADDR` | read | 目前可讀的結果數 |

Testbench 送完一個視窗後輪詢 `CHECK`，有結果才讀 `RESULT`。在 quantum keeper 版本中，輪詢到「尚未完成」時會呼叫 `sync()`，讓 filter 追上時間。Filter 每次暫存器存取加 1 個 cycle 的延遲，每次運算等 10 個 cycle。

## 執行

```
$ cd mmfilter_tlm           # 或 mmfilter_qk、mmfilter_tlm_bus
$ mkdir build && cd build
$ cmake .. && make
$ make run                  # house_noise_out.bmp、cameraman_noise_out.bmp
$ make check                # 和 ../golden 比對
$ ./mmfilter ../house_noise.bmp out.bmp 1000   # (qk/bus) 第三個參數 = global quantum (ns)，預設 100000
```

## 驗證

三個版本、兩張圖（512×512）的輸出都與 `reference/mm_reference.py` 的參考結果逐位元相同。Windows 10（SystemC 2.3.4、MinGW GCC）和 Ubuntu 20.04（SystemC 2.3.3、GCC 9）上都實跑過。

## 結果

時脈週期 1 ns，house_noise.bmp，global quantum 100 µs。實跑環境：SystemC 2.3.4、Windows 10、MinGW-w64 GCC 16，`-O2`。Wall-clock 是 3 次中的代表值，不同機器會不同。

| 版本 | Simulated time | Wall-clock | Filter 讀交易 | Filter 寫交易 |
|---|---|---|---|---|
| `mmfilter_tlm` | 4,466,688 ns | ≈ 1.12 s | 1,835,008 | 1,320,960 |
| `mmfilter_qk` | 2,892,900 ns | ≈ 0.29 s | 1,048,114 | 1,320,960 |
| `mmfilter_tlm_bus`（含 quantum keeper） | 6,584,316 ns | ≈ 0.25 s | 786,431 | 1,320,960 |

寫交易數 = 512 × (25 + 511 × 5) = 1,320,960，三個版本相同。讀交易數 = 每個像素 1 次讀結果加上數次輪詢，輪詢次數隨時序模型而變。

### Global quantum 掃描（`mmfilter_qk`）

| Quantum | Simulated time | Wall-clock | Filter 讀交易 |
|---|---|---|---|
| 10 ns | 3,287,036 ns | ≈ 0.38 s | 1,245,182 |
| 100 ns | 2,924,080 ns | ≈ 0.30 s | 1,063,704 |
| 1 µs | 2,897,588 ns | ≈ 0.30 s | 1,050,458 |
| 10 µs | 2,893,666 ns | ≈ 0.30 s | 1,048,497 |
| 100 µs | 2,892,900 ns | ≈ 0.29 s | 1,048,114 |
| 1 ms | 2,892,802 ns | ≈ 0.30 s | 1,048,065 |

## 分析

- **Quantum keeper 讓模擬快約 3.8 倍**（1.12 s → 0.29 s）：沒有 temporal decoupling 時，每筆交易都要 `wait()` 一次，造成一次 context switch；加了以後 initiator 可以先往前跑，直到 quantum 用完或必須等待 filter 才同步。
- **代價是時序精確度**：initiator 先跑、filter 晚一點才追上，兩者交錯的方式改變了，所以 simulated time（4.47 ms → 2.89 ms）和輪詢次數都不同。Quantum 越大越偏離原本的時序；在這個設計中，quantum 超過約 1 µs 後速度就不再提升，因為大部分同步都是輪詢「尚未完成」時主動 `sync()`，而不是 quantum 用完。
- **Bus 版本**：SimpleBus 對每筆 4-byte 交易加 2 個 cycle 的 interconnect 延遲，所以 simulated time 最長；但模擬速度仍受惠於 quantum keeper。讀寫次數由 filter 的 `counter_read`、`counter_write` 統計。

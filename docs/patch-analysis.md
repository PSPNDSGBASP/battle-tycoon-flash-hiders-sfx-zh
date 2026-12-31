# 技術分析 / Technical analysis

本文件記錄三個中文補丁的內部結構分析結果（**不需要** base ROM 即可得出）。

> 📌 **可信度標示**：`✅ 已驗證` = 可由補丁本身重覆驗證；`⚠️ 推測` = 合理但未經實機／原始 ROM 確認。
> 2026-12-31 修訂：更正咗兩處早期過度詮釋（`0xFFDC` 同指標表基準）。

## 1. 容器

三個補丁皆為標準 IPS 格式：

| 版本 | 檔案大小 | Records | RLE records | 覆寫 bytes | MD5 |
|---|---|---|---|---|---|
| ZH-TW v1.7 | 207,955 | 12 | 0 | 207,887 | `b7e45b796d2800284eaac3971d769ebd` |
| ZH-CN v1.0 | 204,778 | 12 | 0 | 204,710 | `430edcec5690d1d41c3bb033af84bb92` |
| ZH-HK v1.0 | 196,631 | 12 | 0 | 196,563 | `981585e522930c43ff863362876e2cd2` |

三者的 **offset 集合完全相同**，只有內容不同 → 同一個 base ROM、同一套字型引擎。

## 2. Record 佈局（三版本共用）

| Offset | 長度 | 說明 | 可信度 |
|---|---|---|---|
| `0x00000E4C` | 9 | 程式碼／指標修正（三版本 bytes 相同：`00 00 f0 85 44 bf 02 00 f0`） | ✅ |
| `0x00001039` | 13 | 程式碼／指標修正（三版本 bytes 相同：`22 00 10 f0 ea ea ea 85 44 bf 02 00 f0`） | ✅ |
| `0x0000D007` | 1 | 單 byte 修正 `0xB8`（三版本相同） | ✅ |
| `0x0000D03C` | 1 | 單 byte 修正 `0xF8`（三版本相同） | ✅ |
| `0x0000FFDC` | 4 | **SNES header checksum + 互補值**（`0xFFDC`=complement, `0xFFDE`=checksum） | ✅ |
| `0x00300004` | 731 | 182 個 LE32 遞增值（+3 trailing bytes） | ✅（見 §3） |
| `0x00301000` | 91 | 小型索引／字元資料 | ✅ |
| `0x00302000` | 51–55 KB | 資料塊 A，6-byte header `46 00 40 00 00 00` | ✅ |
| `0x00310000` | 60–65 KB | 資料塊 B，header `46 00 20 00 00 00` | ✅ |
| `0x00320000` | 61–63 KB | 資料塊 C，header `46 00 60 00 00 00` | ✅ |
| `0x00330000` | 18–28 KB | 資料塊 D，header `46 00 40 00 00 00` | ✅ |
| `0x003FFFFF` | 1 | 結尾標記位元組 | ✅ |

### 2.1 `0xFFDC` = SNES header checksum ✅ 已驗證

SNES 內部 header 位於 `0xFFC0–0xFFFF`，其中：

- `0xFFDC–0xFFDD` = checksum **complement**
- `0xFFDE–0xFFFF` = **checksum**
- 兩者關係：`complement ^ 0xFFFF == checksum`

三個補丁寫入的 4 bytes 完全符合此關係：

| 版本 | complement | checksum | 關係成立 |
|---|---|---|---|
| ZH-TW v1.7 | `0xEE23` | `0x11DC` | ✅ |
| ZH-CN v1.0 | `0x2C13` | `0xD3EC` | ✅ |
| ZH-HK v1.0 | `0x1E56` | `0xE1A9` | ✅ |

**推論（實務價值極高）**：補丁內建嘅 checksum 係翻譯者針對其最終 ROM 影像計算出嚟，
所以可以用嚟**驗證 base ROM 是否正確、padding 是否正確**——因為 checksum 覆蓋整個檔案，
任何 base ROM 差異或 padding byte 差異都會令 checksum 對唔上。
`BattleTycoonZH.exe` 內建此驗證（詳見 §5）。

### 2.2 文字編碼 ✅ 已驗證（否定 Big5 / GBK）

以 Big5 / GBK 解碼四塊資料塊嘅 payload，得到嘅全部係無意義字串
（例：「颶杧」「鮶擬」「坢湐」「鍿」）。

→ 文字**不是**以 Big5 / GBK 編碼存放，而是以**自訂 glyph index** 指向新增嘅點陣字型資料。
要抽出可讀文字，需要建立 glyph index → 字元嘅反向對照表（RE 工具鏈工作）。

## 3. `0x300004` 指標表 ✅ raw data 已驗證 / ⚠️ 語意未確認

- 731 bytes = **182 個 LE32 值** + 3 trailing bytes。
- 值域 `0x293A` – `0x2824D7`，**嚴格遞增**、182 個值互不重複。
- 三個版本此表 **bytes 完全相同**。

⚠️ **語意未確認**：值既非「相對 `0x300000`」（相加後會超出 4 MiB 檔案範圍），
亦非明顯指向新資料塊。合理猜測係遊戲自身嘅某種索引／字典表
（字元碼 → 字型槽位，或 文字 → 原版碼位），但需要 base ROM 或執行期觀察先能定論。
本文件不再聲稱其為「字串索引表」。

## 4. 目標 ROM 大小 ✅ 已驗證

補丁最大寫入位置 = `0x3FFFFF` → 目標檔案必須 **≥ 4,194,304 bytes（4 MiB）**。

已知關於 base ROM：
- 實體卡帶：**HiROM**。
- 英文版同人翻譯所用 dump：**3,145,728 bytes（3 MiB）**，SHA-1 `1959552f9f18335d9e1afb2c98763511fffd1be8`
  （來源：<https://github.com/mtlgames/battle-tycoon-flash-hiders-sfx-en>）。

⚠️ 因此有兩種可能，翻譯者用邊種**尚未確認**：
1. base dump 本身係 4 MiB（32 Mbit 晶片 / 已 padding），補丁直接寫入既有空間；
2. base dump 係 3 MiB，套用補丁會把檔案擴充到 4 MiB。

`BattleTycoonZH.exe` 會自動處理：先試原檔、再試以 `0x00` / `0xFF` 補到 4 MiB，
並用 §2.1 嘅 header checksum 判定邊個組合正確。若 checksum 對唔上，
工具會提示「原版 ROM 可能係唔同版本」，但照樣輸出可玩嘅 ROM。

## 5. 內建驗證器 `BattleTycoonZH.exe`

`src/patcher.c` 內建三種 checksum 慣例（`excl4` / `excl2` / HiROM mapped ×2），
逐一與補丁自帶 checksum 比對；命中即代表 base ROM + padding 完全正確。

## 6. 三版本差異統計 ✅ 已驗證

| 比對 | 共用 bytes | 相異 bytes | 只在一方出現 |
|---|---|---|---|
| TW v1.7 vs CN v1.0 | 202,433 | 192,645 | TW 5,454 / CN 2,277 |
| TW v1.7 vs HK v1.0 | 193,313 | 186,135 | TW 14,574 / HK 3,250 |

差異集中在 `0x30xxxx`–`0x33xxxx`（四塊資料塊），加上 `0x0000FFDC` 的 4-byte header checksum；
低段 4 筆 code fixup 三版本相同。

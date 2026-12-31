# Battle Tycoon: Flash Hiders SFX — 中文漢化補丁 (Chinese Translation Patches)

《バトルタイクーン フラッシュハイダーズ SFX》**繁體中文 / 简体中文 / 香港中文** 漢化補丁。

> **本倉庫不含任何 ROM 影像。** 你需要自己擁有的日版原版 ROM 才能使用本補丁。
> 《Battle Tycoon: Flash Hiders SFX》© 1995 Right Stuff Corp.（ライトスタッフ）。
> 本項目為非官方同人翻譯，與版權方無任何關聯。

---

## 遊戲資訊 / Game info

| 項目 | 內容 |
|---|---|
| 正式名稱 | バトルタイクーン フラッシュハイダーズ SFX |
| 英文名 | Battle Tycoon: Flash Hiders SFX |
| 平台 | Super Famicom (SFC / 超任) |
| 類型 | 2D 對戰格鬥 |
| 開發 / 發行 | ライトスタッフ / Right Stuff |
| 發售日 | 1995-05-19 |
| 前作 | フラッシュハイダース（Flash Hiders, PC Engine SUPER CD-ROM², 1993） |

## 補丁版本 / Patch versions

| 版本 | 檔案 | 大小 | MD5 |
|---|---|---|---|
| **繁體中文 (台灣用語) v1.7** | `patches/Battle_Tycoon_SFX_ZH-TW_v1.7.ips` | 207,955 B | `b7e45b796d2800284eaac3971d769ebd` |
| **简体中文 v1.0** | `patches/Battle_Tycoon_SFX_ZH-CN_v1.0.ips` | 204,778 B | `430edcec5690d1d41c3bb033af84bb92` |
| **香港中文 v1.0** | `patches/Battle_Tycoon_SFX_ZH-HK_v1.0.ips` | 196,631 B | `981585e522930c43ff863362876e2cd2` |

完整 SHA-256 見 [`CHECKSUMS.md`](CHECKSUMS.md)。

三個版本共用**同一個 base ROM 與同一套字型引擎**，差別只在字集（字型 sheet）與對應文字資料，
以及少量指向文字資料的指標。

---

## 使用方法 / How to apply

### 1. 準備原版 ROM
需要**未修改的日版原版 ROM**（unmodified Japanese dump）。

> ⚠️ **重要**：本補丁會寫入檔案偏移 `0x300000–0x3FFFFF`，因此目標檔案必須是
> **4,194,304 bytes（4 MiB）**。常見的精簡 rip 只有 3,145,728 bytes（3 MiB），
> 直接套用會越界。請先補成 4 MiB：
>
> ```sh
> python3 tools/pad_rom.py "你的ROM.sfc" "你的ROM_4M.sfc"
> ```
>
> 填充 byte 要與你 dump 的 padding 一致（一般 `0xFF` 或 `0x00`）。
> 詳見 [`docs/patch-analysis.md`](docs/patch-analysis.md) 第 3 節（HiROM 對映說明）。

若你的 dump 本身已是 4 MiB，**不要**再做 padding。

### 2. 套用補丁（三選一）

**A. Flips**（推薦，跨平台）
```sh
flips -i "Battle_Tycoon_SFX_ZH-TW_v1.7.ips" "你的ROM.sfc"
```

**B. ROM Patcher JS**（瀏覽器內完成）
打開 <https://filepatcher.net/> → 拖入 IPS → 拖入 ROM → Download patched ROM。

**C. 本倉庫內附工具（純 Python，無需安裝任何東西）**
```sh
python3 tools/apply_ips.py patches/Battle_Tycoon_SFX_ZH-TW_v1.7.ips "你的ROM.sfc" -o "Battle_Tycoon_SFX_ZH-TW.sfc"
```

### 3. 驗證（可選但建議）
```sh
python3 tools/verify_ips.py patches/Battle_Tycoon_SFX_ZH-TW_v1.7.ips "Battle_Tycoon_SFX_ZH-TW.sfc"
```

---

## 補丁結構 / Patch internals

三個補丁皆為標準 IPS（`PATCH` … `EOF`），各 12 筆 record、0 筆 RLE：

| 偏移 | 長度 | 作用 |
|---|---|---|
| `0x00000E4C` | 9 B | 程式碼 / 指標修正（指向新資料） |
| `0x00001039` | 13 B | 程式碼 / 指標修正 |
| `0x0000D007` | 1 B | 指標修正 |
| `0x0000D03C` | 1 B | 指標修正 |
| `0x0000FFDC` | 4 B | 指向該版本文字資料區的指標（三版本此處不同） |
| `0x00300004` | 731 B | 182 個 LE32 遞增值（語意待確認，見技術分析） |
| `0x00301000` | 91 B | 字元 / 索引資料 |
| `0x00302000` | ~51–55 KB | 字型 sheet 1（6-byte header `46 00 40 00 00 00`） |
| `0x00310000` | ~60–65 KB | 字型 sheet 2 |
| `0x00320000` | ~61–63 KB | 字型 sheet 3 |
| `0x00330000` | ~18–28 KB | 字型 sheet 4 |
| `0x003FFFFF` | 1 B | 結尾標記位元組 |

文字**不是**以 Big5 / GBK 編碼存放，而是以自訂 glyph index 指向新增的字型 sheet——
這與其他同類 SNES 漢化補丁的處理方式一致。

---

## 一鍵補丁工具 / One-click patcher

**`BattleTycoonZH.exe`** — 內嵌全部三個補丁，玩家只需要原版 ROM：

1. 揀語言（繁中 / 簡中 / 香港中文）
2. 揀原版 ROM
3. 按「套用補丁並輸出 ROM」

工具會自動處理兩件麻煩事：

- **擴容**：3 MiB dump 自動補到 4 MiB（`0x00` / `0xFF` 兩種填充都會試）。
- **驗證**：每個補丁都內建翻譯者算好的 **SNES header checksum**（`0xFFDE`）。
  工具會比對 checksum —— 對得上代表你嘅 base ROM 正是翻譯所基於的那一份，
  對不上則會提示可能係另一版本。

下載：Releases → `BattleTycoonZH.exe`（64 位）或 `BattleTycoonZH32.exe`（32 位）。

命令列用法：
```sh
BattleTycoonZH.exe game.sfc out.sfc --lang=tw    # tw | cn | hk
BattleTycoonZH.exe --selftest
```

## 翻譯狀態 / Translation status

| 部分 | 狀態 |
|---|---|
| 三名角色各自的 story 劇情（共三段）與 ending | ✅ 已翻譯 |
| Advance 模式選單與訊息（File Center / Item Shop / Underground Arena / Fighters' Lodge / 各場地） | ✅ 已翻譯 |
| 角色名、道具名、狀態與選項畫面 | ✅ 已翻譯 |
| 標題 logo 與圖中文字（角色名牌、日期／時間／舞台等） | ✅ 已翻譯 |
| Staff roll | ✅ 已翻譯 |

**已知待確認項目**（需實機測試）：場地勝利後的道具取得提示、檔案登錄時顯示的角色名。

---

## 工具 / Tools

| 路徑 | 說明 |
|---|---|
| `tools/apply_ips.py` | 純 Python IPS 套用器（無外部相依） |
| `tools/verify_ips.py` | 逐 record 覆核補丁是否完整落地 |
| `tools/pad_rom.py` | 把較短的 dump 補成 4 MiB |
| `src/patcher.c` | Windows 一鍵補丁工具原始碼 |
| `scripts/gen_patch_data.py` | 由 `patches/*.ips` 生成 `src/patch_data.h` |

## 相關資源 / Related

- 英文版同人翻譯（工具鏈與 RE 筆記，值得參考）：
  <https://github.com/mtlgames/battle-tycoon-flash-hiders-sfx-en>
  <https://cdromance.com/translations/battle-tycoon-flash-hiders-sfx-english-translation>
- 遊戲資料：[ja.wikipedia — フラッシュハイダース](https://ja.wikipedia.org/wiki/%E3%83%95%E3%83%A9%E3%83%83%E3%82%B7%E3%83%A5%E3%83%8F%E3%82%A4%E3%83%80%E3%83%BC%E3%82%B9)、[en.wikipedia — Flash Hiders](https://en.wikipedia.org/wiki/Flash_Hiders)

## 授權 / Licence

補丁、工具與本倉庫內容以 MIT 授權發佈（見 [`LICENSE`](LICENSE)）。
原版遊戲及其日文文本之權利歸 Right Stuff Corp. 所有；本倉庫**不含**原版 ROM 或其任何部分。

翻譯：AshleyYan2011

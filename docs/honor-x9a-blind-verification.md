# Honor X9a 5G（RMO-NX1 / holi）LKM 與 KernelPatch 盲測驗證現況

日期：2026-12-29
狀態：**修復前盲測未通過；CRC、CI workflow 與建置流程已於同日修復，修復後靜態盲測通過。惟原廠核心 `CONFIG_MODULE_SIG_FORCE=y` 仍會拒絕未簽章模組，實機載入仍受阻。** 手邊無 Honor X9a 實機，本文以原廠韌體 `vmlinux.elf`、`IKCONFIG` 與 GitHub 實機回報進行離線／盲測比對。

## 1. 驗證對象

| 檔案 | 大小 | 來源／版本 |
| --- | --- | --- |
| `app/src/main/jni/ko/dfroot-honor-x9a-5.4.274.ko` | 9,848 bytes | `c4dbb94`（tag `v1.19c`） |
| `app/src/main/jniLibs/arm64-v8a/honor-x9a-5.4.274-qgki-kernelpatch.so` | 2,590,576 bytes | repo 現有 |
| `DirtyFrag-v1.19c.apk` 內嵌 honor dfroot LKM | 9,680 bytes | GitHub release `v1.19c` |
| `DirtyFrag-v1.19c.apk` 內 `honor-x9a-5.4.274-qgki-kernelpatch.so` | 192,544 bytes（stripped） | GitHub release `v1.19c` |

## 2. 目標裝置與原廠證據

| 項目 | 值 |
| --- | --- |
| 裝置 | Honor X9a 5G（`RMO-NX1`），SoC Qualcomm SM6375 / Snapdragon 695（`holi`） |
| 韌體 | MagicOS 7.1.0.337(C185E7R2P4)，Android 13（API 33） |
| 原廠核心 | `5.4.274-qgki-g6bced53b6b8b`（aarch64） |
| 目標 vermagic | `5.4.274-qgki-g6bced53b6b8b SMP preempt mod_unload modversions aarch64` |
| 真機 `vmlinux.elf` | 60,671,946 bytes，SHA256 `dd7f9e6faa5d8653dc3fde194ca3cd455b565a0a60d517f90c717b014dc91082`（使用者 `xDoziac` 的原廠 7.1.0.337 dump） |
| 真機 `__kcrctab` | 從 `vmlinux.elf` 解析出 **13,978** 個匯出 symbol CRC |
| 真機 `module_layout` CRC | **`0xb65e8913`** |
| 真機 IKCONFIG | 與 `lkm/devices/honor-x9a/honor-x9a-5.4.274-qgki-config` **100% 相同**，SHA256 `43e76614c7836cc820ab95c20674b7b2b9a7441e222d50e30dd47ec21046f6fc` |

真機 config 的關鍵設定：

```text
CONFIG_MODULE_SIG=y
CONFIG_MODULE_SIG_FORCE=y
CONFIG_MODULE_SIG_ALL=y
CONFIG_MODULE_SIG_KEY="honor_signing_key.pem"
CONFIG_MODVERSIONS=y
CONFIG_CFI_CLANG=y
```

且 vmlinux `.data` 中 `sig_enforce=1`（VA `0xffffffc012d85de0`）。

## 3. 驗證結果總表

| 檢查項目 | `dfroot-honor-x9a-5.4.274.ko` | `honor-x9a-5.4.274-qgki-kernelpatch.so` |
| --- | --- | --- |
| ELF 格式（ARM64 relocatable LKM） | PASS | PASS |
| vermagic 與真機一致 | PASS | PASS |
| `.config` 與真機 IKCONFIG 一致 | PASS | PASS |
| undefined symbols 都真實存在 | PASS（5 個） | PASS（64 個） |
| `__versions` symbol CRC 與真機一致 | **FAIL**（1/6 不符） | **FAIL**（18/65 不符） |
| 可抵抗 `CONFIG_MODULE_SIG_FORCE=y` | **FAIL**（無簽章） | **FAIL**（無簽章） |
| 整體判定 | **不正確、不可載入** | **不正確、不可載入** |

## 4. 修復前：`dfroot-honor-x9a-5.4.274.ko` 詳細結果

- vermagic：`5.4.274-qgki-g6bced53b6b8b SMP preempt mod_unload modversions aarch64`
- undefined symbols（皆存在於真機核心，CRC 全部相符）：
  `memset`、`printk`、`register_kprobe`、`unregister_kprobe`、`snprintf`
- `__versions` 共 6 個 entries，唯一不符：

| Symbol | ko 檔案值 | 真機 `__kcrctab` 值 | 結果 |
| --- | --- | --- | --- |
| `module_layout` | `0x38282f57` | `0xb65e8913` | **MISMATCH** |

其餘 5 個 symbol CRC 均相符。

`0x38282f57` 來自修復前的 `lkm/devices/honor-x9a/honor-x9a-5.4.274-qgki-Module.symvers`：該 symvers 是拿替代的 Motorola holi 5.4 原始碼樹 + 真機 config 以 `genksyms` 重建，共 13,283 個 symbol，但比對真機 `__kcrctab` 只有約 **29.1%** 相符（Honor 私有 vendor patch／struct 修改未包含在內）。

預期核心載入錯誤：

```text
disagrees about version of symbol module_layout
```

## 5. 修復前：`honor-x9a-5.4.274-qgki-kernelpatch.so` 詳細結果

- vermagic：`5.4.274-qgki-g6bced53b6b8b SMP preempt mod_unload modversions aarch64`
- ARM64 LKM，含 Clang CFI metadata（`__cfi_check`、38 個 `.cfi_jt`），`this_module` 896 bytes
- undefined symbols：64 個，皆存在於真機核心
- `__versions` 共 65 個 entries：**47 個相符、18 個不符**

| # | Symbol | ko 檔案值 | 真機 `__kcrctab` 值 |
| --- | --- | --- | --- |
| 1 | `module_layout` | `0x38282f57` | `0xb65e8913` |
| 2 | `commit_creds` | `0x2b5b9684` | `0xb248cdde` |
| 3 | `prepare_creds` | `0xa2823e32` | `0x7e90f513` |
| 4 | `prepare_kernel_cred` | `0x7e821ff8` | `0x857c9a50` |
| 5 | `__put_cred` | `0xa4ea2038` | `0xa37fece8` |
| 6 | `__put_task_struct` | `0xacbb2b6f` | `0x7f089057` |
| 7 | `find_task_by_vpid` | `0xddc02d07` | `0x1354eb87` |
| 8 | `mutex_lock` | `0x2ab7989d` | `0x720914af` |
| 9 | `mutex_unlock` | `0x409bcb62` | `0x3b692268` |
| 10 | `kmalloc_caches` | `0x60efff8e` | `0x397165f0` |
| 11 | `kmem_cache_alloc_trace` | `0x5658854a` | `0xea6811cb` |
| 12 | `kernel_read` | `0x23f9eea8` | `0x93dbec81` |
| 13 | `kernel_write` | `0x048f93a6` | `0x3b02756e` |
| 14 | `filp_open` | `0x79038f33` | `0x318e214a` |
| 15 | `filp_close` | `0x15b724ce` | `0xdbc2bf8d` |
| 16 | `vfs_llseek` | `0x85f387f6` | `0x774323b3` |
| 17 | `vfs_fsync` | `0xff32c6e3` | `0x46078233` |
| 18 | `iterate_dir` | `0x7e3cf56c` | `0x46f97bb7` |

這些包含許可權切換、mutex、記憶體配置、檔案與目錄存取等核心關鍵 symbol，代表此 `.so` 無法直接部署到 Honor X9a。

## 6. 修復前：v1.19c 發布 APK 的額外問題

解析 GitHub release `DirtyFrag-v1.19c.apk` 內嵌在 `libdfroot.so` 裡面的 dfroot LKM，發現：

```text
v1.19c APK 內嵌 honor dfroot.ko
大小：9,680 bytes
vermagic = 5.4.302-qgki-g6bced53b6b8b-g250657e3e4fa SMP preempt mod_unload modversions aarch64
```

與 repo tag `v1.19c`（`c4dbb94`）的 9,848 bytes、vermagic `5.4.274-qgki-g6bced53b6b8b` 不同。

實機測試者 `16monster11` 在 2026-12-28 對上游 issue（`YuKongA/ghostlock-app#650`）回報的 log 即為：

```text
patch: /vendor/lib64/libstagefrighthw.so <- dfroot.ko (9680 bytes)
Finding symbol offsets for /system/lib64/libbase.so:
INIT
Triggering hook...
CLEANUP
EXPLOIT FAILED: CHECK LOGCAT & DMESG
```

檔案大小 9,680 bytes 完全對應 release APK 內嵌版本，證實 APK 並未使用 repo 內已修正 vermagic 的 9,848 bytes LKM。

### 6.1 CI 根因（`.github/workflows/build.yml`）

1. `build-dfroot-lkm` 對非 Xiaomi sunstone 的目標一律 `git clone --depth 1 --branch android12-5.4`（HEAD），**未 checkout** matrix 定義的 `kernel_tag: "v5.4.274"`。
2. 2026-12-28 構建時 `android12-5.4` HEAD 是 `5.4.302`，而 Honor config 啟用 `CONFIG_LOCALVERSION_AUTO=y`，clone 出來的原始碼含 `.git`，vermagic 因而變成 `5.4.302-qgki-g6bced53b6b8b-g250657e3e4fa`。
3. `build-dfroot` job 透過 `actions/download-artifact` 把 CI 編出來的 `dfroot-*.ko` 覆蓋進 `app/src/main/jni/ko/`，所以 release APK 的 ko 並非 repo 內版本。
4. 此問題同時影響所有非 sunstone 的 5.4 目標（Honor X9a 與全系列 Moto G34 blobs），vermagic 都會是錯誤的 `5.4.302` 加上 `-g250657e3e4fa`。

## 7. 根本阻塞：`CONFIG_MODULE_SIG_FORCE=y`

即使修正 vermagic、CRC 與 CI，Honor X9a 原廠核心仍強制模組簽章：

- `dfroot.ko` 覆寫到 `/vendor/lib64/libstagefrighthw.so` 後由 `/vendor/bin/insmod` 載入 → 未以 Honor 私鑰簽章，核心直接拒絕（`-1 EKEYREJECTED`，`module verification failed: signature and/or required key missing`）
- `apd late-load --module` 走 `init_module(2)` → 雖跳過 CRC（modversions）與 vermagic 檢查，但仍會經過核心 `mod_verify_sig()`，一樣 `EKEYREJECTED`
- 修改 `sig_enforce` 或繞過 `mod_verify_sig()` 需要核心記憶體寫入能力，目前的 LKM 路線無法自行達成

因此目前 DirtyFrag 的 LKM 路線在 Honor X9a 原廠機上**不成立**，除非先有其他取得核心記憶體讀寫的初始手段，或利用已簽章模組的載入路徑（但模組內容被修改後簽章亦會失效）。

## 8. 判定與後續建議

### 修復前判定（已於第 9 節處理 CRC 與 CI；簽章仍待解）

- `dfroot-honor-x9a-5.4.274.ko`（repo HEAD）：**不正確** — vermagic 正確，但 `module_layout` CRC 錯誤，且被 `MODULE_SIG_FORCE` 擋住
- `honor-x9a-5.4.274-qgki-kernelpatch.so`：**不正確** — vermagic 正確，但 18 個核心 symbol CRC 錯誤，且被 `MODULE_SIG_FORCE` 擋住
- `DirtyFrag-v1.19c.apk` 內嵌 honor LKM：**不正確** — vermagic 為 `5.4.302-…-g250657e3e4fa`，與真機 `5.4.274-…` 不符
- 上述靜態盲測結果與 `16monster11` 的實機失敗 log 一致

### 建議修復步驟（已於 2026-12-29 執行，詳細結果見第 9 節）

1. 用從真機 `vmlinux.elf` 提取的 13,978 個 CRC 重寫 `lkm/devices/honor-x9a/honor-x9a-5.4.274-qgki-Module.symvers`
2. 用 `scripts/patch_symvers.py` 修正：
   - `dfroot-honor-x9a-5.4.274.ko` 的 1 個 `module_layout` CRC
   - `honor-x9a-5.4.274-qgki-kernelpatch.so` 的 18 個 CRC
3. 修正 `.github/workflows/build.yml`：
   - 依 `kernel_tag` checkout 對應的 `v5.4.274`
   - 關閉 `CONFIG_LOCALVERSION_AUTO` 或移除 `.git`，避免多出 `-g250657e3e4fa`
   - 在打包前檢查 `.modinfo` vermagic，不符就讓 CI 失敗
   - 確認 release APK 內嵌的 ko 與預期版本一致
4. 另案處理 `CONFIG_MODULE_SIG_FORCE=y`：需要先有核心記憶體寫入能力把 `sig_enforce` 歸零，或找可繞過 `mod_verify_sig()` 的路徑

### 盲測資料來源（本機暫存）

分析時的原始資料存放於 `/tmp/dfbuild/`（非版本控制）：

- `vmlinux.elf`：真機原廠核心，含 198,123 個 symbol 與 13,978 個 `__kcrctab`
- `real_config.txt`：從 `vmlinux.elf` 的 IKCONFIG 解出的真機 `.config`
- `real_crc_map.pkl`：真機 CRC 對映表
- `DirtyFrag-v1.19c.apk`：GitHub release v1.19c
- `issue650.json`：上游 issue #650 實機回報內容

## 9. 2026-12-29 修復內容與修復後盲測

### 9.1 已修改檔案

| 檔案 | 修改內容 |
| --- | --- |
| `lkm/devices/honor-x9a/honor-x9a-5.4.274-qgki-Module.symvers` | 以真機 `vmlinux.elf` 的 `__kcrctab` 重新產出：13,978 symbols（7,808 `EXPORT_SYMBOL` + 6,170 `EXPORT_SYMBOL_GPL`，40 個 namespaced），`module_layout 0xb65e8913`；SHA256 `d4c478cfdbf4a7a96767310558c5992bff17c465f1a55b52166746dacd6ff7e0` |
| `kernelpatch/devices/honor-x9a/honor-x9a-5.4.274-qgki-Module.symvers` | 同上（同步更新） |
| `lkm/tools/extract_stock_symvers.py`、`kernelpatch/tools/extract_stock_symvers.py` | 新增可重現的 stock kernel `__kcrctab` → 5-column `Module.symvers` 擷取腳本；產出 CRC 與 `real_crc_map.pkl` 比對 13,978/13,978 一致 |
| `app/src/main/jni/ko/dfroot-honor-x9a-5.4.274.ko` | 修正 1 個 `module_layout` CRC：`0x38282f57` → `0xb65e8913`；SHA256 `9df36ae47223f43f999591751e361386978304240ae57cb5158f90fb09868932` |
| `app/src/main/jniLibs/arm64-v8a/honor-x9a-5.4.274-qgki-kernelpatch.so` | 修正 18 個 symbol CRC（見下方清單）；SHA256 `5c73cf7fcc7f78fff271e07f28b48c080283cb88b90a23f8b7b2b78c3747ed8a` |
| `.github/workflows/build.yml`（DirtyFrag） | 取得原始碼後以 `sed` 將 Makefile 版本釘在 matrix 的 `kernel_version`（5.4.274 等）、`touch .scmversion`、關閉 `CONFIG_LOCALVERSION_AUTO`、make 傳入 `LOCALVERSION=""`，並新增打包前 `.modinfo vermagic` 精確比對，不符則 CI 失敗 |
| `lkm/.github/workflows/build-dfroot.yml` | 新增相同的 vermagic 精確比對步驟（5.4 job） |
| `kernelpatch/kernel-5.4/honor/x9a/apatch/build.sh` | 改用 stock `Module.symvers` 產生模組 CRC（genksyms 重建流程保留為 `USE_GENKSYMS_SYMVERS=1` fallback） |
| 各 README（`lkm/README.md`、`lkm/devices/honor-x9a/README.md`、`kernelpatch/README.md`、`kernelpatch/devices/honor-x9a/README.md`、`kernelpatch/kernel-5.4/honor/x9a/5.4.274-qgki-g6bced53b6b8b/README.md`） | 更新為最新證據與盲測結果 |

`.so` 修正的 18 個 CRC（全部改為真機 `__kcrctab` 數值）：

```text
module_layout         0x38282f57 -> 0xb65e8913
commit_creds          0x2b5b9684 -> 0xb248cdde
prepare_creds         0xa2823e32 -> 0x7e90f513
prepare_kernel_cred   0x7e821ff8 -> 0x857c9a50
__put_cred            0xa4ea2038 -> 0xa37fece8
__put_task_struct     0xacbb2b6f -> 0x7f089057
find_task_by_vpid     0xddc02d07 -> 0x1354eb87
mutex_lock            0x2ab7989d -> 0x720914af
mutex_unlock          0x409bcb62 -> 0x3b692268
kmalloc_caches        0x60efff8e -> 0x397165f0
kmem_cache_alloc_trace 0x5658854a -> 0xea6811cb
kernel_read           0x23f9eea8 -> 0x93dbec81
kernel_write          0x048f93a6 -> 0x3b02756e
filp_open             0x79038f33 -> 0x318e214a
filp_close            0x15b724ce -> 0xdbc2bf8d
vfs_llseek            0x85f387f6 -> 0x774323b3
vfs_fsync             0xff32c6e3 -> 0x46078233
iterate_dir           0x7e3cf56c -> 0x46f97bb7
```

### 9.2 修復後盲測結果

| 檢查項目 | `dfroot-honor-x9a-5.4.274.ko`（9,848 bytes） | `honor-x9a-5.4.274-qgki-kernelpatch.so`（2,590,576 bytes） |
| --- | --- | --- |
| ELF64 AArch64 relocatable LKM | PASS | PASS |
| vermagic 與真機精確相符 | PASS | PASS |
| `__versions` CRC 對真機 `__kcrctab` | **6/6 PASS** | **65/65 PASS** |
| undefined symbols 皆存在於真機匯出表 | PASS（5/5） | PASS（64/64） |
| undefined symbols 皆存在於真機 kallsyms | PASS（5/5） | PASS（64/64） |
| 每個 undefined symbol 都有 `__versions` 項目 | PASS | PASS |
| `this_module` 區段 | 896 bytes | 896 bytes |
| Clang CFI metadata | 無（dfroot LKM 原設計） | 有（`__cfi_check` / `__cfi_slowpath`） |
| 修改範圍 | 僅 `__versions` 4 bytes（1 個 CRC 欄位） | 僅 `__versions` 72 bytes（18 個 CRC 欄位） |
| 模組簽章 | **無簽章（unsigned）** | **無簽章（unsigned）** |
| 真機核心 `CONFIG_MODULE_SIG_FORCE=y` | **True** | **True** |
| 原廠機實際載入預測 | 仍被簽章檢查拒絕（`-1 EKEYREJECTED`） | 仍被簽章檢查拒絕（`-1 EKEYREJECTED`） |

`__versions` 中每個 8-byte CRC 欄位的高 32 位皆為 0；修復前後檔案大小與其他所有區段內容完全相同。

驗證指令（本機執行）：

```bash
python3 /tmp/dfbuild/elfcheck.py app/src/main/jni/ko/dfroot-honor-x9a-5.4.274.ko \
  lkm/devices/honor-x9a/honor-x9a-5.4.274-qgki-Module.symvers
python3 /tmp/dfbuild/elfcheck.py app/src/main/jniLibs/arm64-v8a/honor-x9a-5.4.274-qgki-kernelpatch.so \
  kernelpatch/devices/honor-x9a/honor-x9a-5.4.274-qgki-Module.symvers
```

兩者皆輸出 `0 mismatch, 0 missing-in-symvers`、`undefined not in symvers: 0`。

### 9.3 仍存在的風險與限制

1. **簽章強制仍未解**：`CONFIG_MODULE_SIG_FORCE=y` 且 `sig_enforce=1`；本次只修好 CRC/vermagic 與 CI，未簽章模組仍會在 `mod_verify_sig()` 被拒。若沒有先改核心記憶體 `sig_enforce` 或繞過 `mod_verify_sig()`，實機仍不會成功。
2. **現有 v1.19c 發布 APK 仍是舊檔**：GitHub release 內嵌的 honor LKM 仍是 9,680 bytes、vermagic `5.4.302-qgki-g6bced53b6b8b-g250657e3e4fa`；必須等本次修改提交、CI 重新建置並重新發 release APK 才會更新。
3. **namespace 來源**：dump 的 `__ksymtab` 資料為全零，40 個 namespace 宣告沿用 5.4.233 原廠表；由於兩個模組所需的 namespaces 都已在各自 `.modinfo import_ns` 中，且兩台 Honor 核心同為 holi 5.4 vendor config，此項不影響本次模組載入；但若要重新建置其他使用 namespace 的模組，仍需再核對。
4. **尚未實機驗證**：`struct module` 版面、kprobe/CFI 執行期行為、實際 root 流程都只能待取得 Honor X9a 實機（且解決簽章阻擋）後確認。

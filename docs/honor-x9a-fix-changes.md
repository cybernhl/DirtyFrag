# Honor X9a 5.4.274 修復修改文檔

日期：2026-12-29
對應盲測底稿：[`honor-x9a-blind-verification.md`](honor-x9a-blind-verification.md)

## 1. 修復目標與依據

依據真機 MagicOS 7.1.0.337(C185E7R2P4)（Honor X9a 5G / RMO-NX1，核心
`5.4.274-qgki-g6bced53b6b8b`）的 stock `vmlinux.elf`
（60,671,946 bytes，SHA256
`dd7f9e6faa5d8653dc3fde194ca3cd455b565a0a60d517f90c717b014dc91082`）
所提取的 13,978 個 `__kcrctab` 符號表，修正：

1. Honor X9a 的 `Module.symvers` 仍來自替代 Motorola holi 樹重建
   （`module_layout 0x38282f57`，與 stock 僅約 29.1% 相符）。
2. `dfroot-honor-x9a-5.4.274.ko` 的 `module_layout` CRC 錯誤。
3. `honor-x9a-5.4.274-qgki-kernelpatch.so` 有 18 個 symbol CRC 錯誤。
4. CI `build.yml` 未將原始碼釘在 matrix 的 `kernel_version`，且
   `CONFIG_LOCALVERSION_AUTO=y` 使 v1.19c release APK 產出錯誤的
   vermagic `5.4.302-qgki-g6bced53b6b8b-g250657e3e4fa`（9,680 bytes）。
5. KernelPatch 建置腳本仍以 genksyms 重建 symvers，未使用真機表。

## 2. 修改檔案總覽

### 2.1 DirtyFrag（主 repo，`kernel_5.4_support` 分支）

| 檔案 | 狀態 | 修改說明 |
| --- | --- | --- |
| `.github/workflows/build.yml` | 修改 | 版本釘選、關閉 `LOCALVERSION_AUTO`、`LOCALVERSION=""`、新增 vermagic 精確比對 |
| `app/src/main/jni/ko/dfroot-honor-x9a-5.4.274.ko` | 修改（二進位） | 修補 1 個 `module_layout` CRC |
| `app/src/main/jniLibs/arm64-v8a/honor-x9a-5.4.274-qgki-kernelpatch.so` | 修改（二進位） | 修補 18 個 symbol CRC |
| `docs/honor-x9a-blind-verification.md` | 新增 | 盲測底稿，含修復前後完整對照 |
| `docs/honor-x9a-fix-changes.md` | 新增 | 本修改文檔 |
| `lkm` submodule pointer | 待提交 | 指向更新後的 lkm submodule commit |
| `kernelpatch` submodule pointer | 待提交 | 指向更新後的 kernelpatch submodule commit |

### 2.2 lkm submodule（`dfroot-lkm-5.4-builder`）

| 檔案 | 狀態 | 修改說明 |
| --- | --- | --- |
| `devices/honor-x9a/honor-x9a-5.4.274-qgki-Module.symvers` | 修改 | 換成 stock `vmlinux.elf` `__kcrctab` 表（13,978 symbols） |
| `tools/extract_stock_symvers.py` | 新增 | 從 stock vmlinux 提取 5-column symvers 的可重現腳本 |
| `.github/workflows/build-dfroot.yml` | 修改 | 5.4 job 新增 vermagic 精確比對步驟 |
| `README.md` | 修改 | Honor X9a 狀態列更新為 stock CRC 已提取、簽章仍阻擋 |
| `devices/honor-x9a/README.md` | 修改 | 更新 symvers 證據來源與盲測結果 |

### 2.3 kernelpatch submodule（`apatch-kernelpatch-ports`）

| 檔案 | 狀態 | 修改說明 |
| --- | --- | --- |
| `devices/honor-x9a/honor-x9a-5.4.274-qgki-Module.symvers` | 修改 | 與 lkm submodule 同步的 stock symvers |
| `tools/extract_stock_symvers.py` | 新增 | 同 lkm 的提取腳本 |
| `kernel-5.4/honor/x9a/apatch/build.sh` | 修改 | 預設使用 stock `Module.symvers`；genksyms 保留為 fallback |
| `README.md` | 修改 | 更新 Honor X9a 證據狀態與目錄註解 |
| `devices/honor-x9a/README.md` | 修改 | 更新 symvers 證據來源與盲測結果 |
| `kernel-5.4/honor/x9a/5.4.274-qgki-g6bced53b6b8b/README.md` | 修改 | 重寫為現況（真機 config、stock CRC、修補後盲測、簽章限制） |

## 3. 核心資料變更

### 3.1 Module.symvers

| 項目 | 修復前（genksyms 重建） | 修復後（stock vmlinux `__kcrctab`） |
| --- | --- | --- |
| 符號數 | 13,283 | 13,978（7,808 `EXPORT_SYMBOL` + 6,170 `EXPORT_SYMBOL_GPL`） |
| `module_layout` | `0x38282f57` | `0xb65e8913` |
| 對真機 CRC 符合率 | 約 29.1% | 100%（與 `real_crc_map` 13,978/13,978 一致） |
| Namespace | 以 `ANDROID_GKI_VFS_EXPORT_ONLY` 近似 | 沿用 5.4.233 真機表：15 `VFS_internal_I_am_really_a_filesystem_and_am_NOT_a_driver` + 25 `USB_STORAGE` |
| SHA256 | `7323bab0d6175cf3fcf0066e4795597d995314992d050c916377c77778972dcb` | `d4c478cfdbf4a7a96767310558c5992bff17c465f1a55b52166746dacd6ff7e0` |

提取腳本：

```bash
python3 tools/extract_stock_symvers.py <stock-vmlinux.elf> \
  devices/honor-x9a/honor-x9a-5.4.274-qgki-Module.symvers
```

說明：dump 中的 `__ksymtab` 資料段為全零，腳本以 `__ksymtab_<name>`
symbol 的位址排序對應 `__kcrctab` / `__kcrctab_gpl` 陣列順序取得
CRC，並以位址區間判斷 `EXPORT_SYMBOL` / `EXPORT_SYMBOL_GPL`；40 個
namespace 宣告沿用 5.4.233 真機表。

### 3.2 `dfroot-honor-x9a-5.4.274.ko`

- 大小不變：9,848 bytes
- 修改：`__versions` 內 1 個 CRC 欄位（4 bytes）

| Symbol | 修復前 | 修復後 |
| --- | --- | --- |
| `module_layout` | `0x38282f57` | `0xb65e8913` |

- 修復後 SHA256：`9df36ae47223f43f999591751e361386978304240ae57cb5158f90fb09868932`
- 其餘 5 個 CRC（`printk`、`memset`、`register_kprobe`、`unregister_kprobe`、`snprintf`）原本就與 stock 相符，未改動

### 3.3 `honor-x9a-5.4.274-qgki-kernelpatch.so`

- 大小不變：2,590,576 bytes
- 修改：`__versions` 內 18 個 CRC 欄位（72 bytes）

| # | Symbol | 修復前 | 修復後（stock） |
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

- 修復後 SHA256：`5c73cf7fcc7f78fff271e07f28b48c080283cb88b90a23f8b7b2b78c3747ed8a`
- 其餘 47 個 CRC 原本就與 stock 相符，未改動

修補工具（沿用既有 `patch_symvers.py`）：

```bash
python3 scripts/patch_symvers.py \
  app/src/main/jni/ko/dfroot-honor-x9a-5.4.274.ko \
  devices/honor-x9a/honor-x9a-5.4.274-qgki-Module.symvers

python3 scripts/patch_symvers.py \
  app/src/main/jniLibs/arm64-v8a/honor-x9a-5.4.274-qgki-kernelpatch.so \
  devices/honor-x9a/honor-x9a-5.4.274-qgki-Module.symvers
```

## 4. CI 與建置修改

### 4.1 `.github/workflows/build.yml`（DirtyFrag）

`build-dfroot-lkm` job 的「Apply Device Kernel Configuration」步驟新增：

- `touch .scmversion`
- 依 matrix `kernel_version` 以 `sed` 修改 `/tmp/linux-5.4/Makefile` 的
  `VERSION`、`PATCHLEVEL`、`SUBLEVEL`（取代先前直接 clone
  `android12-5.4` HEAD 造成的 5.4.302）
- `CONFIG_LOCALVERSION_AUTO` 強制關閉
- `olddefconfig` / `modules_prepare` / `modules` 皆傳入 `LOCALVERSION=""`
- 移除 sunstone 專用的 `sed SUBLEVEL = 233`（已由通用版本釘選涵蓋）

「Compile DFRoot LKM Module」步驟結尾新增 inline Python 檢查：

- 解析產出 `.ko` 的 `.modinfo` vermagic
- 期望值為 `${{ matrix.kernel_version }}${{ matrix.localversion }} SMP preempt mod_unload modversions aarch64`
- 不符即 `sys.exit("::error::vermagic mismatch ...")`，阻止錯誤 LKM 上傳

### 4.2 `lkm/.github/workflows/build-dfroot.yml`

`build-dfroot-54` job 的 compile 步驟結尾加入與主 repo 相同的 vermagic 精確比對。

### 4.3 `kernelpatch/kernel-5.4/honor/x9a/apatch/build.sh`

- 新增 `STOCK_SYMVERS="$REPO_ROOT/devices/honor-x9a/honor-x9a-5.4.274-qgki-Module.symvers"`
- 預設直接複製該 stock symvers 到 `$OUT_DIR/Module.symvers`（並輸出
  `module_layout` 供稽核），不再跑 `descend` 重建 genksyms CRCs
- 舊 genksyms 重建程式碼保留於 `if [ "$SKIP_GENKSYMS" = "0" ]` 區塊，
  可用 `USE_GENKSYMS_SYMVERS=1` 啟用 fallback

## 5. 修復後盲測結果

| 檢查項目 | `dfroot-honor-x9a-5.4.274.ko` | `honor-x9a-5.4.274-qgki-kernelpatch.so` |
| --- | --- | --- |
| ELF64 AArch64 relocatable LKM | PASS | PASS |
| vermagic 與 stock 精確相符 | PASS | PASS |
| `__versions` CRC 對 stock `__kcrctab` | 6/6 PASS | 65/65 PASS |
| undefined symbols 在 stock exports | 5/5 PASS | 64/64 PASS |
| undefined symbols 在 stock kallsyms | 5/5 PASS | 64/64 PASS |
| 每個 undefined symbol 皆有 CRC 項目 | PASS | PASS |
| `this_module` 區段大小 | 896 bytes | 896 bytes |
| Clang CFI metadata | 無（原設計） | 有（`__cfi_check` / `__cfi_slowpath`） |
| 檔案差異範圍 | 僅 `__versions` 4 bytes | 僅 `__versions` 72 bytes |
| CRC 欄位高位 32 bits | 全為 0 | 全為 0 |

驗證方式：

- `elfcheck.py` 對 stock symvers：兩者皆 `0 mismatch, 0 missing-in-symvers`、`undefined not in symvers: 0`
- `blind_verify.py`（本機 `/tmp/dfbuild/`）：以 `real_crc_map.pkl`、`kallsyms_fixed.txt`、`real_config.txt` 交叉比對全部 PASS
- `lkm/tools/verify_ko.py` 對 patched ko：6/6 match、0 mismatch
- 模擬 workflow inline Python vermagic 檢查：`rc=0`
- YAML 語法以 Ruby `YAML.load_file` 驗證通過；`build.sh` 以 `bash -n` 驗證通過
- `extract_stock_symvers.py` 重新執行輸出與已存的 symvers 檔逐位元組相同

## 6. 尚未解決與注意事項

1. **`CONFIG_MODULE_SIG_FORCE=y`（`sig_enforce=1`）**：兩個模組皆未簽章，且真機 config 強制簽章，原廠機載入仍會被 `mod_verify_sig()` 以 `-1 EKEYREJECTED` 拒絕；需先有方法將核心記憶體 `sig_enforce` 歸零或繞過 `mod_verify_sig()`。
2. **v1.19c 發布 APK 未更新**：GitHub release 內嵌的 honor LKM 仍是舊的 9,680 bytes、vermagic `5.4.302-qgki-g6bced53b6b8b-g250657e3e4fa`；需提交修改、重新跑 CI 並重新發布 APK。
3. **尚未實機驗證**：`struct module` 實際載入、kprobe / CFI runtime 行為、完整 root 流程仍需 Honor X9a 實機（並先解決簽章阻擋）才能確認。
4. **Namespace 沿用**：40 個 namespace 宣告因 dump 的 `__ksymtab` 為零而沿用 5.4.233 stock 表；對現有兩個模組無影響（所需 `import_ns` 已在 `.modinfo`），但未來新增使用 namespace 的模組需重新核對。
5. **目前所有變更尚未 commit / push**（DirtyFrag、lkm、kernelpatch 三個 repo 仍是工作區修改）；主 repo 的 submodule pointer 也需在子 repo 提交後更新。

## 7. 後續建議動作

1. 依序提交並推送 `lkm`、`kernelpatch`，再更新 DirtyFrag 的 submodule pointer 並提交主 repo。
2. 重新跑 CI（或重新 tag release），確認產出 APK 內嵌的 `dfroot-honor-x9a-5.4.274.ko` 為正確 vermagic 且 CRC 相符。
3. 另案研究 Honor X9a `CONFIG_MODULE_SIG_FORCE=y` 的繞過或核心記憶體 `sig_enforce` 歸零方法；在完成前，即使 CRC/vermagic 全部正確，實機仍不會成功載入。

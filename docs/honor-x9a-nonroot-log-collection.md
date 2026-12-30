# Honor X9a 5G 非 root 盲測日誌擷取指南

日期：2026-12-30
適用：Honor X9a 5G（RMO-NX1，MagicOS 7.1 / Android 13，核心 `5.4.274-qgki-g6bced53b6b8b`），**無 root / 無 su**，DirtyFrag 安裝後跑到 `Triggering hook...` 就失敗（`EXPLOIT FAILED: CHECK LOGCAT & DMESG`）。

目的：在完全沒有 `su` 的情況下，拿到足以判斷下列問題的證據：

1. 核心是否真的啟用 `CONFIG_MODULE_SIG_FORCE=y` / 執行期 `sig_enforce=Y`
2. 核心是否直接以 `Loading of unsigned module is rejected` 拒絕未簽章的 `dfroot` LKM
3. 若沒看到簽章拒絕，是否其實是 SELinux 擋住、`/vendor/bin/insmod` 不存在、hook 根本未觸發，或 APK 版本仍是舊版（v1.19c）

> 非 root 的關鍵限制：`adb shell dmesg` 在量產機（user build）通常回 `klogctl: Permission denied`，且 `ro.logd.kernel=false` 時 `adb logcat -b kernel` 也是空的。**免 root 取得完整 kernel log 的可靠方法是 `adb bugreport`**：dumpstate 會以較高權限執行 `klogctl(KLOG_READ_ALL)`，在報告文字的 `------ KERNEL LOG (dmesg) ------` 區段留下核心日誌。

> **v1.19e 起 App 內的 log 已自動附加 `=== diagnostics ===` 區塊**（僅在原生階段失敗時）：包含 `sig_enforce`、`selinux_enforce`、`tainted`、`cmdline`、`build_type` / `debuggable` / `logd_kernel` / `hardware` / `vbstate`、`debug.dfroot.trigger`，以及 `/dev/df`、`/vendor/bin/insmod`、`/system/bin/insmod`、`ko_target` 的存在與可讀狀態。若盲測者使用 v1.19e，只按「Save log to Downloads」回傳 `dirtyfrag_log.txt` 就能取得大部分判讀資訊；下面 ADB 步驟仍用於補齊 dmesg（sig_enforce 拒絕訊息 / AVC denial）與未被 App 權限允許讀取的項目。v1.19e 的 libcxx shellcode 也新增 `/system/bin/insmod` fallback（先試 `/vendor/bin/insmod`）。

## 1. 先決事項

- 手機開啟「開發者選項 → USB 偵錯」，接上電腦，`adb devices` 要顯示 `device`（不是 `unauthorized`）。
- **測試前先重新開機**。`/dev/df` 是 hook shellcode 的一次性 mutex（`O_CREAT|O_EXCL`），一旦產生，同一次開機再按執行只會得到 `hooked earlier this boot with no su - reboot and run once`，不會重試。
- 重開機後**只執行一次** DirtyFrag，跑到失敗訊息出現。
- 失敗後**不要重開機**、不要按第二次，立刻擷取日誌（kernel ring buffer 會滾動覆蓋）。
- 以下命令在電腦的終端機執行；先建立並進入一個空資料夾 `honor_logs`：

```bash
mkdir honor_logs
cd honor_logs
```

Windows CMD / PowerShell 亦可直接執行相同 `adb` 命令（`>` 重導向皆通用）；`grep` / `sed` / `unzip` 等擷取步驟若沒有這些工具，可直接回傳 `bugreport_honor.zip`。

## 2. 步驟一：執行前先擷取裝置與簽章狀態

```bash
adb shell "getprop ro.product.model; getprop ro.product.device; getprop ro.build.display.id; getprop ro.build.fingerprint; getprop ro.build.version.release; getprop ro.build.version.sdk; getprop ro.build.version.security_patch; getprop ro.build.type; getprop ro.debuggable; getprop ro.logd.kernel; getprop ro.boot.hardware; getprop ro.boot.verifiedbootstate; uname -a; cat /proc/version" > 01_device_info.txt
```

```bash
adb shell "dumpsys package df.root | grep -E 'versionName|versionCode|lastUpdateTime|codePath'; echo ---PM_PATH---; pm path df.root" > 02_apk_version.txt
```

若需要核對安裝的 APK 檔案本身，可再執行（把上面印出的 `package:` 後路徑填入）：

```bash
adb pull /data/app/.../base.apk dirtyfrag_installed.apk
```

```bash
adb shell "echo ---SIG_ENFORCE---; cat /sys/module/module/parameters/sig_enforce 2>&1; echo ---CMDLINE---; cat /proc/cmdline 2>&1; echo ---SELINUX---; getenforce 2>&1; cat /sys/fs/selinux/enforce 2>&1; echo ---CONFIG---; zcat /proc/config.gz 2>&1 | grep -E '^CONFIG_(MODULE_SIG|MODULE_SIG_FORCE|MODULE_SIG_ALL|MODVERSIONS|CFI_CLANG|LTO_CLANG|THINLTO|LOCALVERSION|IKCONFIG|SECURITY_DMESG_RESTRICT|MODULE_UNLOAD)'" > 03_kernel_sig_check.txt
```

```bash
adb shell "echo ---DEV_DF---; ls -l /dev/df 2>&1; echo ---INSMOD---; ls -l /vendor/bin/insmod /system/bin/insmod 2>&1; echo ---KO_TARGETS---; ls -l /vendor/lib64/libstagefrighthw.so /vendor/lib64/libbinderdebug.so /vendor/lib64/libstagefright_aidl_bufferpool2.so 2>&1; echo ---TRIGGER_PROP---; getprop debug.dfroot.trigger" > 04_hook_env_before.txt
```

說明：

- `sig_enforce` 檔案若存在，正常會是 `Y` 或 `N`（部分核心版本為 `1` / `0`）；檔案不存在代表核心沒有開啟 `CONFIG_MODULE_SIG`。
- `/proc/config.gz` 若不存在或不可讀，`03_kernel_sig_check.txt` 會留下錯誤訊息，這是正常的，不影響後續判斷。
- 執行前 `/dev/df` 應該是「No such file or directory」；若已存在，請先重新開機再做步驟一。

## 3. 步驟二：重現一次失敗

1. 手機開啟 DirtyFrag，直接按執行（不要先按任何會觸發第二次的按鈕）。
2. 等待出現 `EXPLOIT FAILED: CHECK LOGCAT & DMESG`（約 10 秒 timeout）。
3. 在 App 內點擊 **Save log to Downloads**（儲存 log 到 Downloads），會寫出 `/sdcard/Download/dirtyfrag_log.txt`。
4. **不要重開機**，直接回到電腦做步驟三。

## 4. 步驟三：失敗後立刻擷取日誌

在同一終端機、同一個 `honor_logs` 資料夾執行：

```bash
adb logcat -d -v threadtime > 05_logcat_full.txt
adb logcat -d -v threadtime -s dfroot > 06_logcat_dfroot.txt
adb logcat -b kernel -d -v threadtime > 07_logcat_kernel.txt 2>&1
```

```bash
adb shell "echo ---DEV_DF---; ls -l /dev/df 2>&1; echo ---TRIGGER_PROP---; getprop debug.dfroot.trigger; echo ---SIG_ENFORCE---; cat /sys/module/module/parameters/sig_enforce 2>&1; echo ---TAINTED---; cat /proc/sys/kernel/tainted 2>&1; echo ---INSMOD---; ls -l /vendor/bin/insmod /system/bin/insmod 2>&1" > 08_hook_env_after.txt
```

```bash
adb pull /sdcard/Download/dirtyfrag_log.txt 09_dirtyfrag_app_log.txt
adb shell "dmesg" > 10_dmesg_try.txt 2>&1
```

接著產生 bugreport（**最重要，內含免 root 的核心 dmesg**）：

```bash
adb bugreport bugreport_honor.zip
```

- 可能要 1–5 分鐘，保持 USB 連線直到出現 `Bugreport written to ...`。
- 若 `adb shell dmesg` 顯示 `Permission denied` / `klogctl: Operation not permitted`，屬正常現象，核心日誌改由 `bugreport_honor.zip` 取得。

### 4.1 從 bugreport 擷取必要片段（macOS / Linux）

```bash
unzip -o bugreport_honor.zip
ls bugreport-*.txt
```

```bash
grep -nEi "Loading of unsigned module|module verification failed|is rejected|EKEYREJECTED|disagrees about version|Unknown symbol|version magic|sig_enforce|avc: denied|insmod|vendor_modprobe|dfroot|module_sig|module_layout|tainted|klogctl" bugreport-*.txt > 11_bugreport_hits.txt
```

萃取完整核心 dmesg 區段：

```bash
sed -n '/^------ KERNEL LOG (dmesg) ------$/,/^------ /p' bugreport-*.txt > 12_dmesg_from_bugreport.txt
```

若沒有 `unzip` / `grep`（例如 Windows 沒有安裝相關工具），可直接回傳 `bugreport_honor.zip`；或在記事本 / VS Code 開 `bugreport-*.txt`，搜尋上述關鍵字後把命中行貼出。

## 5. 需要回傳的檔案

| 優先度 | 檔案 | 內容 / 用途 |
| --- | --- | --- |
| **必要** | `09_dirtyfrag_app_log.txt` | App 內建 log：`app version`、機型、Android、核心版本、native 輸出直到 `Triggering hook...` / timeout |
| **必要** | `03_kernel_sig_check.txt` | `sig_enforce` 值、`/proc/cmdline`、SELinux 模式、`/proc/config.gz` 的 `CONFIG_MODULE_SIG*` 等 |
| **必要** | `08_hook_env_after.txt` | 執行後 `/dev/df` 是否存在、`debug.dfroot.trigger` 值、`tainted`、`insmod` 路徑 |
| **必要** | `12_dmesg_from_bugreport.txt`（或 `11_bugreport_hits.txt`，或直接 `bugreport_honor.zip`） | 核心日誌，確認有無 `Loading of unsigned module is rejected`、AVC denial、vermagic/CRC 錯誤 |
| 建議 | `01_device_info.txt`、`02_apk_version.txt` | 機型 / 指紋 / 安全補丁、實際安裝的 APK 版本與路徑 |
| 建議 | `06_logcat_dfroot.txt`、`05_logcat_full.txt` | tag `dfroot` 的原始未過濾 native 輸出，以及系統 logcat |
| 參考 | `04_hook_env_before.txt`、`10_dmesg_try.txt` | 執行前基準狀態、直接 `dmesg` 是否可用 |
| 可忽略 | `07_logcat_kernel.txt` | 量產機 `ro.logd.kernel=false` 時通常為空，這是正常的 |

隱私提醒：`bugreport_honor.zip` 會包含裝置與帳號相關系統資訊；若在意個資，可只回傳 `09`、`03`、`08`、`11`、`12` 這幾個小檔（其中 `12_dmesg_from_bugreport.txt` 是核心日誌，已足夠判斷簽章問題）。

## 6. 判讀對照

| 證據 | 意義 |
| --- | --- |
| `sig_enforce` = `Y`（或 `1`） | 核心強制簽章已啟用，符合 `CONFIG_MODULE_SIG_FORCE=y`；未簽章 LKM 必在 `mod_verify_sig()` 被拒，回傳 `-EKEYREJECTED`（bionic 顯示 `Required key not available`） |
| `sig_enforce` = `N` / `0` 或檔案不存在 | 簽章強制未啟用（或核心未開 `CONFIG_MODULE_SIG`），需往 CRC / vermagic / SELinux 找原因 |
| dmesg 出現 `Loading of unsigned module is rejected` | **「簽章強制」的直接證據**：Linux 5.4 `module_sig_check()` 因 `sig_enforce=1` 拒絕未簽章模組。這也證明 libcxx hook 已在 init 執行、`insmod` 已送到核心，失敗點就在模組簽章 |
| dmesg 出現 `module verification failed: signature and/or required key missing - tainting kernel`，但**沒有** `rejected` | 代表 `sig_enforce=0`（只 taint 不拒絕）；模組應該會載入，若仍失敗要改查 `disagrees about version of symbol` / `version magic` / `Unknown symbol` |
| `disagrees about version of symbol module_layout` 或 `Unknown symbol` | symbol CRC 不符或 symbol 不存在。注意：5.4 載入順序是 `module_sig_check()` 先於 `check_modstruct_version()` / `check_modinfo()`，因此 `sig_enforce=1` 時會被簽章拒絕先擋住，這些訊息不會出現 |
| `version magic '...' should be '...'` | vermagic 不符（同樣在簽章檢查之後，`sig_enforce=1` 時不會先看到；若看到代表簽章檢查未擋） |
| `avc: denied`（`scontext=u:r:init`、`vendor_modprobe`、`untrusted_app` 等，tclass `property_service` / `process` / `file`） | SELinux 擋住 hook 觸發（設定 `debug.dfroot.trigger`）、`setexeccon`、或 exec `/vendor/bin/insmod`；尚未進入核心模組驗簽 |
| 執行後 `/dev/df` 存在且 `debug.dfroot.trigger` = `1` | init 的 libbase hook 成功跑過（mutex 已拿到）且已嘗試 fork/exec `insmod`；若 dmesg 沒有簽章拒絕訊息，改查 `insmod` 路徑或 SELinux exec 拒絕 |
| 執行後 `/dev/df` 不存在 | hook 根本未觸發（property 被 SELinux 拒絕、trigger 未進 init、`libbase.so`/`libc++.so` hook 偏移不符等），與模組簽章無關 |
| `ls -l /vendor/bin/insmod` 顯示不存在（只有 `/system/bin/insmod`） | shellcode（`libcxx.S`）寫死 exec `/vendor/bin/insmod`，會直接 `ENOENT`，核心不會有任何簽章拒絕訊息；需改成實際存在的 `insmod` 路徑 |
| App log 的 `app version:` 不是 `1.19d`（例如 `1.19c`） | v1.19c 發布 APK 內嵌的 Honor LKM 是舊的 9,680 bytes、vermagic `5.4.302-qgki-g6bced53b6b8b-g250657e3e4fa`，與真機 `5.4.274` 不符；需先改用 v1.19d（內嵌 9,848 bytes、vermagic `5.4.274`、CRC 已修正） |
| `07_logcat_kernel.txt` 為空 | `ro.logd.kernel=false` 的 user build 正常現象，核心日誌看 `12_dmesg_from_bugreport.txt` |

## 7. 沒有電腦 / 只能用手機的情況

1. App 內點 **Save log to Downloads** → 取得 `/sdcard/Download/dirtyfrag_log.txt`。
2. 「設定 → 系統 → 開發人員選項 → 擷取 bug report（Take bug report）」→ 完成後從通知列分享 / 存出 zip（無 root 也可執行，內含 `KERNEL LOG (dmesg)`）。
3. 於手機終端機 App（如 Termux，不需 root）執行並截圖或存檔：

```bash
cat /sys/module/module/parameters/sig_enforce
/system/bin/getprop debug.dfroot.trigger
ls -l /dev/df
ls -l /vendor/bin/insmod /system/bin/insmod
cat /proc/sys/kernel/tainted
```

## 8. 為什麼這些資訊足以判斷 `CONFIG_MODULE_SIG_FORCE=y` + `sig_enforce=1`

Honor X9a 原廠 `vmlinux.elf` 的 IKCONFIG 已確認有：

```text
CONFIG_MODULE_SIG=y
CONFIG_MODULE_SIG_FORCE=y
CONFIG_MODULE_SIG_ALL=y
CONFIG_MODVERSIONS=y
CONFIG_CFI_CLANG=y
```

且 `.data` 中 `sig_enforce=1`。執行期只要 `03_kernel_sig_check.txt` 的 `/sys/module/module/parameters/sig_enforce` 讀到 `Y`，就表示強制簽章確實生效；再對照 dmesg 的 `Loading of unsigned module is rejected`，即可確認 DirtyFrag 的未簽章 `dfroot` LKM 是在 `mod_verify_sig()` 被核心拒絕，而不是 CRC/vermagic 或 SELinux 問題。反之，若 dmesg 沒有該行，就必須靠 AVC denial、`/dev/df`、`insmod` 路徑與 APK 版本等證據繼續定位。

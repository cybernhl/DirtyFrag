# DirtyFrag Pixel 3（blueline / Android 10 / Kernel 4.9.185）修改歷程與驗證紀錄

日期：2026-12-22

## 1. 目標與裝置環境

目標：在 Google Pixel 3 上跑完 DirtyFrag，驗證下列流程：

1. DirtyFrag 執行成功並出現 `ksud start: SUCCESS`（`/data/user_de/0/df.root/dfm6` 建立）。
2. DirtyFrag 右下角按鈕由 `Run exploit` 變成 `Rooted`，並出現 **`Manager`** 按鈕。
3. 點擊 `Manager` 後開啟 APatch（`me.bmax.apatch`）。
4. APatch 首頁顯示 KernelPatch 已軟載入（**越獄模式**／**軟重啟**）。

實機環境：

| 項目 | 值 |
| --- | --- |
| Device | Google Pixel 3（`blueline`），序號 `8B1X1202E` |
| Build | `QQ1A.200205.002`（Android 10 / API 29） |
| Kernel | `4.9.185-g15c0389f9d0d-ab6076840`（aarch64） |
| Kernel 設定 | `CONFIG_DEBUG_RODATA=y`、`CONFIG_LTO_CLANG=y`、`CONFIG_CFI_CLANG=y`、`CONFIG_SHADOW_CALL_STACK=y`、`CONFIG_MODVERSIONS=y`、`CONFIG_THREAD_INFO_IN_TASK=y` |
| SELinux | 初始 `Enforcing` |
| APatch | `me.bmax.apatch`，APatch 版本 `11282`、KernelPatch 版本 `0.13.9` |
| DirtyFrag APK | `versionName=1.19`、`versionCode=36`、`minSdk=29`、`targetSdk=37` |

專案來源：`git@github.com:cybernhl/DirtyFrag.git`，分支 `kernel_5_4_support`，已同步 `kernelpatch`、`lkm` 兩個 submodule。

---

## 2. 最終成果摘要

| 驗證項目 | 結果 |
| --- | --- |
| DirtyFrag 安裝於 Android 10 | 成功（`minSdk` 由 31 下調為 29） |
| 觸發路徑 | 偵測到 kernel 4.9，走 CVE-2020-0041 fallback → `bootstrap` → `apd late-load` |
| `ksud start: SUCCESS` | 成功，`/data/user_de/0/df.root/dfm6` 與 `dfm_kp_ok` 建立 |
| `kernelpatch.ko` 載入 | 成功，`/proc/modules` 顯示 `kernelpatch ... Live (O)` |
| SELinux | `Permissive` |
| DirtyFrag 按鈕 | `Rooted` + `Manager` |
| 點擊 `Manager` | 成功開啟 `me.bmax.apatch/.ui.MainActivity` |
| APatch 首頁 | 顯示「越獄模式」、提供「軟重啟」按鈕、KernelPatch `0.13.9`、SU 路徑 `/system/bin/kp` |

---

## 3. 問題分析與修改歷程

### 3.1 Linux 4.9 沒有 IPsec page-cache 寫入原語

DirtyFrag 預設的 CVE-2026-43284 路徑依賴 Linux 5.4+ `esp_input()` 的 `skip_cow` 行為，可讓解密直接覆寫 page cache。Pixel 3 的 Linux 4.9 `esp_input()` 會無條件呼叫 `skb_cow_data()`，把 skb 拉平成 heap 線性緩衝區，因此 5.4 的 page-cache primitive 在 4.9 上不存在。

處理：

- 在 `app/src/main/jni/exp.c` 新增 `is_kernel_4_9()`，偵測 `uname()` 為 `4.9.x` 時改走 Pixel 3 fallback。
- 新增 `start_pixel3_fallback()`：fork 並 `execl()` 打包在 APK native libs 的 `libcve20200041.so`（CVE-2020-0041 Binder UAF 提權 helper），透過 stdin pipe 餵入指令：
  - `touch /dev/df`
  - `touch /data/user_de/0/df.root/dfm0`
  - `exec /data/user_de/0/df.root/bootstrap`
- `ExploitRunner.java` 新增 `--native-lib-dir` 參數，讓 `libdfroot.so` 能定位同目錄的 `libcve20200041.so`（APK 只會把 `lib*.so` 解壓到 `nativeLibraryDir`，因此 helper 以 `libcve20200041.so` 命名）。
- fallback 模式輪詢時間由 10 秒延長為 45 秒（CVE helper + bootstrap + apd 流程較久），並在結束時 `stop_pixel3_fallback()` 回收子行程。
- helper 的 stdout/stderr 重導向到 `/data/user_de/0/df.root/df_pixel3.log`，避免 apd/am 子行程繼承 App 的輸出 pipe。

### 3.2 Android 10 相容性

- `app/build.gradle.kts`：`minSdk` 由 31 下調為 29（原 APK 在 Android 10 無法安裝）。App 使用的 API（IpSecManager 28、device-protected storage 24、MediaStore.Downloads 29）在 29 都可用。
- `exp.c`：`crash_dump64` 在 Android 10 位於 `/system/bin/crash_dump64`（Android 12+ 才搬到 ART apex）。`kCrashDump` 改為執行時檢查路徑，找不到 apex 路徑就退回 `/system/bin/crash_dump64`。
- `exp.c`：marker 檔案由 `/dev/dfm*` 改為 App 的 device-protected 目錄 `/data/user_de/0/df.root/dfm*`（與 LKM/bootstrap 寫入位置一致）。
- `exp.c`：每次執行前呼叫 `clear_stale_markers()` 刪除上一輪殘留的 `dfm*`／`df_pixel3.log`／`df_apd_result.txt`，避免舊的 `dfm6` 讓輪詢誤判成功。`/dev` 的 marker 重開機即消失，但 `/data/user_de/0/df.root` 會保留，因此必須清除。
- `bootstrap.c`（先前分支已包含）：載入完 KernelPatch 後呼叫 supercall `0x1113`（`KP_SC_SELINUX_PERMISSIVE`）把 SELinux 設回 permissive，否則 `apd late-load` 把 SELinux 設回 enforcing 後，App 的 `dfm6` 等 marker 寫入會被 SELinux 拒絕。

### 3.3 修正 1：`bootstrap` 執行時 `Permission denied`

症狀（`/data/user_de/0/df.root/df_pixel3.log`）：

```text
[*] Launching privileged shell
/system/bin/sh: <stdin>[4]: /data/user_de/0/df.root/bootstrap: Permission denied
```

原因：`start_pixel3_fallback()` 原先把 `echo -n 'u:r:init:s0' > /proc/self/attr/exec` 一起送進 root shell，但 CVE helper 拿到的 root shell 執行在 `u:r:kernel:s0`，SELinux 政策不允許 `kernel` 域轉換到 `init` 域，導致後續 `exec bootstrap` 失敗。

處理：移除 `attr/exec` 寫入，直接以 `exec /data/user_de/0/df.root/bootstrap` 執行。`bootstrap` 在 `u:r:kernel:s0` 下即可正常執行，`kernelpatch.ko` 與 `apd late-load` 皆可完成。

### 3.4 修正 2：`apd` / `insmod` 被 seccomp `SIGSYS` 擋下（核心卡點）

修正 3.3 後，DirtyFrag 已能出現 `ksud start: SUCCESS` 與 `Manager` 按鈕，但 APatch 首頁顯示「未安裝或未鑒權」，`/proc/modules` 沒有 `kernelpatch`。

logcat / tombstone 顯示：

```text
F DEBUG : pid: 12127, tid: 12127, name: apd  >>> /data/user_de/0/df.root/apd <<<
F DEBUG : signal 31 (SIGSYS), code 1 (SYS_SECCOMP), fault addr --------
F DEBUG : Cause: seccomp prevented call to disallowed arm64 system call 105
```

dmesg：

```text
dfroot bootstrap: kp_rc=-1 late_rc=-1 timed_out=0 jailbreak=1 sc_ret=-1 is_apd=1
```

原因：arm64 syscall 105 是 `init_module`。DirtyFrag App 執行在 `untrusted_app` 域，Android 的 `untrusted_app` seccomp filter 禁止 `init_module`；`fork`/`exec` 出來的 `apd` 與 `insmod` 繼承同一份 filter，因此在真正載入 `kernelpatch.ko` 前就被核心以 `SIGSYS` 殺掉。

處理：修改 CVE-2020-0041 helper（`app/src/main/jni/cve-2020-0041/src/exploit.c`），在 `patch_task_cred()` 提權後新增 `disable_seccomp(current)`：

- 清除 `current` 的 `thread_info.flags` 的 `TIF_SECCOMP` bit（bit 11）。
- 把 `current->seccomp.mode` 設為 0、`current->seccomp.filter` 設為 NULL，避免 `__secure_computing()` 在 mode 0 時觸發 `BUG()`。
- 依 Pixel 3 4.9.185 kernel 設定推算 offset（`CONFIG_THREAD_INFO_IN_TASK=y`）：
  - `task_struct.thread_info` 位於 `0x0`（`flags` 位於 `0x0`）
  - `task_struct.seccomp` 位於 `0x8f0`

之後 `apd late-load` 與 `insmod` 不再被 seccomp 攔截，`kernelpatch.ko` 正常載入（`dfm_kp_ok` 建立）。

### 3.5 Pixel 3 4.9.185 模組

- `lkm` submodule：已包含 Pixel 3 4.9.185 的 `dfroot` LKM 與 `devices/pixel3/` 設定/Module.symvers，編譯產物為 `app/src/main/jni/ko/dfroot-android10-pixel3-4.9.185.ko`（由 `.gitignore` 忽略，建置時內嵌進 `libdfroot.so`）。
- `kernelpatch` submodule：已包含 `devices/pixel3/` 設定與 `kernel-4.9/pixel3-4.9.185/patches/0004-pixel3-4.9-cfi-runtime.patch`，產出 `pixel3-4.9.185-g15c0389f9d0d-kernelpatch.so` 放進 `app/src/main/jniLibs/arm64-v8a/`。
  - `ExploitRunner.java` 依 `os.version` 自動挑選 `*-kernelpatch.so`，將符合的模組 stage 成 `/data/user_de/0/df.root/kernelpatch.ko`。

### 3.6 修改歷程時間線

| 時間 | 事件 |
| --- | --- |
| 16:10 | 同步 submodule，放入 Pixel 3 的 `dfroot` LKM 與 `pixel3-4.9.185-...kernelpatch.so`，修改 `ko_select.h` / `CMakeLists.txt` / `ExploitRunner.java` / `exp.c` |
| 16:57 | 重建 `libdfroot.so`、`dirtyfrag.apk`（加入 4.9 fallback） |
| 17:03 | 第一次實機測試：`ksud start: SUCCESS`、按鈕變 `Manager`，但 APatch 顯示未安裝；log 顯示 `apd` 被 seccomp `SIGSYS` 殺掉 |
| 17:00–17:01 | 修改 helper 原始碼加入 `disable_seccomp()`，重新編譯 `libcve20200041.so` 並重建 APK |
| 17:11 | Pixel 3 重開機後再次測試：因殘留舊版 helper，修正未生效（見第 7 節注意事項） |
| 17:12 | `adb uninstall df.root` + 重新安裝新 APK，確認 APK 內 `libcve20200041.so` 為新版（42760 bytes） |
| 17:14 | 重新執行完整流程：`kernelpatch` 載入成功、APatch 顯示越獄模式 |
| 17:21 | 將 CVE-2020-0041 原始碼與建置腳本整理進 `app/src/main/jni/cve-2020-0041/`，重建確認可重現 |

---

## 4. 檔案位置

### 4.1 DirtyFrag 目錄內（已修改）

| 檔案 | 修改內容 |
| --- | --- |
| `app/build.gradle.kts` | `minSdk` 31 → 29（Pixel 3 / Android 10） |
| `app/src/main/java/df/root/ExploitRunner.java` | 傳入 `--native-lib-dir` 給 `libdfroot.so`，讓 fallback 可定位 `libcve20200041.so` |
| `app/src/main/jni/CMakeLists.txt` | 將 `ko/dfroot-android10-pixel3-4.9.185.ko` 加入 `KO_FILES` 依賴 |
| `app/src/main/jni/exp.c` | 4.9 fallback 分派、`start_pixel3_fallback()`、`stop_pixel3_fallback()`、`clear_stale_markers()`、`crash_dump64` 路徑相容、marker 改為 `/data/user_de/0/df.root`、fallback 45 秒輪詢 |
| `app/src/main/jni/ko_select.h` | 加入 4.9.185 KO 映像表項目與 `dfroot_ko_10_4_9_*` 宣告 |
| `tests/ko_select_test.c` | 加入 Pixel 3 `4.9.185` 選模組測試案例 |
| `.gitignore` | 新增 helper 建置產物忽略規則 |

### 4.2 DirtyFrag 目錄內（新增）

| 檔案／路徑 | 說明 |
| --- | --- |
| `app/src/main/jniLibs/arm64-v8a/libcve20200041.so` | CVE-2020-0041 helper 執行檔（含 `disable_seccomp()` 修正，未 strip 52584 bytes；APK 打包時 strip 為 42760 bytes） |
| `app/src/main/jniLibs/arm64-v8a/pixel3-4.9.185-g15c0389f9d0d-kernelpatch.so` | Pixel 3 4.9.185 的 KernelPatch LKM（APatch 使用） |
| `app/src/main/jni/ko/dfroot-android10-pixel3-4.9.185.ko` | Pixel 3 的 `dfroot` LKM（由 submodule 編譯，`.gitignore` 忽略，建置時 `incbin` 嵌入 `libdfroot.so`） |
| `app/src/main/jni/cve-2020-0041/` | CVE-2020-0041 helper 原始碼與建置腳本（見下） |
| `app/src/main/jni/cve-2020-0041/src/exploit.c` | 主程式，含 `disable_seccomp()` 修正 |
| `app/src/main/jni/cve-2020-0041/include/`、`src/` 其餘檔案 | 原始 PoC 原始碼與標頭 |
| `app/src/main/jni/cve-2020-0041/README.md` | 原始說明 + DirtyFrag 整合與 seccomp offset 註記 |
| `app/src/main/jni/cve-2020-0041/Android.mk`、`Application.mk` | 原始 NDK 建置檔 |
| `app/src/main/jni/cve-2020-0041/build.sh` | 以 NDK 編譯 helper 並安裝到 `app/src/main/jniLibs/arm64-v8a/libcve20200041.so` |
| `docs/pixel3-blueline-fix-report.md` | 本文件 |

### 4.3 Submodule 狀態

| Submodule | 狀態 |
| --- | --- |
| `kernelpatch` | 乾淨，HEAD `7fdb545`；已含 `kernel-4.9/pixel3-4.9.185/` patches 與 `devices/pixel3/` |
| `lkm` | 無原始碼修改；僅有編譯產物未追蹤（`dfroot.ko`、`*.o`、`*.cmd` 等） |
| `lkm/devices/pixel3/` | Pixel 3 4.9.185 設定、Module.symvers、vermagic |

### 4.4 建置產物與暫存路徑

| 路徑 | 說明 |
| --- | --- |
| `app/build/outputs/apk/debug/dirtyfrag.apk` | 本次建置的 debug APK |
| `/tmp/dfbuild/` | 建置期間的暫存工具鏈、原始碼與 log（未進專案） |
| `/tmp/dfbuild/ndk/android-ndk-r21e` | 編譯 helper 用的 NDK |
| `/tmp/dfbuild/pixel3-kernel`、`/tmp/dfbuild/pixel3-out` | Pixel 3 4.9.185 核心原始碼與設定（計算 offset 用） |
| `/tmp/dfbuild/apatch_softstart.png` | APatch 越獄模式截圖（驗證用） |

### 4.5 裝置端路徑

| 路徑 | 說明 |
| --- | --- |
| `/data/user_de/0/df.root/bootstrap` | DirtyFrag 從 `libbootstrap.so` stage 的 bootstrap |
| `/data/user_de/0/df.root/apd` | 從 APatch APK 取得的 `apd` |
| `/data/user_de/0/df.root/kernelpatch.ko` | 從 `pixel3-4.9.185-g15c0389f9d0d-kernelpatch.so` stage 的 LKM |
| `/data/user_de/0/df.root/dfm*`、`df_apd_result.txt` | 流程 marker 與結果 |
| `/data/user_de/0/df.root/df_pixel3.log` | CVE helper 的 stdout/stderr |
| `/data/user_de/0/df.root/df_kp_*.txt` | bootstrap 擷取的 dmesg 快照 |

---

## 5. 驗證結果

### 5.1 DirtyFrag 流程（2026-12-22 17:14，裝置 `8B1X1202E`）

Marker 輪詢結果：

```text
t=16s markers=[df_pixel3.log dfm0 dfm1 dfm2 dfm_boot_ok dfm_ksud_ok dfm_target_ok]
t=18s markers=[... dfm3 dfm5 dfm_kp_ok ...]
t=20s markers=[df_apd_result.txt ... dfm6 dfm_kp_ok ...]
```

logcat 關鍵片段：

```text
17:14:27.409 I/dfroot  ( 6909): libc++: loading custom module
17:14:27.432 I/dfroot  ( 6909): kernel module: launching bootstrap
17:14:27.483 I/dfroot  ( 6909): bootstrap: loading app preferences file
17:14:27.567 I/dfroot  ( 6909): bootstrap: starting SU daemon
17:14:29.305 I/APatchD (10398): apd::cli: command: LateLoad { module: Some("/data/user_de/0/df.root/kernelpatch.ko"), ... package_name: Some("me.bmax.apatch") }
17:14:29.632 I/APatchD (10398): apd::late_load: SELinux set to enforcing
17:14:29.643 I/dfroot  ( 6909): ksud start: SUCCESS
```

dmesg 關鍵片段：

```text
kernelpatch-lkm: selinux_enforcing cleared (permissive)
dfroot bootstrap: kp_rc=0 late_rc=0 timed_out=0 jailbreak=1 sc_ret=0 is_apd=1
```

### 5.2 核心模組與 SELinux

```text
$ adb shell cat /proc/modules | grep kernelpatch
kernelpatch 139264 0 - Live 0x0000000000000000 (O)

$ adb shell getenforce
Permissive
```

`/sys/module/kernelpatch` 存在，`/data/user_de/0/df.root/dfm_kp_ok` 存在，無 `dfm_kp_fail`。

### 5.3 DirtyFrag UI

`uiautomator dump` 擷取到的按鈕：

```text
Rooted   | android.widget.Button   | [280,1797][612,1949]
Manager  | android.widget.TextView | [708,1844][872,1901]
```

### 5.4 APatch（點擊 `Manager` 後）

目前 Activity：`me.bmax.apatch/.ui.MainActivity`，首頁文字：

```text
越獄模式
在未修補的核心上載入 KernelPatch 模組。該模式下不允許修補。
軟重啟
KernelPatch 版本 0.13.9
可執行 SU 路徑 /system/bin/kp
APatch 版本 11282
裝置 Google Pixel 3
核心版本 4.9.185-g15c0389f9d0d-ab6076840
```

截圖：`/tmp/dfbuild/apatch_softstart.png`（1080×2160 PNG）。

### 5.5 重現性檢查

- 以新加入的 `app/src/main/jni/cve-2020-0041/build.sh` 重新編譯，產物與 `app/src/main/jniLibs/arm64-v8a/libcve20200041.so` 的 SHA-256 前綴一致：`2dcd97c25c7f60ddb52e`；APK 打包時會再 strip 為 42760 bytes（SHA-256 前綴 `41bc61f774a66e6e`）。
- `./gradlew assembleDebug --offline` 成功（BUILD SUCCESSFUL）。
- 全新安裝的 APK 內 `libcve20200041.so`（42760 bytes，SHA-256 前綴 `41bc61f774a66e6e`）與 `libdfroot.so` 與建置產物一致。

---

## 6. 建置與測試方式

重建 helper（需要 Android NDK r21e 或相容 NDK）：

```sh
cd /Users/skpackage/Documents/Github/DirtyFrag
NDK=/path/to/android-ndk-r21e ./app/src/main/jni/cve-2020-0041/build.sh
./gradlew assembleDebug --offline
```

安裝與測試（Pixel 3 / `8B1X1202E`）：

```sh
adb -s 8B1X1202E uninstall df.root
adb -s 8B1X1202E install app/build/outputs/apk/debug/dirtyfrag.apk
adb -s 8B1X1202E shell monkey -p df.root -c android.intent.category.LAUNCHER 1
# 在畫面選擇 SU Manager = APatch (me.bmax.apatch)，按 Run exploit 並確認
# 確認 /data/user_de/0/df.root/dfm6、dfm_kp_ok 出現
# 按右下方 Manager → APatch 顯示越獄模式
```

---

## 7. 注意事項

1. **更換 native library 後務必確認實際安裝的版本**：本次曾遇到 `adb install -r` 回報 `Success`，但裝置上 APK 內仍是舊版 `libcve20200041.so`（37176 bytes）。以 `adb uninstall df.root` 再安裝即可。可用下列方式檢查已安裝 APK 內的 `.so` 大小／雜湊：
   ```sh
   adb pull "$(adb shell pm path df.root | sed 's/package://' | tr -d '\r')" /tmp/installed.apk
   unzip -l /tmp/installed.apk | grep libcve20200041
   ```
2. **重開機後 ADB 需重新授權**：Pixel 3 重開機後 USB 偵錯授權會失效，需解鎖螢幕按允許。
3. **重開機後 marker 殘留**：`/data/user_de/0/df.root/dfm*` 會跨重開機保留，已由 `clear_stale_markers()` 在每次執行前清除。
4. **提交狀態**：所有變更已提交至 `DirtyFrag` 的 `kernel_5.4_support` 分支；`kernelpatch` 與 `lkm` submodule 已同步至遠端記錄的 commit，未修改 submodule 內容。
5. **APatch 重啟後狀態**：目前 KernelPatch 是透過 `apd late-load` 軟載入（未修改 boot image）；裝置重開機後需再次執行 DirtyFrag 才會重新載入，APatch 的「軟重啟」可在不重新開機的情況下套用 APatch 變更。

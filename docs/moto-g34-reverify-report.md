# DirtyFrag Moto G34（fogos / Android 14 / Kernel 5.4.274）重新克隆後重編模組與軟啟動驗證紀錄

日期：2026-12-23

## 1. 目標與裝置環境

目標：在重新 clone 的 `DirtyFrag`（分支 `kernel_5_4_support`）上，完整重現 Pixel 3 的驗證流程，於 Motorola Moto G34 上達成：

1. DirtyFrag 執行成功並出現 `ksud start: SUCCESS`（`/data/user_de/0/df.root/dfm6` 建立）。
2. DirtyFrag 右下角按鈕由 `Run exploit` 變成 `Rooted`，並出現 **`Manager`** 按鈕。
3. 點擊 `Manager` 後開啟 APatch（`me.bmax.apatch`）。
4. APatch 首頁顯示 KernelPatch 已軟載入（**越獄模式**／**軟重啟**）。
5. `adb shell su -c id` 切換為 `uid=0(root)`。

實機環境：

| 項目 | 值 |
| --- | --- |
| Device | Motorola moto g34 5G（`fogos`），序號 `ZY32K37V77` |
| Build | `U1UGS34.23-82-4-6`（Android 14 / API 34） |
| Kernel | `5.4.274-moto-00501-g81277149b75b`（aarch64） |
| Kernel 設定 | `CONFIG_LTO_CLANG=y`、`CONFIG_THINLTO=y`、`CONFIG_CFI_CLANG=y`、`CONFIG_CFI_CLANG_SHADOW=y`、`CONFIG_SECURITY_SELINUX_DEVELOP=y` |
| SELinux | 初始 `Enforcing` |
| APatch | `me.bmax.apatch`，APatch 版本 `v64fb98e (11309)`、KernelPatch 版本 `0.13.9` |
| DirtyFrag APK | `versionName=1.19`、`versionCode=36`、`minSdk=29`、`targetSdk=37`，842,199 bytes |

專案來源：`git@github.com:cybernhl/DirtyFrag.git`，分支 `kernel_5_4_support`（HEAD `fbaa118`），已同步 `kernelpatch`（`29f5444`）、`lkm`（`e17313a`）兩個 submodule。

---

## 2. 最終成果摘要

| 驗證項目 | 結果 |
| --- | --- |
| 重新編譯 Moto G34 `dfroot.ko` | 成功（Clang 11.0.2、CFI + ThinLTO、`__versions` CRC 0 mismatch） |
| `libdfroot.so` 內嵌模組 | 已更新為正確的 `5.4.274-moto-00501-g81277149b75b` 版本 |
| `ksud start: SUCCESS` | 成功，`dfm0`～`dfm6`、`dfm_kp_ok`、`dfm_ksud_ok` 全數建立 |
| `kernelpatch.ko` 載入 | 成功，`/proc/modules` 顯示 `kernelpatch 102400 0 - Live (O)` |
| DirtyFrag 按鈕 | `Rooted` + `Manager` |
| 點擊 `Manager` | 成功開啟 `me.bmax.apatch/.ui.MainActivity` |
| APatch 首頁 | 顯示「越獄模式」，提供「軟重啟」按鈕、KernelPatch `0.13.9`、SU 路徑 `/system/bin/us` |
| Root 驗證 | `adb shell id` 為 `uid=2000(shell)`；`su -c id`、`/system/bin/us -c id`、`/system/bin/kp -c id` 皆為 `uid=0(root)` |
| Source code 修改 | 無需修改（前次 5.4 修正已包含在 remote） |

---

## 3. 問題分析與處理歷程

### 3.1 重新 clone 後的依賴缺口

`app/src/main/jni/ko/*.ko` 與 `app/keystore.jks` 都在 `.gitignore` 內，全新 clone 缺少以下項目：

| 缺少項目 | 影響 | 處理 |
| --- | --- | --- |
| `app/src/main/jni/ko/` 5 個 Moto／sunstone `.ko` | CMake/ninja 找不到相依檔案而停止建置 | 自舊工作目錄 `../DirtyFrag_fine` 複製 |
| `app/keystore.jks` | `validateSigningDebug` 失敗 | 自 `../DirtyFrag_fine/app/keystore.jks` 複製 |
| `local.properties` | Gradle 找不到 SDK | 以 `ANDROID_HOME=/Users/skpackage/Library/Android/sdk` 環境變數取代 |

`./gradlew assembleDebug` 可正常建置並產出 `dirtyfrag.apk`。

### 3.2 首次實機執行：模組載入後 kernel panic / 裝置重開機

12:25 第一次安裝並執行（已選 SU Manager = APatch）後，logcat 停在：

```text
12-23 12:25:04.318 I/dfroot  (10144): patched 14496 bytes to /vendor/lib64/libstagefrighthw.so+0x0
12-23 12:25:04.320 I/dfroot  (10144): Found: hook=0x1877c shellcode=0x3ec78 len=464
12-23 12:25:04.323 I/dfroot  (10144): patched 16 bytes to /system/lib64/libbase.so+0x18770
12-23 12:25:04.824 I/dfroot  (10144): === init  ===
12-23 12:25:04.824 I/dfroot  (10144): Triggering hook...
12-23 12:25:05.831 I/dfroot  (10144): libc++: loading custom module
```

之後 ADB 斷線（`ADB DISCONNECTED at 6s`），裝置重新開機（重開後重新授權 ADB）。

### 3.3 根本原因：`dfroot-android14-motog34-5.4.274.ko` 是錯誤的模組

逐一檢查 `app/src/main/jni/ko/*.ko` 的 vermagic：

```text
dfroot-android14-motog34-5.4.274.ko   14496 bytes   vermagic=5.10.252-dirty ...
dfroot-android14-motog34-5.4.254-00509.ko 14496 bytes vermagic=5.10.252-dirty ...
dfroot-android14-motog34-5.4.254-00513.ko 14496 bytes vermagic=5.10.252-dirty ...
dfroot-android14-motog34-5.4.249-00499.ko 14496 bytes vermagic=5.10.252-dirty ...
```

- 這些檔案（含舊備份 `DirtyFrag_fine`、`DirtyFrag_能見軟重啟.zip`、`DirtyFrag_pixel.zip`）全部都是 14,496 bytes 的 `5.10.252-dirty` 版本，與 Moto 的 `5.4.274-moto-00501-g81277149b75b` 不符。
- 重開機驗證：`dfroot.ko` 以 `incbin` 內嵌在 `libdfroot.so`，`exp.c` 把它覆寫進 `/vendor/lib64/libstagefrighthw.so` 再由 `libc++` 載入；vermagic 與 kernel 不符時模組載入失敗，在 Clang CFI kernel 上引發 panic。
- 舊備份與 zip 內均找不到正確的 Moto 5.4.274 `.ko`，因此必須重新編譯。
- 遠端 `kernelpatch` binary `moto-g34-5.4.274-00501-kernelpatch.so`（SHA-256 `f4aee892...`）已含前次 0005 修正，本身可正常使用，不需重建。

### 3.4 重新編譯 Moto G34 `dfroot.ko`

使用與裝置核心一致的 Android Clang 11.0.2 與 Motorola `kernel-msm` 5.4.274 原始碼：

1. 下載 AOSP Clang 11.0.2（`clang-r383902b1`，tag `android-11.0.0_r48`）到 `/tmp/dfbuild/clang-r383902b1-darwin`。
2. 淺層 clone Motorola `kernel-msm` 5.4 原始碼（commit `e76be71acd1874090dd2c4ff0cc6d2c39c13fc56`，`SUBLEVEL = 274`）到 `/tmp/dfbuild/motorola-kernel`。
3. 以裝置設定檔 `lkm/devices/moto-g34/5.4.274-moto-00501-g81277149b75b/fogos-5.4.274-config` 作為 `.config`，設定 `CONFIG_LOCALVERSION="-moto-00501-g81277149b75b"` 並關閉 `LOCALVERSION_AUTO`。
4. 為讓 kbuild host 工具在 macOS 編譯：
   - 補上相容的 `elf.h` 到 `/tmp/dfbuild/hostinc/elf.h`（補齊 `modpost` 需要的 `SHN_*`、`SHT_SYMTAB_SHNDX`、`SHF_*`、`EM_*`、`R_*` 與 `ELF*_R_INFO` 等定義）。
   - 停用 `scripts/Makefile` 中非必要 host 目標（`sortextable`、`extract-cert`、`scripts/selinux`）。
   - 修正 `scripts/mod/file2alias.c` 的 `uuid_t` 與 macOS 標頭衝突，並 stub `do_tee_entry`。
5. 以 `/tmp/dfbuild/kbuild.sh`（`ARCH=arm64 LLVM=1 LLVM_IAS=1`、`/opt/homebrew/bin/gmake`）執行 `olddefconfig`、`modules_prepare`，放入裝置 `Module.symvers` 後編譯 `MODPOST 1 modules`。
6. 以 `llvm-objcopy --strip-unneeded` 移除 `.comment`、`.note.*`、`.BTF*`、`.llvm_addrsig` 等 section。

### 3.5 模組驗證

```text
vermagic=5.4.274-moto-00501-g81277149b75b SMP preempt mod_unload modversions aarch64
__cfi_check / __cfi_check_fail / init_module.cfi_jt / cleanup_module.cfi_jt 存在
__versions 7 個符號 CRC 與裝置 Module.symvers 比對：mismatches []
```

- 產出：`lkm/dfroot.ko`（strip 後 12,536 bytes，SHA-256 `10fd52dda8e2635f54b304d75c6fd7a48154f39a7f55ae0b59897f3eb4e9a2ed`）。
- 複製到 `app/src/main/jni/ko/dfroot-android14-motog34-5.4.274.ko`。
- 重新建置 APK，確認 `libdfroot.so` 內嵌 `vermagic=5.4.274-moto-00501-g81277149b75b`。
- `adb uninstall df.root`（避免舊 native library 殘留）後重新安裝 `dirtyfrag.apk`（842,199 bytes，SHA-256 `e4a5a97e...`）。

### 3.6 修改歷程時間線（2026-12-23）

| 時間 | 事件 |
| --- | --- |
| 12:10 | 重新 clone `DirtyFrag`（`kernel_5_4_support`，`fbaa118`），同步 submodule |
| 12:24 | 複製缺少的 5 個 `.ko` 與 `keystore.jks`，首次建置 APK 成功並安裝 |
| 12:25 | 選擇 APatch 後執行 exploit：logcat 停在 `libc++: loading custom module`，裝置 panic 重開機 |
| 12:27–12:28 | 檢查所有 `.ko` 的 vermagic，確認 Moto 5.4.274 檔案實為 `5.10.252-dirty`；搜尋舊備份/zip 無正確版本 |
| 12:29–12:33 | 下載 Clang 11.0.2 與 Motorola 5.4.274 原始碼，patch host kbuild 工具，重新編譯 `dfroot.ko` 並驗證 CFI/CRC |
| 12:33 | 替換 `app/src/main/jni/ko/dfroot-android14-motog34-5.4.274.ko`，重建 APK，uninstall + 重新安裝 |
| 12:34 | 重新執行 exploit：6 秒內建立 `dfm6`、`ksud start: SUCCESS`，按鈕變 `Rooted`+`Manager`，開啟 APatch 顯示「越獄模式」，`su -c id` 為 `uid=0(root)` |

---

## 4. 檔案位置

### 4.1 DirtyFrag 目錄內（已更新／已還原）

| 檔案 | 說明 |
| --- | --- |
| `app/src/main/jni/ko/dfroot-android14-motog34-5.4.274.ko` | 重新編譯的正確 Moto 5.4.274 模組（12,536 bytes，`.gitignore` 忽略） |
| `app/src/main/jni/ko/dfroot-android14-motog34-5.4.254-00509.ko`、`-5.4.254-00513.ko`、`-5.4.249-00499.ko`、`dfroot-android13-sunstone-5.4.233.ko` | 自舊備份複製，供 CMake 建置相依（`.gitignore` 忽略） |
| `app/src/main/jni/ko/dfroot-android10-pixel3-4.9.185.ko` | Pixel 3 模組，自舊備份複製（`.gitignore` 忽略） |
| `app/keystore.jks` | debug 簽章用 keystore，自舊備份複製（`.gitignore` 忽略） |
| `app/build/outputs/apk/debug/dirtyfrag.apk` | 本次建置的 APK（842,199 bytes） |
| `docs/moto-g34-reverify-report.md` | 本文件 |

> 主專案與 `lkm` 原始碼無修改；`lkm/` 內僅有本次編譯產生的未追蹤檔案（`dfroot.ko`、`*.o`、`*.cmd`、`Module.symvers` 等）。

### 4.2 建置環境與暫存路徑

| 路徑 | 說明 |
| --- | --- |
| `/tmp/dfbuild/clang-r383902b1-darwin` | AOSP Clang 11.0.2（macOS host） |
| `/tmp/dfbuild/motorola-kernel` | Motorola `kernel-msm` 5.4.274 原始碼（`e76be71...`） |
| `/tmp/dfbuild/motorola-out` | 核心 `.config`、`modules_prepare` 與 `Module.symvers` 輸出目錄 |
| `/tmp/dfbuild/hostinc/elf.h` | macOS host kbuild 相容 `elf.h` |
| `/tmp/dfbuild/kbuild.sh` | 編譯 wrapper（`ARCH=arm64 LLVM=1 LLVM_IAS=1`） |
| `/tmp/dfbuild/moto_run2_logcat.txt` | 成功執行的完整 logcat |
| `/tmp/dfbuild/moto_apatch_softstart.png` | APatch 越獄模式截圖 |

### 4.3 裝置端路徑

| 路徑 | 說明 |
| --- | --- |
| `/data/user_de/0/df.root/bootstrap`、`apd`、`kernelpatch.ko` | DirtyFrag stage 的執行檔與 KernelPatch LKM |
| `/data/user_de/0/df.root/dfm0`～`dfm6`、`dfm_boot_ok`、`dfm_target_ok`、`dfm_kp_ok`、`dfm_ksud_ok` | 流程 marker（全部存在） |
| `/data/user_de/0/df.root/df_apd_result.txt` | `kp_rc=0 late_rc=0 timed_out=0 jailbreak=1 sc_permissive_ret=0 is_apd=1` |
| `/data/user_de/0/df.root/df_kp_*.txt`、`kp_trace.txt` | bootstrap / KernelPatch 診斷輸出 |

---

## 5. 驗證結果

### 5.1 DirtyFrag 流程（2026-12-23 12:34，裝置 `ZY32K37V77`）

Marker 輪詢：

```text
t=2s  markers=[]
t=4s  markers=[dfm0 dfm1 dfm2 dfm3 dfm5 dfm_boot_ok dfm_kp_ok dfm_ksud_ok dfm_target_ok]
t=6s  markers=[df_apd_result.txt dfm0 dfm1 dfm2 dfm3 dfm5 dfm6 dfm_boot_ok dfm_kp_ok dfm_ksud_ok dfm_target_ok]
REACHED dfm6 at t=6s
```

logcat 關鍵片段：

```text
12-23 12:34:09.791 I/dfroot  (13001): Kernel 5.4 android14 -> Using KMI: android14-5.4
12-23 12:34:09.792 I/dfroot  (13001): patch: /vendor/lib64/libstagefrighthw.so <- dfroot.ko (12544 bytes)
12-23 12:34:10.812 I/dfroot  (13001): patched 12544 bytes to /vendor/lib64/libstagefrighthw.so+0x0
12-23 12:34:12.336 I/dfroot  (13001): libc++: loading custom module
12-23 12:34:12.556 I/dfroot  (13001): kernel module: launching bootstrap
12-23 12:34:12.639 I/dfroot  (13001): bootstrap: loading app preferences file
12-23 12:34:12.650 I/dfroot  (13001): bootstrap: cloning zygote env
12-23 12:34:12.681 I/dfroot  (13001): bootstrap: setting partitions ro
12-23 12:34:12.682 I/dfroot  (13001): bootstrap: starting SU daemon
12-23 12:34:13.898 I/APatchD (15107): apd::cli: command: LateLoad { module: Some("/data/user_de/0/df.root/kernelpatch.ko"), kmi: None, magica: None, post_magica: false, package_name: Some("me.bmax.apatch") }
12-23 12:34:13.905 I/APatchD (15109): apd::late_load: kernelpatch module already loaded, skip loading
12-23 12:34:13.914 I/dfroot  (13001): ksud start: SUCCESS
12-23 12:34:14.104 I/APatchD (15109): apd::late_load: SELinux set to enforcing
12-23 12:34:14.104 I/APatchD (15109): apd::late_load: restarting manager me.bmax.apatch...
```

### 5.2 核心模組與結果檔

```text
$ adb shell cat /proc/modules | grep kernelpatch
kernelpatch 102400 0 - Live 0x0000000000000000 (O)

$ adb shell run-as df.root cat /data/user_de/0/df.root/df_apd_result.txt
kp_rc=0 late_rc=0 timed_out=0 jailbreak=1 sc_permissive_ret=0 is_apd=1
```

### 5.3 DirtyFrag UI

`uiautomator dump` 擷取到的按鈕：

```text
Rooted   | android.widget.Button   | [187,1362][408,1463]
Manager  | android.widget.TextView | [472,1393][581,1431]
```

### 5.4 APatch（點擊 `Manager` 後）

目前 Activity：`me.bmax.apatch/.ui.MainActivity`，首頁文字：

```text
核心修補
越獄模式
在未修補的核心上載入 KernelPatch 模組。該模式下不允許修補。
軟重啟
Android 修補：尚未安裝
KernelPatch 版本：0.13.9
可執行 SU 路徑：/system/bin/us
裝置：Motorola moto g34 5G
核心版本：5.4.274-moto-00501-g81277149b75b
系統版本：14 (API 34)
指紋：motorola/fogos_gn/fogos:14/U1UGS34.23-82-4-6/e2de7a-25076f:user/release-keys
SELinux 狀態：強制執行
```

截圖：`/tmp/dfbuild/moto_apatch_softstart.png`。

### 5.5 Root 驗證

```text
$ adb shell id
uid=2000(shell) gid=2000(shell) ... context=u:r:shell:s0

$ adb shell su -c id
uid=0(root) gid=0(root) groups=0(root),1004(input),1007(log),1011(adb),1015(sdcard_rw),1028(sdcard_r),1078(ext_data_rw),1079(ext_obb_rw),3001(net_bt_admin),3002(net_bt),3003(inet),3006(net_bw_stats),3009(readproc),3011(uhid),3012(readtracefs) context=u:r:magisk:s0

$ adb shell /system/bin/us -c id   -> uid=0(root) ... context=u:r:magisk:s0
$ adb shell /system/bin/kp -c id   -> uid=0(root) ... context=u:r:magisk:s0
```

---

## 6. 建置與重現方式

### 6.1 重新編譯 `dfroot.ko`（Moto G34 5.4.274，macOS host）

```bash
# 1) 工具鏈與核心原始碼
mkdir -p /tmp/dfbuild/clang-r383902b1-darwin
curl -fL "https://android.googlesource.com/platform/prebuilts/clang/host/darwin-x86/+archive/refs/tags/android-11.0.0_r48/clang-r383902b1.tar.gz" \
  -o /tmp/dfbuild/clang.tar.gz
tar -xzf /tmp/dfbuild/clang.tar.gz -C /tmp/dfbuild/clang-r383902b1-darwin

mkdir -p /tmp/dfbuild/motorola-kernel && cd /tmp/dfbuild/motorola-kernel
git init -q && git remote add origin https://github.com/MotorolaMobilityLLC/kernel-msm.git
git fetch --depth 1 origin e76be71acd1874090dd2c4ff0cc6d2c39c13fc56
git checkout -q FETCH_HEAD

# 2) .config（使用裝置實際 config 與 LOCALVERSION）
cp /Users/skpackage/Documents/Github/DirtyFrag/lkm/devices/moto-g34/5.4.274-moto-00501-g81277149b75b/fogos-5.4.274-config /tmp/dfbuild/motorola-out/.config
sed -i '' 's/^CONFIG_LOCALVERSION=.*/CONFIG_LOCALVERSION="-moto-00501-g81277149b75b"/; s/^CONFIG_LOCALVERSION_AUTO=y/# CONFIG_LOCALVERSION_AUTO is not set/' /tmp/dfbuild/motorola-out/.config

# 3) host 相容修正（詳見 3.4 節）：
#    /tmp/dfbuild/hostinc/elf.h、scripts/Makefile、scripts/mod/file2alias.c

# 4) modules_prepare + 放入 Module.symvers + 編譯
/tmp/dfbuild/kbuild.sh olddefconfig
/tmp/dfbuild/kbuild.sh -j4 modules_prepare
cp /Users/skpackage/Documents/Github/DirtyFrag/lkm/devices/moto-g34/5.4.274-moto-00501-g81277149b75b/Module.symvers /tmp/dfbuild/motorola-out/Module.symvers
cd /Users/skpackage/Documents/Github/DirtyFrag/lkm
/tmp/dfbuild/kbuild.sh -j4 M=$PWD modules

# 5) strip 並驗證
TC=/tmp/dfbuild/clang-r383902b1-darwin/bin
$TC/llvm-objcopy --strip-unneeded -R .comment -R .note.gnu.property -R .note.Linux -R .note.GNU-stack \
  -R .BTF -R .BTF.base -R .llvm_addrsig -R .hyp.text -R .hyp.bss -R .hyp.rodata \
  -R .hyp.event_ids -R .hyp.patchable_function_entries -R .hyp.data -R .note.gnu.build-id dfroot.ko
$TC/llvm-objcopy --dump-section .modinfo=/tmp/modinfo.bin dfroot.ko && strings /tmp/modinfo.bin | grep vermagic
# 期望：vermagic=5.4.274-moto-00501-g81277149b75b SMP preempt mod_unload modversions aarch64

# 6) 放入專案並重建 APK
cp dfroot.ko ../app/src/main/jni/ko/dfroot-android14-motog34-5.4.274.ko
cd ..
ANDROID_HOME=/Users/skpackage/Library/Android/sdk ./gradlew assembleDebug
```

### 6.2 安裝與實機測試（Moto G34 / `ZY32K37V77`）

```sh
adb -s ZY32K37V77 uninstall df.root
adb -s ZY32K37V77 install app/build/outputs/apk/debug/dirtyfrag.apk
adb -s ZY32K37V77 shell monkey -p df.root -c android.intent.category.LAUNCHER 1
# 1. 點選 SU Manager → APatch（me.bmax.apatch）
# 2. 點 Run exploit 並確認
# 3. 檢查 /data/user_de/0/df.root/dfm6、dfm_kp_ok 是否出現
# 4. 按右下角 Manager → APatch 顯示「越獄模式」與「軟重啟」
# 5. 驗證 root：adb shell su -c id 應為 uid=0(root)
```

---

## 7. 注意事項

1. **`.ko` 不會進版控**：`app/src/main/jni/ko/*.ko` 被 `.gitignore` 忽略，全新 clone 後不會取得任何 `.ko`，且舊備份中的 Moto 5.4.274 檔案是錯誤的 `5.10.252-dirty` 版本。必須以 3.4／6.1 節流程重新編譯，或另行備份本次產出的 `dfroot-android14-motog34-5.4.274.ko`（SHA-256 `10fd52dd...`），否則會再次發生 kernel panic / 重開機。
2. **`app/keystore.jks` 不在版控**：全新 clone 需自備，否則 `validateSigningDebug` 失敗。
3. **更換 native library 後請先 `adb uninstall`**：`adb install -r` 可能沿用舊的 native library；本次以 `adb uninstall df.root` + 重新安裝確保 APK 內為新 `libdfroot.so`。
4. **kernel panic 後 ADB 需重新授權**：Moto 重開機後 USB 偵錯授權失效，需解鎖螢幕重新允許。
5. **`lkm` submodule 內有未追蹤編譯產物**：`dfroot.ko`、`*.o`、`*.cmd`、`Module.symvers` 等為本次建置產生，未提交；原始碼無修改。
6. **APatch 為軟載入狀態**：KernelPatch 由 `bootstrap` 的 `insmod` + `apd late-load` 暫時載入，裝置重開機後需重新執行 DirtyFrag；APatch 的「軟重啟」可在不重新開機的情況下重新套用 APatch 狀態。
7. **APatch 首頁顯示 SELinux 為強制執行**：`apd late-load` 在結束前會把 SELinux 設回 enforcing；`bootstrap` 以 supercall `0x1113`（`KP_SC_SELINUX_PERMISSIVE`）確保後續 marker 可寫入，`df_apd_result.txt` 中 `sc_permissive_ret=0` 即代表該 supercall 成功。

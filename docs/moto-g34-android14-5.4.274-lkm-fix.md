# Moto G34 5G（Android 14 / 5.4.274）dfroot LKM 修正與越獄穩定度驗證紀錄

日期：2026-12-30
對應同裝置前置報告（另一工作區）：`DirtyFrag_moto/docs/moto-g34-fix-report.md`（2026-12-18）

## 1. 目標與裝置環境

目標：將前一隻 Moto G34 5G（Android 15 / `5.4.295-moto-17303`）的流程套用到
這隻 Android 14 的 Moto G34 5G，修正 `dfroot-android14-motog34-5.4.274.ko`
在 `CONFIG_CFI_CLANG=y` 核心上無法載入的問題，完成 APatch 越獄、Zygisk Next /
LSPosed 安裝，並驗證軟重啟與冷開機 autorun 穩定度。

| 項目 | 值 |
| --- | --- |
| Device | Motorola Moto G34 5G（`fogos`），序號 `ZY32K37V77` |
| Build | Android 14，`U1UGS34.23-82-4-6` |
| Kernel | `5.4.274-moto-00501-g81277149b75b`（aarch64） |
| 核心設定 | `CONFIG_LTO_CLANG=y`、`CONFIG_THINLTO=y`、`CONFIG_CFI_CLANG=y` |
| SELinux | `Enforcing` |
| Root | `su -c id` → `uid=0(root)`，context `u:r:magisk:s0` |
| APatch | `me.bmax.apatch`（越獄模式，`/data/adb/apd` 版本 11309） |
| Zygisk Next | `1.5.3-880-22a1bf5-release` |
| LSPosed | `v2.2.3 (7982)`，`lspctl status` → `System server: connected` |

## 2. 遇到的版本問題

1. **v1.19d release APK 內嵌的 LKM 沒有 CFI，在 5.4.274 上載入失敗**：
   - `.github/workflows/build.yml` 的 5.4 LKM 建置步驟以 `sed` 強制關閉
     `CONFIG_LTO_CLANG`、`CONFIG_THINLTO`、`CONFIG_LTO`、`CONFIG_CFI_CLANG`、
     `CONFIG_CFI_PERMISSIVE`（`build.yml` 第 160–164 行）。
   - release APK（`versionCode 38` / `1.19d`）內嵌的
     `dfroot-android14-motog34-5.4.274.ko` 為 CI 產出的 9,616 bytes 版本，
     缺少 `__cfi_check` 與 `.cfi_jt`，與 `CONFIG_CFI_CLANG=y` 核心不符。
   - 實機症狀：`libc++: loading custom module` 後卡住約 10 秒，接著
     `timeout: ERROR - check logcat & dmesg`，未建立 `/dev/df`、無 `dfm*` 標記。
2. **repo 內 HEAD 的 5.4.274 LKM vermagic 與裝置不符**：
   - `app/src/main/jni/ko/dfroot-android14-motog34-5.4.274.ko`（HEAD，12,264 bytes，
     SHA256 `d38e9205210e96d83beeeec6922c5ab59c49388f0468075338a62690d2c1fc23`）
     vermagic 為 `5.4.274-moto-00501-g81277149b75b-g250657e3e4fa-dirty`，
     與裝置 `5.4.274-moto-00501-g81277149b75b` 不符。

## 3. 修改檔案總覽

### DirtyFrag（`kernel_5.4_support` 分支，`origin` = `cybernhl/DirtyFrag`）

| 檔案 | 狀態 | 修改說明 |
| --- | --- | --- |
| `app/src/main/jni/ko/dfroot-android14-motog34-5.4.274.ko` | 修改（二進位） | 換成 Clang 11.0.2 以 CFI + ThinLTO 編譯、vermagic 精確相符的 12,536 bytes LKM |
| `docs/moto-g34-android14-5.4.274-lkm-fix.md` | 新增 | 本修改文檔 |

`lkm`、`kernelpatch` submodule pointer 與 CI workflow 本次未改動。

## 4. LKM 變更內容

### 4.1 來源與建置條件

新 LKM 取自 `DirtyFrag_moto` 工作區中已驗證可用的
`app/src/main/jni/ko/dfroot-android14-motog34-5.4.274.ko`（該檔未在
`DirtyFrag_moto` 中被 git 追蹤，內容與其 `docs/moto-g34-fix-report.md`
所述相符）：

- 工具鏈：AOSP Clang 11.0.2（`r383902b1`）
- 核心原始碼：Motorola `kernel-msm` 5.4（commit `e76be71acd1874090dd2c4ff0cc6d2c39c13fc56`）
- 核心設定：`devices/moto-g34/5.4.274-moto-00501-g81277149b75b/fogos-5.4.274-config`
- 符號表：`lkm/devices/moto-g34/5.4.274-moto-00501-g81277149b75b/Module.symvers`
- 以 `llvm-objcopy --strip-unneeded` 移除 `.comment`、`.note.*`、`.BTF*`、`.llvm_addrsig`

### 4.2 新舊對照

| 項目 | 修改前（HEAD） | 修改後 |
| --- | --- | --- |
| 大小 | 12,264 bytes | 12,536 bytes |
| SHA256 | `d38e9205210e96d83beeeec6922c5ab59c49388f0468075338a62690d2c1fc23` | `10fd52dda8e2635f54b304d75c6fd7a48154f39a7f55ae0b59897f3eb4e9a2ed` |
| vermagic | `5.4.274-moto-00501-g81277149b75b-g250657e3e4fa-dirty` | `5.4.274-moto-00501-g81277149b75b SMP preempt mod_unload modversions aarch64` |
| `__versions` 條目數 | 6 | 7（新增 `memcpy`） |
| CFI metadata | 有（`__cfi_check`、`init_module.cfi_jt`、`cleanup_module.cfi_jt`） | 有（同上） |
| `.rela.rodata.dfroot_init.crash_dump_paths` | 無 | 有 |
| `.rodata` / `.text` / `.init.text` / `.modinfo` | 1589 / 284 / 896 / 161 | 1624 / 264 / 964 / 184 |

### 4.3 `__versions` CRC 對裝置 `Module.symvers`

7/7 全部相符（0 mismatch）：

| Symbol | LKM CRC | Stock CRC | 結果 |
| --- | --- | --- | --- |
| `module_layout` | `0xfe3c41cc` | `0xfe3c41cc` | OK |
| `memcpy` | `0x4829a47e` | `0x4829a47e` | OK |
| `memset` | `0xdcb764ad` | `0xdcb764ad` | OK |
| `printk` | `0xc5850110` | `0xc5850110` | OK |
| `register_kprobe` | `0x3ce77caf` | `0x3ce77caf` | OK |
| `unregister_kprobe` | `0xeb3f8466` | `0xeb3f8466` | OK |
| `snprintf` | `0x656e4a6e` | `0x656e4a6e` | OK |

驗證指令：

```bash
python3 lkm/tools/verify_ko.py \
  app/src/main/jni/ko/dfroot-android14-motog34-5.4.274.ko \
  lkm/devices/moto-g34/5.4.274-moto-00501-g81277149b75b/Module.symvers
```

（輸出的「Key Symbol CRCs」清單固定列 6 個符號；`memcpy` 為第 7 個條目，已另行比對相符。）

### 4.4 測試用 APK 重建

以更新後的 LKM 重新產生 `libdfroot.so` 並打包 debug APK：

```bash
export ANDROID_HOME=/Users/skpackage/Library/Android/sdk
export ANDROID_SDK_ROOT=/Users/skpackage/Library/Android/sdk
./gradlew :app:assembleDebug
```

產出 `/tmp/dirtyfrag-debug-v119d-fixed.apk`（`versionCode 38`、`versionName 1.19d`），
內嵌的 `libdfroot.so` 含有 12,536 bytes CFI LKM。GitHub release 的 v1.19d APK
尚未更新，仍內嵌舊的 9,616 bytes 非 CFI LKM。

## 5. 實機安裝步驟與結果

1. 安裝修正後的 `1.19d` APK，DirtyFrag 設定：
   - SU Manager：`APatch (me.bmax.apatch)`
   - Expert Mode、Autorun、Auto reboot 開啟
   - 清除先前被 `com.google.android.euicc`（SimMissingActivity）重疊視窗攔截的點擊後重試
2. 執行 exploit 成功，`/data/user_de/0/df.root/df_apd_result.txt`：
   `kp_rc=0 late_rc=0 timed_out=0 jailbreak=1 sc_permissive_ret=0 is_apd=1`
3. APatch App 內 AndroidPatch 按下 Install，寫入 `/data/adb/apd`（`apd 11309`）與
   `/data/adb/ap/bin/{busybox,kptools,magiskpolicy,resetprop}`
4. `/data/adb/apd module install <zip>` 安裝模組：
   - Zygisk Next `1.5.3-880-22a1bf5-release`（`rc=0`，`- Done`）
   - LSPosed `v2.2.3 (7982)`（`rc=0`，`- Welcome to LSPosed!`）
5. `/data/adb/apd soft-reboot` 後基準驗證：
   - `znctl status`：`inject_state:1`、`zygote_states:2`、`modules64:1,zygisk_lsposed`、`modules_with_issue:0`
   - `lspctl status`：`System server: connected`
   - `zn-daemon`／`lspd`／`zygote64`／`zygote` 的 `Seccomp` 皆為 `0`

## 6. 穩定度測試結果

測試腳本：`/tmp/moto14_stability_test.sh`，日誌 `/tmp/moto14_stability.log`。

- **Phase A**：`su -c '/data/adb/apd soft-reboot'` → 等 `sys.boot_completed=1` → 驗證 root、
  `znctl status`（`inject_state:1`、`zygote_states:2`、`modules64:1,zygisk_lsposed`、
  `modules_with_issue:0`）、`lspctl status`（`System server: connected`）與 4 個 daemon `Seccomp: 0`。
- **Phase B**：`adb reboot` → 等開機完成、喚醒解鎖 → 等 `BootReceiver` 自動執行 exploit
  並觸發 auto soft-reboot → 再次驗證 root 與 Zygisk/LSPosed。

依使用者指示，測完 3 輪後停止（未跑滿 10 輪）：

| 輪次 | Phase A（軟重啟 + Zygisk/LSPosed） | Phase B（冷開機 + 自動再越獄） |
| --- | --- | --- |
| 1 | PASS（25s） | PASS（110s），核心日誌 `dfroot bootstrap: soft-reboot ctx=u:r:magisk:s0 rc=0` |
| 2 | PASS（29s） | 裝置端 PASS；腳本因 USB 離線記 timeout，重接 USB 後手動驗證：root、Zygisk/LSPosed 正常，`boot_id` 與 `df_rooted_boot_id` 一致，`autorun_attempts=0` |
| 3 | PASS（25s） | 重開機後裝置已自動完成越獄（`su -c id` → `uid=0(root)`）；USB 再次離線，未及再驗 `znctl`／`lspctl` 即依指示停止 |

## 7. 注意事項與後續建議

1. **CI 仍會產出無 CFI 的 5.4 LKM**：`.github/workflows/build.yml`（`build-lkms-5-4`）
   仍把 `CONFIG_CFI_CLANG` / `CONFIG_LTO_CLANG` / `CONFIG_THINLTO` 關掉，
   Moto G34 5.4.274 等 CFI 核心的 release APK 重新建置後仍會內嵌無法載入的 LKM。
   建議修正 workflow（對 CFI 核心保留 CFI/LTO，並加入 `__cfi_check` 檢查），
   重新跑 CI 並發布新 APK。
2. **USB 於冷開機後從 host 匯流排消失**：Round 2、3 的 Phase B 期間 `adb reboot` 後
   `adb devices` 為空、`ioreg` 無 Moto USB 裝置描述；手機本身已正常開機並完成 autorun。
   需手動重新插拔 USB 才能繼續自動化。
3. **裝置殘留設定**：已設 `persist.adb.tcp.port=5555`，但手機 Wi-Fi 為 `192.168.1.187`，
   Mac 為 `192.168.50.14`（不同網段），無線 adb 未連通。
4. **不屬於 repo 的建置產物**：`/tmp/dirtyfrag-debug-v119d-fixed.apk` 與 `/tmp/moto14_stability_test.sh`
   僅為本次測試產物，未納入版本控制。

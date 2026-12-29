# Moto G34 5G（fogos）APatch 越獄自動重啟穩定度修正與 10 輪測試紀錄

日期：2026-12-29

## 1. 目標與裝置環境

目標：修正 Moto G34 在「DirtyFrag 自動越獄 → 自動軟重啟」循環中反覆失敗的問題，並以軟重啟 + 冷開機重新越獄連續 10 輪驗證 root、Zygisk Next 與 LSPosed 的穩定度。

實機環境：

| 項目 | 值 |
| --- | --- |
| Device | Motorola Moto G34 5G（`fogos`），序號 `ZY32KJJFG8` |
| Build | Android 15 |
| Kernel | `5.4.295-moto-17303-g0a798237fb53`（aarch64） |
| SELinux | `Enforcing` |
| Root | `su -c id` → `uid=0(root)`，context `u:r:magisk:s0` |
| APatch | `me.bmax.apatch`（越獄模式，`/data/adb/ap/jailbreak`） |
| Zygisk Next | `1.5.3-880-22a1bf5-release` |
| LSPosed | `/data/adb/modules/zygisk_lsposed`（`lspctl status` → `System server: connected`） |

## 2. 遇到的問題

1. **軟重啟後 autorun 誤計失敗次數並自我停用**：自動軟重啟後 Android 會再次送出 `BOOT_COMPLETED`。APatch 的 mount namespace 隔離讓未提權的 `df.root` 看不到 `/dev/df` 與 `/system/bin/su`，`BootReceiver` 因此誤判尚未 root，持續累加 `autorun_attempts`；3 次後寫入 `autorun_paused=true` 並停用 `BootReceiver`，之後冷開機就不再自動越獄。
2. **冷開機記憶體壓力下 `df.root` 被 LMK 殺掉**：`BootReceiver.onReceive()` 開執行緒後即返回，行程降為 `oom_score_adj 915`，螢幕解鎖觸發的大量 `BOOT_COMPLETED` 造成記憶體壓力，`lmkd` 在 `ExploitRunner` 執行中途終止行程（logcat `am_kill [0, <pid>, df.root, 915, empty]`），越獄中斷。
3. **套件 stopped 狀態**：`am force-stop df.root` 後套件為 `stopped=true`，Android 不派送隱式廣播（含 `BOOT_COMPLETED`），需先啟動一次 App 清除。

## 3. 修改內容

### 3.1 以 kernel boot_id 區分軟重啟與冷開機

`/proc/sys/kernel/random/boot_id` 在框架／zygote 軟重啟（`/data/adb/apd soft-reboot`）期間不變，只有真正電源循環（`adb reboot`）才會改變，且未提權 App 可讀。

- `app/src/main/jni/bootstrap.c`：新增 `write_rooted_boot_id()`，在寫入 `dfm6` 前把當前 boot_id 寫到 `/data/user_de/0/df.root/df_rooted_boot_id`。
- `app/src/main/java/df/root/BootReceiver.java`：新增 `currentBootId()` / `rootedThisBoot()`。`onReceive()` 開頭比對 boot_id，若當前 kernel boot 已越獄，記 log `boot: already rooted this kernel boot - skipping autorun, counter cleared`、清除 attempt 計數後直接返回，不再重跑 exploit，也不會誤觸 crash-loop pause。

### 3.2 前景服務維持行程存活

- 新增 `app/src/main/java/df/root/BootService.java`：極簡前景服務（`specialUse` FGS），持有常駐通知，讓 `df.root` 在 exploit 執行期間不被 LMK 回收。
- `BootReceiver.onReceive()` 在啟動 exploit 執行緒前呼叫 `startForegroundService(BootService)`，執行緒 `finally` 結束後 `stopService()`。
- `app/src/main/AndroidManifest.xml`：加入 `FOREGROUND_SERVICE`、`FOREGROUND_SERVICE_SPECIAL_USE` 權限，並註冊 `.BootService`。

### 3.3 LKM 重建

- `app/src/main/jni/ko/dfroot-android15-motog34-5.4.295.ko`：依 kernelpatch `51dae24`（真機 `fogos` config dump / symvers）重建，大小 10777 → 12536 bytes。

### 3.4 相關 commit

| Commit | 說明 |
| --- | --- |
| `a32ba15` | Stabilize boot autorun across soft reboots on Moto G34 |
| `21a8d55` | Update Moto G34 5.4.295-moto-17303 dfroot LKM with real device config dump |
| `eb86522` | Fix Moto G34 config and symvers file paths for 5.4.254 variants and add moto-g34-17303 target in build.yml |

## 4. 10 輪穩定度測試

測試腳本：`moto_stability_test.sh`（每輪先做 Phase A，再做 Phase B）。

- **Phase A**：`su -c '/data/adb/apd soft-reboot'` → 等待 `sys.boot_completed=1` → 驗證 root、`znctl status`（`inject_state:1`、`zygote_states:2`、`modules64:1,zygisk_lsposed`、`modules_with_issue:0`）、`lspctl status`（`System server: connected`），以及 `zn-daemon`、`lspd`、`zygote64`、`zygote` 的 `Seccomp: 0`。
- **Phase B**：`adb reboot` → 等開機完成後等待約 35 秒讓開機廣播告一段落 → 喚醒並解鎖螢幕 → 等待 `BootReceiver` 自動執行 exploit、觸發 auto soft-reboot → 再次驗證 root 與 Zygisk/LSPosed。

結果：測試時間 13:26:47–13:50:22，共 10 輪，`fails=0`。

| 輪次 | Phase A（軟重啟 + Zygisk） | 耗時 | Phase B（冷開機 + 自動再越獄 + Zygisk） | 耗時 |
| --- | --- | --- | --- | --- |
| 1 | PASS | 26s | PASS | 116s |
| 2 | PASS | 28s | PASS | 109s |
| 3 | PASS | 30s | PASS | 115s |
| 4 | PASS | 24s | PASS | 114s |
| 5 | PASS | 29s | PASS | 118s |
| 6 | PASS | 29s | PASS | 116s |
| 7 | PASS | 23s | PASS | 111s |
| 8 | PASS | 25s | PASS | 108s |
| 9 | PASS | 29s | PASS | 118s |
| 10 | PASS | 24s | PASS | 122s |

每輪 Phase B 的 `bootstrap` 皆成功觸發 auto soft-reboot（`dfroot bootstrap: soft-reboot ctx=u:r:magisk:s0 rc=0`），`autorun_attempts` 維持 `0`，未觸發 crash-loop pause；測試期間未產生新的 kernel panic。

測試結束後裝置狀態：

- `su -c id` → `uid=0(root)`，context `u:r:magisk:s0`，SELinux `Enforcing`
- `znctl status`：`inject_state:1`、`zygote_states:2`、`modules64:1,zygisk_lsposed`、`modules_with_issue:0`
- `lspctl status`：`System server: connected`
- `zn-daemon`／`lspd`／`zygote64`／`zygote` 的 `Seccomp` 全為 `0`
- `/proc/sys/kernel/random/boot_id` 與 `/data/user_de/0/df.root/df_rooted_boot_id` 一致，`dfm6` 存在
- `dfroot.xml`：`autorun_attempts=0`、`autorun_window_start=0`、`auto_soft_reboot=true`、`expert_mode=true`
- `dumpsys package df.root`：`stopped=false`，`enabledComponents` 包含 `df.root.BootReceiver`

## 5. 注意事項

1. **APatch 越獄模式重開機後需重新越獄**：冷開機會使 runtime 載入的 `kernelpatch.ko` 消失，需靠 `BootReceiver` 自動執行 DirtyFrag 或手動開啟 App 再越獄。
2. **不要 `am force-stop df.root`**：會讓套件進入 `stopped=true`，Android 不再派送 `BOOT_COMPLETED`；需先啟動一次 App 清除。
3. **測試使用的軟重啟指令**：本機測試使用 `su -c '/data/adb/apd soft-reboot'`（`rc=0`），軟重啟後 Zygisk 正常注入且 `Seccomp` 維持 `0`（未特別測試 APatch App 內建按鈕）。
4. **自動化條件**：需 `expert_mode=true`、`switchBootStart`（`BootReceiver` 元件）啟用、`auto_soft_reboot=true`，且不能被 crash-loop pause 卡住。

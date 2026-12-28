# 小米 sunstone 越獄模式 APatch 軟重啟後 Zygisk Next 未啟動：根因診斷

日期：2026-12-28

相關文件：[APatch 越獄模式安裝 Zygisk Next 操作紀錄](./xiaomi-sunstone-apatch-zygisk-next-install.md)

## 1. 問題描述

手機完整重開機後，用 DirtyFrag 重新越獄，Zygisk Next 與 LSPosed 都已經安裝在
`/data/adb/modules/`。越獄後按下 **APatch 首頁的「軟重啟」**，預期 Zygisk Next
會被模組腳本啟動並注入 zygote，但實際結果是：

```text
znctl status:
failed to connect to server
err:❌ Could not connect to service!

lspctl status:
cannot connect to LSPosed daemon: Connection refused
```

先前一次之所以成功，是因為當時是從 **ADB root shell** 手動執行
`su -c "/data/adb/apd soft-reboot"`，並非從 APatch App 內按軟重啟。

## 2. 重現與證據

### 2.1 模組腳本確實有執行

越獄後直接按 APatch 首頁「軟重啟」：

```text
APatchD: apd::cli: command: SoftReboot
APatchD: apd::event: emulating soft reboot!
APatchD: apd::event: stop
APatchD: apd::event: post-fs-data
APatchD: apd::module: exec /data/adb/modules/zygisksu/post-fs-data.sh
APatchD: apd::event: start
APatchD: apd::event: services
APatchD: apd::module: exec /data/adb/modules/zygisksu/service.sh
APatchD: apd::module: exec /data/adb/modules/zygisk_lsposed/service.sh
```

因此不是流程漏掉 `post-fs-data` / `service`，也不是模組少了 `*.sh`。

### 2.2 子行程被繼承的 App seccomp filter 殺掉

在 APatch App 內按軟重啟後，`apd` 及其子行程繼承了 APatch App
（`untrusted_app`）的 seccomp filter：

```text
Name: apd
Seccomp: 2
```

隨後發生：

- `zn-daemon`（Zygisk Next daemon）

  ```text
  Cmdline: zn-daemon
  signal 31 (SIGSYS), code 1 (SYS_SECCOMP)
  Cause: seccomp prevented call to disallowed arm64 system call 142
  x0 00000000deadbeef  x1 00000000cafebabe
  ```

  arm64 syscall `142` 是 `reboot`，被 App seccomp 擋下，`zn-daemon` 立即死亡。

- `lspd`（LSPosed daemon）

  ```text
  Cmdline: lspd
  Cause: seccomp prevented call to disallowed arm64 system call 144
  #00 ... libc.so (setgid+12)
  #01 ... libandroidfw.so (android::util::ExecuteBinary...)
  ```

  arm64 syscall `144` 是 `setgid`。

  另一個 `lspd` tombstone：

  ```text
  Cause: seccomp prevented call to disallowed arm64 system call 40
  #00 ... libc.so (mount+12)
  #01 ... daemon.apk!libdaemon.so
  #02 ... org.lsposed.lspd.service.Dex2OatService.f
  ```

  arm64 syscall `40` 是 `mount`。

Zygote 重啟時因為 Zygisk Next 已經死亡，沒有被注入，所以 `zygote_states` 為 0、
LSPosed 也連不上 system server。

### 2.3 失敗後的自我保護造成連鎖失敗

第一次失敗留下 `/data/adb/zygisksu/.injecting`。下一次軟重啟時
`zn-daemon` 偵測到前次注入未完成：

```text
zn-daemon64: abort: ❌ Last injection failed!
zn-daemon64: last failure detected, abort!
```

並產生：

- `/data/adb/zygisksu/.abort_msg`（內容：`❌ Last injection failed!`）
- `/data/adb/modules/zygisksu/disable`
- `module.prop` 被還原成原始版本

之後 APatch 的所有軟重啟都會直接跳過 Zygisk Next：

```text
APatchD: apd::module: /data/adb/modules/zygisksu is disabled, skip
```

## 3. 根因

APatch App（版本 `565e401 / 11313`）的軟重啟實作位於
`app/src/main/java/me/bmax/apatch/util/APatchCli.kt`：

```kotlin
fun softReboot() {
    getRootShell().newJob().add("${APApplication.APD_PATH} soft-reboot").exec()
}
```

`getRootShell()` 由 libsu 從 APatch App process fork 出 root shell。Android App
process 帶有 `Seccomp: 2` 的 seccomp filter；seccomp filter 會跨 `fork()` /
`execve()` 繼承，而且使用者空間無法移除。因此：

1. APatch App fork root shell（seccomp filter 已在）
2. root shell exec `/data/adb/apd soft-reboot`（filter 仍在）
3. `apd` fork 模組腳本與 `zygiskd` / `lspd`（filter 仍在）
4. `zn-daemon` 呼叫 `reboot` syscall、`lspd` 呼叫 `setgid` / `mount`
   → 被 App seccomp 擋下，收到 `SIGSYS`。

從 ADB 執行 `su -c "/data/adb/apd soft-reboot"` 時，`adbd` 本身是
`Seccomp: 0`，root shell 與 `apd` 子行程也都沒有 App seccomp filter，因此可以成功。
這也解釋了為何先前手動介入時可以運作。

> 結論：這不是 `*.sh` 缺少執行，也不是 DirtyFrag 或 APatch 模組流程漏跑。
> 在 APatch App 內按軟重啟必然會把 App seccomp 帶進 `apd` 與所有模組 daemon。
> 由於 seccomp 會強制繼承，在腳本內再加任何 `&` / 重新啟動也無法繞過。

## 4. 清除失敗狀態與驗證

清除前次失敗留下的 marker（需 root）：

```sh
rm -f /data/adb/zygisksu/.abort_msg \
      /data/adb/zygisksu/.injecting \
      /data/adb/modules/zygisksu/disable
```

改由沒有 App seccomp filter 的環境（ADB root shell）執行軟重啟：

```sh
adb shell 'su -c "/data/adb/apd soft-reboot"'
```

等待 `sys.boot_completed=1` 後驗證：

```text
znctl status:
version_local:1.5.3-880-22a1bf5-release
zygote_states:2
inject_state:1
root_status:✅APatch (11313)
modules64:1,zygisk_lsposed
modules32:1,zygisk_lsposed
modules_with_issue:0

lspctl status:
LSPosed 2.2.3 (7982)
API: 102
Developer mode: no
Safe mode: no
System server: connected
```

## 5. 可行解法

### 5.1 不改程式碼的替代流程

- **ADB root shell**：`adb shell 'su -c "/data/adb/apd soft-reboot"'`
  （`Seccomp: 0`，可正常啟動所有模組）。
- **DirtyFrag Auto reboot**：DirtyFrag 的 `bootstrap` 是由 kernel usermodehelper
  以 `u:r:init:s0` 啟動，沒有 App seccomp filter。已修正
  `app/src/main/jni/bootstrap.c`：
  - `late_load_running()` 原本只比對 `ksud`，APatch 的 `apd late-load`
    永遠等不到；修正為同時比對 `apd`，並在 `apd` late-load 背景 worker
    真正完成後才繼續。
  - 等到 late-load 完成後再呼叫 `kp_selinux_permissive()`，避免 late-load
    稍後寫入 `enforce=1` 蓋掉 permissive 狀態。
  - 在 permissive 窗口內以 APatch 的 permissive root domain
    `u:r:magisk:s0` 執行 `/data/adb/apd soft-reboot`（APatch sepolicy 沒有
    `u:r:ksu:s0`，舊碼的 exec context 設定會失敗）。
  - soft reboot 啟動後把 SELinux 還原為 Enforcing；`apd` 與模組子行程已在
    permissive 的 `magisk` domain 中，與 ADB root shell 軟重啟的環境一致。
  UI 路徑：Expert Mode → 開啟 Autorun → 開啟 Auto reboot。
  （目前 UI 的 Auto reboot 開關需 Autorun 開啟才可操作；新 bootstrap 已重新
  編譯並安裝 DirtyFrag APK，於冷開機 Autorun 流程驗證通過。）
- **MIUI 後台啟動（Auto-start）權限**：Xiaomi MIUI 預設會攔截未授權 App 的
  `BOOT_COMPLETED`，logcat 會出現
  `BroadcastQueueInjector: Unable to launch app df.root/... for broadcast
  Intent { act=android.intent.action.BOOT_COMPLETED ... }: process is not permitted
  to auto start`，導致 `BootReceiver` 不會收到開機廣播、Autorun 看似無效。
  必須在「安全中心 → 應用程式管理 → 後台啟動管理」開啟 **DirtyFrag**。開啟後
  `BootReceiver` 會先收到
  `LOCKED_BOOT_COMPLETED`（直接略過），解鎖後收到 `BOOT_COMPLETED` 並自動執行
  exploit。
- 在 APatch App 內按軟重啟目前不可用；若已按過而失敗，下次重試前必須先清除
  `.abort_msg`、`.injecting` 與 `MODULE/disable`。

### 5.2 真正修復 APatch 按鈕的方向

需要讓 soft reboot 的命令由「非 App process」啟動，例如：

- 由 DirtyFrag 的 kernel usermodehelper / `bootstrap` 在越獄時常駐一個 root
  helper（init context，無 App seccomp），APatch App 只負責通知該 helper 執行
  `apd soft-reboot`；
- 或由 DirtyFrag 的 Auto reboot 路徑直接負責 soft reboot；
- 單純修改 APatch App 的 root shell 指令或新增 `*.sh` 都無法解決，因為
  App 端 seccomp filter 無法在子行程中移除。

## 6. 本次驗證後的裝置狀態

- 已清除 `.abort_msg`、`.injecting` 與 `/data/adb/modules/zygisksu/disable`。
- 已修改 DirtyFrag `app/src/main/jni/bootstrap.c`（Auto reboot 修正），建置
  並安裝新的 debug APK（`app/build/outputs/apk/debug/dirtyfrag.apk`）。
- 已在 MIUI「後台啟動管理」開啟 DirtyFrag 的後台啟動權限。
- **冷開機 Autorun 端到端驗證通過（2026-12-28）**：
  - `BootReceiver` 收到 `LOCKED_BOOT_COMPLETED`（略過）後，於解鎖後收到
    `BOOT_COMPLETED` 並自動執行 `ExploitRunner.run()`，logcat：
    `dfroot: boot: exploit rc=0`、`dfroot: ksud start: SUCCESS`。
  - bootstrap 成功寫入 `dfm6` / `dfm_kp_ok` / `dfm_ksud_ok` 等 marker。
  - kernel dmesg 確認由無 seccomp 的 usermodehelper 完成軟重啟：
    ```text
    dfroot: usermodehelper_exec returned 0
    dfroot bootstrap: kp_rc=0 late_rc=0 timed_out=0 jailbreak=1 sc_ret=0 is_apd=1
    dfroot bootstrap: soft-reboot ctx=u:r:magisk:s0 rc=0
    ```
  - `sys.boot_completed` 由 0 重新回到 1，framework 與 zygote 重啟成功。
  - root shell：`uid=0(root) context=u:r:magisk:s0`，SELinux 已還原為
    `Enforcing`。
  - Seccomp 檢查：`apd`、`zn-daemon`、`lspd`、`zygote64`、`zygote` 全部為
    `Seccomp: 0`。
  - `znctl status`：`zygote_states:2`、`inject_state:1`、
    `root_status:✅APatch (11313)`、`modules64:1,zygisk_lsposed`。
  - `lspctl status`：`LSPosed 2.2.3 (7982)`、`API: 102`、
    `System server: connected`。
- APatch 本身未修改；從 APatch App 內按「軟重啟」仍會把 App 的 seccomp
  filter 繼承給 `apd` 與模組 daemon，因此仍應使用 DirtyFrag Auto reboot
  或 ADB root shell 執行軟重啟。

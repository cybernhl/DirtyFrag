# 小米 Redmi Note 12 5G（sunstone）APatch 越獄模式安裝 Zygisk Next 操作紀錄

日期：2026-12-28

## 1. 目標與裝置環境

目標：釐清 APatch 哪邊可匯入 `.zip` 模組、為何從「KP模組」匯入會失敗，並在已透過 DirtyFrag 完成 KernelPatch 越獄的小米手機上，安裝 AndroidPatch（APD／AP模組框架）與 Zygisk Next，讓 Zygisk 能正常注入 zygote。

實機環境：

| 項目 | 值 |
| --- | --- |
| Device | Xiaomi Redmi Note 12 5G / POCO X5 5G（`sunstone`），型號 `22101317C`，序號 `d488ae820422` |
| Build | Android 13（API 33），MIUI `V14.0.6.0.TMQMIXM` / `V140`，fingerprint `Redmi/sunstone/sunstone:13/TKQ1.221013.002/V14.0.6.0.TMQMIXM:user/release-keys` |
| Kernel | `5.4.233-qgki-gfd9e0cbf9fc3`（aarch64） |
| SELinux | `Enforcing` |
| APatch | `me.bmax.apatch`，`versionName=565e401`、`versionCode=11313`（與 `bmax121/APatch` main HEAD `565e401` 一致） |
| KernelPatch | 已載入 LKM：`/proc/modules` → `kernelpatch ... Live (O)`；APatch 首頁顯示 KernelPatch `0.13.9` |
| 模式 | 越獄模式（`/data/adb/ap/jailbreak` 存在） |
| Root | `su -c id` → `uid=0(root)`，context `u:r:magisk:s0` |
| Zygisk Next | `Zygisk-Next-1.5.3-880-22a1bf5-release.zip`（6,638,473 bytes，SHA-256 `186a0a26c9fcb895af1954b42de831433c23d72d1bd0758b986069154359db67`） |

初始狀態（操作前）：

- `/data/adb/ap/jailbreak` 存在、`kernelpatch` LKM 已載入，但 `/data/adb/apd`、`/data/adb/ap/bin`、`/data/adb/modules` 皆不存在。
- APatch 底部導覽列只有「首頁 / KP模組 / 超級使用者 / 設定」，沒有「AP模組」分頁。

---

## 2. 研究結論：APatch 的 `.zip` 匯入入口與 KPM／APM 差異

### 2.1 兩種模組架構

| 類型 | 執行位置 | 格式 | APatch UI 入口 | 後端處理 |
| --- | --- | --- | --- | --- |
| **KPM**（KernelPatch Module） | 核心空間 | AArch64 ELF（`ET_REL`，含 `.kpm.info` section），副檔名 `.kpm` | KP模組 → 右下角 `+` → 嵌入／安裝／匯入 | 載入核心或由 `kptools` 解析後複製到 `/data/adb/ap/kpm/<id>/<id>.kpm` |
| **APM**（APatch Module） | 使用者空間（overlayfs / 模組腳本） | Magisk 風格 `.zip`（根目錄需有 `module.prop`、可含 `customize.sh`、`post-fs-data.sh`、`service.sh`、`system/` 等） | AP模組 → 右下角 `+`（`application/zip` 選擇器）；或由檔案管理員以 APatch 開啟 `.zip`（`ACTION_VIEW` + `application/zip` + `content://`） | `/data/adb/apd module install <zip>` |

### 2.2 為什麼從 KP模組匯入 `.zip` 一定失敗

- KP模組的「匯入」會把選取檔案當作 `.kpm`，直接透過 KernelPatch supercall 載入核心；ELF header 不是 `\x7fELF` / `ET_REL` / `EM_AARCH64` 就會失敗（UI 顯示「匯入失敗: <rc>」）。
- KP模組的「安裝」會執行 `/data/adb/ap/bin/kptools -l -M <file>` 解析 `[kpm]` metadata：
  - `-2`：kptools 解析失敗（`get_kpm_info()` 回 `-ENOEXEC`，例如餵入 `.zip` 或缺 `.kpm.info`）
  - `-3`：INI 沒有 `[kpm]` 區段
  - `-4`：`name` 為空
  - `-5`：寫入 `/data/adb/ap/kpm/` 失敗
- `Zygisk-Next-1.5.3-880-22a1bf5-release.zip` 是標準 APM zip，內含 `module.prop`、`customize.sh`、`post-fs-data.sh`、`service.sh`、`lib/arm64-v8a/` 等，不是 KPM，所以只能走 AP模組流程。
- GitHub issue [#1725](https://github.com/bmax121/APatch/issues/1725) 也有相同的回報：選 `.zip` 按 Install 回 `-2`、Load 回 `-1`。

### 2.3 為何初始狀態看不到「AP模組」分頁

`app/src/main/java/me/bmax/apatch/ui/component/bottombar/BottomBar.kt` 的 `BottomBarDestination.AModule` 設了 `aPatchRequired = true`；只有 `apState` 為 `ANDROIDPATCH_INSTALLED` 或 `ANDROIDPATCH_NEED_UPDATE` 時分頁才會出現。

- 初始 `apState = ANDROIDPATCH_NOT_INSTALLED`（`/data/adb/apd` 不存在），因此隱藏。
- 首頁「Android 修補」卡片的「安裝」按鈕會呼叫 `APApplication.installApatch()`，部署 `libapd.so` → `/data/adb/apd` 與 `/data/adb/ap/bin/{busybox,kptools,apd,magiskpolicy,resetprop}`，之後 `apState` 變成 `ANDROIDPATCH_INSTALLED`，分頁即出現。
- 越獄模式不會擋「安裝 AndroidPatch」（只有 boot image 修補 `PatchesViewModel.ensurePrepared()` 會被 `jailbreak_no_patch` 擋掉）。
- APatch 官方文件亦註明 APatch 沒有內建 Zygisk 支援，需透過 Zygisk Next 這類 APM 模組提供（`docs/cn/ap_module.md`）。

### 2.4 Zygisk Next zip 的相容性檢查

`module.prop`：

```ini
id=zygisksu
name=Zygisk Next
version=1.5.3 (880-22a1bf5-release)
versionCode=880
author=LSPosed Developers
description=Standalone implementation of Zygisk.
updateJson=https://lsposed.zip/zygisk-next/update.json
```

`customize.sh` 有 `elif [ "$BOOTMODE" ] && [ "$APATCH" ]` 分支，要求 `APATCH_VER_CODE >= 10700`；本機 APatch 為 11313，符合。APD 執行安裝腳本時會注入 `APATCH=true`、`APATCH_VER_CODE=11313`、`APATCH_LATE_LOAD=1`。

---

## 3. 實際操作步驟

> 本次操作**沒有修改任何專案程式碼**，全部是手機端執行時狀態變更；研究用的 clone 與 APK／zip 都放在 `/tmp/apatch-research`。

### 步驟 1：安裝 AndroidPatch（出現 AP模組分頁）

1. 喚醒手機並解鎖，開啟 APatch App。
2. 首頁 →「Android 修補」卡片（顯示「尚未安裝」）→ 按「**安裝**」。
3. 等待狀態更新完成。

驗證：

```bash
adb -s d488ae820422 shell 'su -c "ls -la /data/adb/apd /data/adb/ap /data/adb/ap/bin; /data/adb/apd -V"'
```

結果：

- `/data/adb/apd` 存在（3,608,840 bytes，可執行），`/data/adb/apd -V` → `apd 11313`
- `/data/adb/ap/bin/` 有 `apd`（symlink）、`busybox`、`kptools`、`magiskpolicy`（symlink）、`resetprop`（symlink）
- `/data/adb/ap/` 產生 `version`（內容 `11313`）、`su_path`（內容 `/system/bin/su`）、`package_config`；可執行 SU 路徑由 `/system/bin/kp` 變為 `/system/bin/su`
- APatch 首頁「Android 修補」卡片顯示「運作中」，底部導覽列變為：首頁 / KP模組 / 超級使用者 / **AP模組** / 設定

### 步驟 2：安裝 Zygisk Next zip（APM 流程）

UI 路徑：**AP模組 → 右下角 `+` → 選 `/sdcard/Download/Zygisk-Next-1.5.3-880-22a1bf5-release.zip` → 預覽確認 → 安裝**。

本次以相同後端的 CLI 執行：

```bash
adb -s d488ae820422 shell 'su -c "/data/adb/apd module install /sdcard/Download/Zygisk-Next-1.5.3-880-22a1bf5-release.zip"'
```

安裝輸出重點：

- `customize.sh` 逐檔解壓並以 `.sha256` 驗證通過（`module.prop`、`post-fs-data.sh`、`service.sh`、`uninstall.sh`、`mazoku`、`cleanup.sh`、`action.sh`、`emulated-soft-reboot.sh`、`webroot/*`、arm/arm64 的 `zygiskd`、`libzygisk.so`、`libpayload.so`、`libzn_loader.so`、`machikado.arm64_32`）
- `- Ensure config dir created`：建立 `/data/adb/zygisksu`
- `- Install cleanup script`：寫入 `/data/adb/service.d/.zn_cleanup.sh`
- `- Install znctl for APatch`：`/data/adb/ap/bin/znctl -> /data/adb/modules/zygisksu/bin/zygiskd`
- `- Done`

安裝後狀態：

- 模組暫存於 `/data/adb/modules_update/zygisksu/`
- `/data/adb/ap/update` 標記檔存在
- `/data/adb/modules/zygisksu/` 已建立（空目錄，等待軟重啟搬移）
- `/data/adb/apd module list` 已可辨識 `zygisksu`，狀態 `enabled=true`

### 步驟 3：軟重啟套用模組

越獄模式下 `kernelpatch.ko` 是動態載入的，**不要用正常重開機**（會掉 root，需重跑 DirtyFrag）。改用 APatch 首頁的「軟重啟」（或首頁 KP 卡片上的按鈕）：

```bash
adb -s d488ae820422 shell 'su -c "/data/adb/apd soft-reboot"'
```

`apd soft_reboot()` 流程：

1. `setprop sys.boot_completed 0`
2. `stop` 重啟 Android framework
3. `on_post_data_fs()`：
   - 把 `/data/adb/modules_update/zygisksu` 搬到 `/data/adb/modules/zygisksu`
   - 載入模組 `sepolicy.rule`（Zygisk Next 的 `execmem` 等規則）
   - 執行模組 `post-fs-data.sh` → `./bin/zygiskd daemon`
4. `start`
5. `on_services()` → 執行 `service.sh` → `zygiskd service-stage`
6. 等待 `sys.boot_completed=1`，執行 `boot-completed` 階段與 uid monitor

本次 `soft-reboot` 回傳 `rc=0`，約 25 秒後 `sys.boot_completed` 回到 `1`。

---

## 4. 驗證結果

### 4.1 Root 與 KernelPatch 狀態

```text
su -c id  → uid=0(root) gid=0(root) ... context=u:r:magisk:s0
/proc/modules → kernelpatch 118784 0 - Live 0x0000000000000000 (O)
/data/adb/ap/jailbreak 存在
/data/adb/apd 存在（apd 11313）
```

### 4.2 APatch 模組清單

```bash
adb -s d488ae820422 shell 'su -c "/data/adb/apd module list"'
```

```json
[
  {
    "id": "zygisksu",
    "version": "1.5.3 (880-22a1bf5-release)",
    "versionCode": "880",
    "web": "true",
    "updateJson": "https://lsposed.zip/zygisk-next/update.json",
    "name": "Zygisk Next",
    "enabled": "true",
    "update": "false",
    "remove": "false",
    "action": "true",
    "description": "[✅zygote, ✅zygote_secondary, Root: ✅APatch (11313), ZL] Standalone implementation of Zygisk.",
    "author": "LSPosed Developers"
  }
]
```

### 4.3 Zygisk Next 注入狀態

```bash
adb -s d488ae820422 shell 'su -c "/data/adb/ap/bin/znctl status"'
```

```text
version_local:1.5.3-880-22a1bf5-release
abi:arm64-v8a (primary), armeabi-v7a
uname:5.4.233-qgki-gfd9e0cbf9fc3 aarch64
android_sdk:33
version:1.5.3-880-22a1bf5-release
zygote_states:2
zygote_state_0:1,0,16023,zygote,3,0
zygote_state_1:1,1,16024,zygote_secondary,3,0
inject_state:1
root_status:✅APatch (11313)
denylist_policy:0
enforce_denylist:0
memory_type:0
linker:1
hook_mode:255
root_impl:5
root_ver:11313
modules64:0
modules32:0
modules_with_issue:0
```

解讀：

- `zygote_states:2`：`zygote` 與 `zygote_secondary` 兩個 zygote 都被 Zygisk Next 接管
- `inject_state:1`：注入成功
- `root_status:✅APatch (11313)`：APatch 環境識別正常
- `modules64:0`、`modules32:0`：目前尚未安裝任何 Zygisk 模組（如 LSPosed），屬正常

### 4.4 模組檔案位置

```text
/data/adb/modules/zygisksu/            # 模組本體（module.prop、scripts、bin、lib、lib64、webroot）
/data/adb/zygisksu/znctx               # Zygisk Next 執行期狀態
/data/adb/zygisksu/modules_info
/data/adb/ap/bin/znctl -> /data/adb/modules/zygisksu/bin/zygiskd
/data/adb/service.d/.zn_cleanup.sh
```

---

## 5. 注意事項與後續

1. **KP模組入口只吃 `.kpm`**：不要把 APM zip 拿到「KP模組 → 匯入／安裝」；若手上的 zip 內其實有 `.kpm`，需先解壓再從 KP模組匯入。
2. **越獄模式重開機**：正常重開機會失去 runtime 載入的 `kernelpatch.ko`（root 消失），需重新執行 DirtyFrag；要套用模組變更請用 APatch「軟重啟」（`/data/adb/apd soft-reboot`）。
3. **後續安裝 Zygisk 模組（例如 LSPosed）**：把模組 zip 放到手機（如 `/sdcard/Download/`）→ APatch「AP模組 → `+` → 選 zip → 安裝」→ 再按「軟重啟」讓 zygote 重新載入。
4. **APatch UI 的 `+` 按鈕**：新版（11307/11313）是右下角小型 FAB，向下滑動清單時會暫時隱藏，回捲即可看到。
5. **安裝 AndroidPatch 後 su 路徑會切到 `/system/bin/su`**：`installApatch()` 內呼叫 `Natives.resetSuPath("/system/bin/su")`；`su` 與 `kp` 皆可使用。
6. **本次未修改 DirtyFrag 或 APatch 的任何程式碼**；工作區中既有的 `dfroot-android13-sunstone-5.4.233.ko`／`lkm` submodule 變更為先前操作遺留，與本次無關。
7. **在 APatch App 內按「軟重啟」會失敗**（seccomp 繼承導致 `zn-daemon` / `lspd` 被 `SIGSYS` 殺掉），詳見診斷文件：[xiaomi-sunstone-apatch-zygisk-soft-reboot-seccomp-issue.md](./xiaomi-sunstone-apatch-zygisk-soft-reboot-seccomp-issue.md)。

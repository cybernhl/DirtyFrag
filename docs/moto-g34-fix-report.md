# DirtyFrag Moto G34（fogos / 5.4.274）修復與驗證紀錄

日期：2026-12-18

## 1. 裝置與環境確認

透過 `adb` 連上 Moto 手機（序號 `ZY32K37V77`），確認：

| 項目 | 值 |
| --- | --- |
| Device | `moto g34 5G` / `fogos` |
| Build | `U1UGS34.23-82-4-6` |
| Fingerprint | `motorola/fogos_gn/fogos:14/U1UGS34.23-82-4-6/e2de7a-25076f:user/release-keys` |
| Kernel | `5.4.274-moto-00501-g81277149b75b`（aarch64） |
| SELinux | `Enforcing` |
| 核心設定 | `CONFIG_LTO_CLANG=y`、`CONFIG_THINLTO=y`、`CONFIG_CFI_CLANG=y`、`CONFIG_CFI_CLANG_SHADOW=y`、`CONFIG_SECURITY_SELINUX_DEVELOP=y` |

專案已由 `git@github.com:cybernhl/DirtyFrag.git` clone，並同步 `kernelpatch`、`lkm` 兩個 submodule（`lkm` 目前 HEAD 為 `63b56b5`）。

## 2. 做了什麼

### 2.1 建立可編譯 Moto G34 核心模組的環境

AOSP 官方 Darwin 版 Android Clang 11.0.2 工具鏈與 Motorola `kernel-msm` 5.4 原始碼（commit `e76be71acd1874090dd2c4ff0cc6d2c39c13fc56`）原本不在機器上，處理如下：

1. 下載並解壓 AOSP Clang 11.0.2（`r383902b1`，與裝置核心編譯版本一致）到 `/tmp/dfbuild/clang-r383902b1-darwin`。
2. 淺層 clone Motorola `kernel-msm` 到 `/tmp/dfbuild/motorola-kernel`。
3. 以裝置設定檔 `devices/moto-g34/5.4.274-moto-00501-g81277149b75b/fogos-5.4.274-config` 產生 `/tmp/dfbuild/motorola-out/.config`，確認 `Module.symvers` CRC（包含 `module_layout` = `0xfe3c41cc`）。
4. 為在 macOS host 編譯 `modpost`/`file2alias.c`：
   - 補上 GNU `elf.h` 到 `/tmp/dfbuild/hostinc/elf.h`
   - 停用非必要 host 目標（`sortextable`、`extract-cert`、`scripts/selinux`）
   - 修正 `scripts/mod/file2alias.c` 的 `uuid_t` 與 macOS 系統標頭衝突、stub 掉 `do_tee_entry`
5. 撰寫 `/tmp/dfbuild/kbuild.sh` 統一 kbuild 參數（`ARCH=arm64 LLVM=1 LLVM_IAS=1`，使用 Clang 11.0.2 工具鏈）。

### 2.2 修正 `dfroot.ko` 無法載入（CFI / ThinLTO）

先前版本在 `libc++: loading custom module` 後卡住、`dfm0` 未建立，且裝置 reboot reason 為 `kernel_panic`。原因是舊 `dfroot.ko` 未以 CFI + ThinLTO 編譯（缺少 `__cfi_check` 與 `.cfi_jt`），與 `CONFIG_CFI_CLANG=y` 核心不符。

處理：

- 使用 Clang 11.0.2 + 裝置核心設定重新編譯 `lkm/dfroot.ko`。
- 以 `llvm-objcopy --strip-unneeded` 去除 `.comment`、`.note.*`、`.BTF*`、`.llvm_addrsig` 等 section。
- 驗證：
  - 含 `__cfi_check`、`init_module.cfi_jt`、`cleanup_module.cfi_jt`
  - `vermagic=5.4.274-moto-00501-g81277149b75b SMP preempt mod_unload modversions aarch64`
  - `__versions` 9 個符號 CRC 與裝置 `Module.symvers` 全部一致（0 mismatch）

### 2.3 修正 SELinux 未被關閉（核心真正卡點）

CFI 模組可載入後，logcat 顯示 `dfroot_init` 有執行、但 `/system/bin/sh` 被 SELinux 拒絕：

```text
avc: denied { execute } for name="sh" scontext=u:r:kernel:s0 tcontext=u:object_r:shell_exec:s0 permissive=0
```

檢視 Motorola 5.4 核心原始碼 `security/selinux/include/security.h`，`struct selinux_state` 佈局為：

```c
struct selinux_state {
    bool disabled;   // offset 0
#ifdef CONFIG_SECURITY_SELINUX_DEVELOP
    bool enforcing;  // offset 1
#endif
    ...
};
```

原本 `lkm/dfroot.c` 把 `selinux_state` 視為單一 `bool*` 並寫入 `false`，只清掉 `disabled`，`enforcing` 仍為 `true`，因此 `call_usermodehelper` 的 UMH 無法執行 `/system/bin/sh`，`dfm0` 不會生成，app 逾時顯示 `timeout: ERROR - check logcat & dmesg`。

### 2.4 修改 `lkm/dfroot.c`

修改內容（`/Users/skpackage/Documents/Github/DirtyFrag/lkm/dfroot.c`）：

```c
// 原本
bool *selinux_state;
...
selinux_state = (void *)get_addr("selinux_state");
WRITE_ONCE(*selinux_state, false);
...
if (READ_ONCE(*selinux_state)) {
```

```c
// 修改後
struct {
    bool disabled;
    bool enforcing;
} *selinux_state;
...
selinux_state = (void *)get_addr("selinux_state");
WRITE_ONCE(selinux_state->disabled, false);
WRITE_ONCE(selinux_state->enforcing, false);
...
if (READ_ONCE(selinux_state->enforcing)) {
```

### 2.5 更新模組與重新打包 APK

1. 重新編譯 `lkm/dfroot.ko`（Clang 11.0.2、CFI + ThinLTO），strip 後複製到 `app/src/main/jni/ko/dfroot-android14-motog34-5.4.274.ko`。
2. 由於本機 Gradle 9.7.1 在 sandbox/主機環境因 `getifaddrs()` 失敗（`Could not determine a usable wildcard IP for this machine`）無法啟動，改用既有 CMake 建置目錄直接重建 native 執行檔：
   - `ninja -C app/.cxx/Debug/33iu604t/arm64-v8a libdfroot.so`
   - 以 NDK `llvm-strip` strip
   - 將 `libdfroot.so` 更新進 APK，`zipalign` 後用 `app/keystore.jks`（alias `dirtyfrag`）重新以 `apksigner` 簽名
3. 覆寫 `app/build/outputs/apk/debug/dirtyfrag.apk`，並確認新版模組二進位確實完整嵌在 `libdfroot.so` 中。

## 3. 實機驗證結果

重新開機清除 `/dev/df` mutex、安裝新 APK、啟動 `df.root/.MainActivity` 並連點兩次「Run exploit」後，logcat 依序出現：

```text
libc++: loading custom module
kernel module: launching bootstrap
bootstrap: loading app preferences file
bootstrap: /vendor/lib64/libstagefrighthw.so exists
bootstrap: /data/user_de/0/df.root/bootstrap exists
bootstrap: ksud/apd binary exists
bootstrap: cloning zygote env
bootstrap: setting partitions ro
bootstrap: starting SU daemon
ksud start: ERROR - ksud nonzero exit
```

- 已不再出現 `timeout: ERROR - check logcat & dmesg`。
- `/data/user_de/0/df.root/` 已生成 `dfm0`、`dfm1`、`dfm2`、`dfm3`、`dfm5`、`dfm_boot_ok`、`dfm_target_ok`、`dfm_ksud_ok`（擁有者 root）。
- 使用者要求的里程碑 **`bootstrap: cloning zygote env` 已成功達成**。

## 4. 尚未執行 / 待處理事項

1. **`ksud start` 仍然失敗，尚未處理**：
   - logcat 顯示 APatch 的 `apd` 回報：
     ```text
     APatchD: apd::cli: command: LateLoad { ... kmi: None ... }
     APatchD: Error: cannot detect kernel KMI (androidX-Y.Z)
     ```
   - 因此目前只到 clone zygote env，尚未 root 成功（`su` 未出現）。
   - 需要進一步處理 APatch KMI 偵測問題，才能到 `ksud start: SUCCESS`。

2. **手機目前處於已觸發狀態，尚未再次 reboot**：
   - 剛才執行後 SELinux 已被設為 permissive，且 `/dev/df` mutex 已佔用。
   - 若要再次測試 exploit，需先 `adb reboot` 等開機完成後再跑一次。

3. **Gradle 正常建置流程未走通**：
   - 本機環境 `getifaddrs()` 被限制，Gradle 無法啟動；目前 APK 是透過 `ninja` + `zip` + `zipalign` + `apksigner` 手動組裝。
   - 若要讓 `./gradlew assembleDebug` 可正常執行，需解決主機環境的網路介面權限或改用可正常執行 Gradle 的環境。

4. **`lkm` submodule 的修改尚未 commit**：
   - `lkm/dfroot.c` 已修改但未 commit。
   - `lkm/` 下留有 kbuild 產物（`dfroot.ko`、`dfroot.o`、`.dfroot*.cmd`、`Module.symvers` 等未追蹤檔案）。

5. **未重新驗證乾淨重開機 + 一次執行到 `ksud start: SUCCESS`**：
   - 因第 1 點的 KMI 問題，尚無法完成完整 root 驗證。

## 5. APatch / KernelPatch LKM 修復（達成 `ksud start: SUCCESS`）

### 5.1 問題定位

1. **`insmod` 成功但 `dfm6` 未產生（10 秒 timeout）**
   - `apd late-load --package-name ... --module ...` 在 init context 執行，logcat 顯示：
     - `kernelpatch module already loaded, skip loading`
     - `restarting manager me.bmax.apatch...`
     - `SELinux set to enforcing`
   - 之後 `apd` 嘗試以 `am force-stop` / `am start` 重啟管理器。在 init/su domain 無法連到 binder，`am` 卡住，導致 `bootstrap.c` 的 `run_ctx()` 在 `waitpid()` 永久等待，`exp.c` 超過 10 秒 timeout。
   - 另外 `apd` 在結束前把 SELinux 寫回 enforcing，會讓 init domain 之後的 marker 寫入（`dfm6`）被 SELinux 拒絕。

2. **執行 `/system/bin/kp -c id` 觸發 kernel panic / reboot**
   - `sucompat_hook.c` 的 `kp_after_getname_flags()` 透過函式指標呼叫未匯出的 `getname_kernel()` / `putname()`。
   - 這兩個間接呼叫在 5.4 Clang CFI kernel 上觸發 `__cfi_slowpath`，造成 panic。

### 5.2 修正內容

1. **`app/src/main/jni/bootstrap.c`**
   - `run_ctx()` 拆分出 `spawn_ctx()`，新增 `run_ctx_timeout()`。
   - `apd late-load` 改用 4 秒 timeout 執行；timeout 時 `SIGKILL` 子行程並記錄 `timed_out=1`，不再阻塞 `bootstrap`。
   - 新增 KernelPatch supercall 呼叫（syscall 45、cmd `0x1113`）：清除 `selinux_state.enforcing`，讓 init domain 在 `apd` 結束後仍可寫入 marker。
   - `success` 條件改為 `late_rc == 0 || access("/data/adb/ap/jailbreak", F_OK) == 0`，並輸出 `df_apd_result.txt` 與 `/dev/kmsg` 診斷資訊。

2. **KernelPatch LKM (`/tmp/dfbuild/KernelPatch-build/lkm`)**
   - `supercall/sucompat_hook.c`：
     - 移除 `kp_getname_kernel_fn` / `kp_putname_fn` 間接呼叫。
     - `kp_after_getname_flags()` 改為**原地覆寫 `fn->name`**（僅在 `target` 長度 <= 原名字長度時覆寫），完全避開 cross-DSO CFI。
     - 加入 `KP_TRACE` 追蹤 getname/execve/redirect/`kp_commit_su` 流程。
   - `supercall/accctl.c` / `accctl.h`：
     - 取得 `selinux_state` 位址，新增 `kp_selinux_set_permissive()` 與 `kp_selinux_get_enforcing()`。
   - `supercall/dispatch.c`、`kernel/patch/include/uapi/scdefs.h`、`kernel/include/kpscauth.h`：
     - 新增 supercall 命令 `SUPERCALL_SELINUX_PERMISSIVE = 0x1113`，供 su allowlist uid 使用。

3. **更新產物**
   - 重新編譯 `kernelpatch.ko`（strip 後 165,672 bytes），同步更新：
     - `app/src/main/jniLibs/arm64-v8a/libkernelpatch.so`
     - `app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.274-moto-00501-kernelpatch.so`
     - `kernelpatch/kernel-5.4/moto/g34/5.4.274-moto-00501-g81277149b75b/bin/moto-g34-5.4.274-moto-00501-kernelpatch.ko`
   - 重新編譯 `libbootstrap.so`，重新打包並簽名 APK，覆寫 `app/build/outputs/apk/debug/dirtyfrag.apk`。

### 5.3 實機驗證結果（Moto G34 5G / `ZY32K37V77`）

```text
libc++: loading custom module
kernel module: launching bootstrap
bootstrap: loading app preferences file
...
bootstrap: starting SU daemon
APatchD: apd::late_load: kernelpatch module already loaded, skip loading
APatchD: apd::late_load: restarting manager me.bmax.apatch...
APatchD: apd::late_load: SELinux set to enforcing
ksud start: SUCCESS
```

- `df_apd_result.txt`：`kp_rc=0 late_rc=0 timed_out=0 jailbreak=1 sc_permissive_ret=0 is_apd=1`
- `dfm6` 已建立，`exp.c` 以 rc=0 結束。
- `/system/bin/kp -c id` 實測成功且未 panic：
  ```text
  uid=0(root) gid=0(root) groups=0(root),... context=u:r:magisk:s0
  ```

### 5.4 備註

- 本次 APK 仍以 `ninja` + 手動 zip + `zipalign` + `apksigner` 組裝（Gradle 環境問題未變）。
- 本次 LKM source 修改已整理為 `kernelpatch/kernel-5.4/moto/g34/apatch/patches/0005-kp54-panic-fix-selinux-permissive.patch`（14 檔，含新增 `lkm/include/kp_trace.h`），並更新 `patches/README.md`；`build.sh` 會依序套用 0001–0005。

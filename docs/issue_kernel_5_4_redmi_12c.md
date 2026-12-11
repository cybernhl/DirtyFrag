# Feature Request / Support: DirtyFrag Porting for Linux Kernel 5.4 (Redmi 12C / Sunstone)

## [English]

### 1. Device Information
- **Model**: Xiaomi Redmi 12C (`22101317C`)
- **Board Platform**: `holi` (Snapdragon 4 Gen 1 / SD695 family)
- **Android Version**: `13`
- **Security Patch Level**: `2023-11-01`
- **Kernel Version**: `5.4.233-qgki-gfd9e0cbf9fc3`
- **Verified Boot State**: `green`
- **Kernel Config**:
  - `CONFIG_XFRM=y`
  - `CONFIG_INET_ESP=y`
  - `CONFIG_INET6_ESP=y`
  - `# CONFIG_AF_RXRPC is not set`

### 2. Logcat Trace
```log
app version: 1.18
manufacturer: Xiaomi
model: 22101317C
android version: 13
security patch: 2023-11-01
kernel version: 5.4.233-qgki-gfd9e0cbf9fc3
=== setup ===
found ko_target: /vendor/lib64/libstagefrighthw.so
encap port: 37872
spi: 0x4a45d465
=== exploit (patching files) ===
patch: crash_dump64 <- splicehelper (1408 bytes)
patched 1408 bytes to /apex/com.android.runtime/bin/crash_dump64+0x0
uname -r is missing the Android version, trying system properties
ro.vendor.build.version.release = 11
ro.build.version.release = 13
vendor and system releases disagree, using vendor 11 over system 13
Unsupported kernel 5.4 android 11 - no embedded module for it
patch: ERROR - failed to patch files
=== exploit failed: failed to patch files ===
```

### 3. Technical Analysis
- **Vulnerability Primitive Success**: The logcat confirms that `patched 1408 bytes to /apex/com.android.runtime/bin/crash_dump64+0x0` succeeded without verification errors. This proves that **Linux Kernel 5.4** is vulnerable to the DirtyFrag IPsec splice page-cache write exploit primitive.
- **Stage-2 LKM Missing**: The execution stops at `ko` selection because the repository only contains embedded modules for Kernel 5.10 and above (`dfroot-android12-5.10.ko` to `dfroot-android17-6.18.ko`). There is no embedded module for Kernel 5.4 (`dfroot-android11-5.4.ko`).

### 4. How to Compile Kernel 5.4 LKM (`dfroot-android11-5.4.ko`)
To add support for Kernel 5.4 devices:
1. Obtain the exact kernel source code and headers (`KDIR`) for `5.4.233-qgki`.
2. Compile `lkm/dfroot.c` using the DDK / LLVM toolchain:
   ```bash
   cd lkm
   make -j$(nproc) KDIR=/path/to/kernel-source ARCH=arm64 LLVM=1
   ```
3. Place the output `dfroot.ko` into `app/src/main/jni/ko/dfroot-android11-5.4.ko`.
4. Register the new image in `app/src/main/jni/exp.c` (.incbin) and `app/src/main/jni/ko_select.h`.

---

## [Traditional Chinese (繁體中文)]

### 1. 裝置資訊
- **型號**：小米紅米 12C (`22101317C`)
- **主板平台**：`holi` (Snapdragon 4 Gen 1 / SD695 家族)
- **Android 版本**：`13`
- **安全修補程式日期**：`2023-11-01`
- **核心版本**：`5.4.233-qgki-gfd9e0cbf9fc3`
- **開機驗證狀態**：`green`
- **核心組態 (Kernel Config)**：
  - `CONFIG_XFRM=y`
  - `CONFIG_INET_ESP=y`
  - `CONFIG_INET6_ESP=y`
  - `# CONFIG_AF_RXRPC is not set`

### 2. Logcat 紀錄
```log
app version: 1.18
manufacturer: Xiaomi
model: 22101317C
android version: 13
security patch: 2023-11-01
kernel version: 5.4.233-qgki-gfd9e0cbf9fc3
=== setup ===
found ko_target: /vendor/lib64/libstagefrighthw.so
encap port: 37872
spi: 0x4a45d465
=== exploit (patching files) ===
patch: crash_dump64 <- splicehelper (1408 bytes)
patched 1408 bytes to /apex/com.android.runtime/bin/crash_dump64+0x0
uname -r is missing the Android version, trying system properties
ro.vendor.build.version.release = 11
ro.build.version.release = 13
vendor and system releases disagree, using vendor 11 over system 13
Unsupported kernel 5.4 android 11 - no embedded module for it
patch: ERROR - failed to patch files
=== exploit failed: failed to patch files ===
```

### 3. 技術分析
- **漏洞原語成功**：Logcat 清楚顯示 `patched 1408 bytes to /apex/com.android.runtime/bin/crash_dump64+0x0` 執行成功且無驗證錯誤。這證明了 **Linux Kernel 5.4 確實存在 DirtyFrag 的 IPsec 頁面快取寫入漏洞**。
- **第二階段 LKM 缺失**：執行流程在內核模組 (`ko`) 選擇階段中斷，因為本專案目前僅內嵌 Kernel 5.10（含）以上版本的模組（`dfroot-android12-5.10.ko` 至 `dfroot-android17-6.18.ko`），缺少針對 Kernel 5.4 的內核模組（`dfroot-android11-5.4.ko`）。

### 4. 如何編譯 Kernel 5.4 內核模組 (`dfroot-android11-5.4.ko`)
若要為 Kernel 5.4 裝置新增支援：
1. 取得該裝置（`5.4.233-qgki`）精確匹配的內核源碼與標頭檔 (`KDIR`)。
2. 使用 DDK / LLVM 工具鏈編譯 `lkm/dfroot.c`：
   ```bash
   cd lkm
   make -j$(nproc) KDIR=/path/to/kernel-source ARCH=arm64 LLVM=1
   ```
3. 將產出的 `dfroot.ko` 重新命名並放置於 `app/src/main/jni/ko/dfroot-android11-5.4.ko`。
4. 在 `app/src/main/jni/exp.c` (.incbin) 與 `app/src/main/jni/ko_select.h` 中註冊該新模組。

---

## [Simplified Chinese (简体中文)]

### 1. 设备信息
- **型号**：小米红米 12C (`22101317C`)
- **主板平台**：`holi` (Snapdragon 4 Gen 1 / SD695 家族)
- **Android 版本**：`13`
- **安全补丁日期**：`2023-11-01`
- **内核版本**：`5.4.233-qgki-gfd9e0cbf9fc3`
- **启动验证状态**：`green`
- **内核配置 (Kernel Config)**：
  - `CONFIG_XFRM=y`
  - `CONFIG_INET_ESP=y`
  - `CONFIG_INET6_ESP=y`
  - `# CONFIG_AF_RXRPC is not set`

### 2. Logcat 日志
```log
app version: 1.18
manufacturer: Xiaomi
model: 22101317C
android version: 13
security patch: 2023-11-01
kernel version: 5.4.233-qgki-gfd9e0cbf9fc3
=== setup ===
found ko_target: /vendor/lib64/libstagefrighthw.so
encap port: 37872
spi: 0x4a45d465
=== exploit (patching files) ===
patch: crash_dump64 <- splicehelper (1408 bytes)
patched 1408 bytes to /apex/com.android.runtime/bin/crash_dump64+0x0
uname -r is missing the Android version, trying system properties
ro.vendor.build.version.release = 11
ro.build.version.release = 13
vendor and system releases disagree, using vendor 11 over system 13
Unsupported kernel 5.4 android 11 - no embedded module for it
patch: ERROR - failed to patch files
=== exploit failed: failed to patch files ===
```

### 3. 技术分析
- **漏洞原语成功**：Logcat 清楚显示 `patched 1408 bytes to /apex/com.android.runtime/bin/crash_dump64+0x0` 执行成功且无验证错误。这证明了 **Linux Kernel 5.4 确实存在 DirtyFrag 的 IPsec 页面缓存写入漏洞**。
- **第二阶段 LKM 缺失**：执行流程在内核模块 (`ko`) 选择阶段中断，因为本项目目前仅内嵌 Kernel 5.10（含）以上版本的模块（`dfroot-android12-5.10.ko` 至 `dfroot-android17-6.18.ko`），缺少针对 Kernel 5.4 的内核模块（`dfroot-android11-5.4.ko`）。

### 4. 如何编译 Kernel 5.4 内核模块 (`dfroot-android11-5.4.ko`)
若要为 Kernel 5.4 设备新增支持：
1. 获取该设备（`5.4.233-qgki`）精确匹配的内核源码与头文件 (`KDIR`)。
2. 使用 DDK / LLVM 工具链编译 `lkm/dfroot.c`：
   ```bash
   cd lkm
   make -j$(nproc) KDIR=/path/to/kernel-source ARCH=arm64 LLVM=1
   ```
3. 将产出的 `dfroot.ko` 重命名并放置于 `app/src/main/jni/ko/dfroot-android11-5.4.ko`。
4. 在 `app/src/main/jni/exp.c` (.incbin) 与 `app/src/main/jni/ko_select.h` 中注册该新模块。

# Issue / Support Request: Kernel 5.4 QGKI Porting Experiment using Sesame-Root LKM on Redmi 12C (DirtyFrag)

## [English]

### 1. Overview & Context
This report documents an experimental porting attempt to run **DirtyFrag** on a Linux Kernel 5.4 device (**Xiaomi Redmi 12C / `sunstone`**, Kernel `5.4.233-qgki-gfd9e0cbf9fc3`, Android 13, SPL `2023-11-01`). 

By referencing **`Haoyu-UT/sesame-root`** (`BUNDLED_PROFILES_ZH.md` noting Kernel `5.4.233-qgki` support) and utilizing its bundled module (`5.4-line.ko`), we integrated it into DirtyFrag's LKM table as `dfroot-android11-5.4.ko` to test cross-project compatibility.

### 2. Device Information
- **Model**: Xiaomi Redmi 12C (`22101317C` / `sunstone`)
- **Android Version**: 13
- **Security Patch Level**: 2023-11-01
- **Kernel Version**: `5.4.233-qgki-gfd9e0cbf9fc3`
- **Platform**: Qualcomm `holi` (Snapdragon 4 Gen 1 family)

### 3. Logcat Trace (Experiment Result)
```log
12-11 14:31:07.986 29956 10982 I dfroot  : === setup ===
12-11 14:31:07.986 29956 10982 I dfroot  : found ko_target: /vendor/lib64/libstagefrighthw.so
12-11 14:31:07.986 29956 10982 I dfroot  : encap port: 43049
12-11 14:31:07.986 29956 10982 I dfroot  : spi: 0x30b0d750
12-11 14:31:07.986 29956 10982 I dfroot  : === exploit (patching files) ===
12-11 14:31:07.986 29956 10982 I dfroot  : patch: crash_dump64 <- splicehelper (1408 bytes)
12-11 14:31:07.996 29956 10982 I dfroot  : patched 1408 bytes to /apex/com.android.runtime/bin/crash_dump64+0x0
12-11 14:31:07.998 29956 10982 I dfroot  : Kernel 5.4 android11 -> Using KMI: android11-5.4
12-11 14:31:07.998 29956 10982 I dfroot  : patch: /vendor/lib64/libstagefrighthw.so <- dfroot.ko (10528 bytes)
12-11 14:31:09.757 29956 10982 I dfroot  : patched 10528 bytes to /vendor/lib64/libstagefrighthw.so+0x0
12-11 14:31:09.767 29956 10982 I dfroot  : BTI/PAC preamble at hook site, advancing +4
12-11 14:31:09.767 29956 10982 I dfroot  : Found: hook=0x634c0 shellcode=0xa7a28 len=464
12-11 14:31:09.767 29956 10982 I dfroot  : patch: /system/lib64/libc++.so <- shellcode (464 bytes)
12-11 14:31:09.777 29956 10982 I dfroot  : patched 464 bytes to /system/lib64/libc++.so+0xa7a28
12-11 14:31:09.777 29956 10982 I dfroot  : patch: /system/lib64/libc++.so <- trampoline (16 bytes)
12-11 14:31:09.778 29956 10982 I dfroot  : patched 16 bytes to /system/lib64/libc++.so+0x634c0
12-11 14:31:10.280 29956 10982 I dfroot  : === init  ===
12-11 14:31:10.280 29956 10982 I dfroot  : Triggering hook...
12-11 14:31:11.292 29956 10982 I dfroot  : libc++: loading custom module
```

### 4. Analysis & Request for Guidance
- **Successes**: The exploit primitive (`crash_dump64` page cache write via IPsec ESP) successfully patched memory. Furthermore, integrating `5.4-line.ko` as `dfroot-android11-5.4.ko` allowed DirtyFrag to successfully match KMI `android11-5.4`, patch `/vendor/lib64/libstagefrighthw.so`, hook `/system/lib64/libc++.so`, and reach **`libc++: loading custom module`**.
- **Challenges**: Execution halts after loading the custom module, likely due to symbol offset mismatches between the target device (`sunstone` / `holi`) and the compiled `5.4-line.ko` module.
- **Request**: We are seeking advice, symbol offset tuning guidance, or collaboration from the maintainers of **`Haoyu-UT/sesame-root`** and **`mitschud/DirtyFrag`** to achieve full root handoff on Kernel 5.4 QGKI devices.

---

## [Traditional Chinese (繁體中文)]

### 1. 概述與背景
本報告記錄了一項實驗性移植嘗試：在 **Linux Kernel 5.4 裝置（小米紅米 12C / `sunstone`**，核心 `5.4.233-qgki-gfd9e0cbf9fc3`，Android 13，安全補丁 `2023-11-01`）上執行 **DirtyFrag**。

透過參考 **`Haoyu-UT/sesame-root`**（其 `BUNDLED_PROFILES_ZH.md` 提及支援 `5.4.233-qgki`）並借用其內建的模組（`5.4-line.ko`），我們将其整合進 DirtyFrag 的模組表中並命名為 `dfroot-android11-5.4.ko` 進行跨專案相容性測試。

### 2. 裝置資訊
- **型號**：小米紅米 12C (`22101317C` / `sunstone`)
- **Android 版本**：13
- **安全修補程式日期**：2023-11-01
- **核心版本**：`5.4.233-qgki-gfd9e0cbf9fc3`
- **硬體平台**：高通 `holi` (Snapdragon 4 Gen 1 家族)

### 3. Logcat 紀錄（實驗結果）
```log
12-11 14:31:07.986 29956 10982 I dfroot  : === setup ===
12-11 14:31:07.986 29956 10982 I dfroot  : found ko_target: /vendor/lib64/libstagefrighthw.so
12-11 14:31:07.986 29956 10982 I dfroot  : encap port: 43049
12-11 14:31:07.986 29956 10982 I dfroot  : spi: 0x30b0d750
12-11 14:31:07.986 29956 10982 I dfroot  : === exploit (patching files) ===
12-11 14:31:07.986 29956 10982 I dfroot  : patch: crash_dump64 <- splicehelper (1408 bytes)
12-11 14:31:07.996 29956 10982 I dfroot  : patched 1408 bytes to /apex/com.android.runtime/bin/crash_dump64+0x0
12-11 14:31:07.998 29956 10982 I dfroot  : Kernel 5.4 android11 -> Using KMI: android11-5.4
12-11 14:31:07.998 29956 10982 I dfroot  : patch: /vendor/lib64/libstagefrighthw.so <- dfroot.ko (10528 bytes)
12-11 14:31:09.757 29956 10982 I dfroot  : patched 10528 bytes to /vendor/lib64/libstagefrighthw.so+0x0
12-11 14:31:09.767 29956 10982 I dfroot  : BTI/PAC preamble at hook site, advancing +4
12-11 14:31:09.767 29956 10982 I dfroot  : Found: hook=0x634c0 shellcode=0xa7a28 len=464
12-11 14:31:09.767 29956 10982 I dfroot  : patch: /system/lib64/libc++.so <- shellcode (464 bytes)
12-11 14:31:09.777 29956 10982 I dfroot  : patched 464 bytes to /system/lib64/libc++.so+0xa7a28
12-11 14:31:09.777 29956 10982 I dfroot  : patch: /system/lib64/libc++.so <- trampoline (16 bytes)
12-11 14:31:09.778 29956 10982 I dfroot  : patched 16 bytes to /system/lib64/libc++.so+0x634c0
12-11 14:31:10.280 29956 10982 I dfroot  : === init  ===
12-11 14:31:10.280 29956 10982 I dfroot  : Triggering hook...
12-11 14:31:11.292 29956 10982 I dfroot  : libc++: loading custom module
```

### 4. 分析與協助請求
- **成功之處**：漏洞原語（透過 IPsec ESP 進行 `crash_dump64` 頁面快取寫入）成功執行。此外，將 `5.4-line.ko` 作為 `dfroot-android11-5.4.ko` 引入後，DirtyFrag 成功匹配 `android11-5.4`、修補 `/vendor/lib64/libstagefrighthw.so`、Hook `/system/lib64/libc++.so`，並順利抵達 **`libc++: loading custom module`**。
- **面臨挑戰**：載入自定義模組後執行中斷，推測是由於目標裝置（`sunstone` / `holi`）與編譯該 `.ko` 時的內核符號偏移量存在差異。
- **請求**：我們誠摯希望能獲得來自 **`Haoyu-UT/sesame-root`** 與 **`mitschud/DirtyFrag`** 維護者的指導、符號偏移調整建議或協同合作，以在 Kernel 5.4 QGKI 裝置上實現完整的 Root 權限交接。

---

## [Simplified Chinese (简体中文)]

### 1. 概述与背景
本报告记录了一项实验性移植尝试：在 **Linux Kernel 5.4 设备（小米红米 12C / `sunstone`**，内核 `5.4.233-qgki-gfd9e0cbf9fc3`，Android 13，安全补丁 `2023-11-01`）上执行 **DirtyFrag**。

通过参考 **`Haoyu-UT/sesame-root`**（其 `BUNDLED_PROFILES_ZH.md` 提及支持 `5.4.233-qgki`）并借用其内置的模块（`5.4-line.ko`），我们将其整合进 DirtyFrag 的模块表中并命名为 `dfroot-android11-5.4.ko` 进行跨项目兼容性测试。

### 2. 设备信息
- **型号**：小米红米 12C (`22101317C` / `sunstone`)
- **Android 版本**：13
- **安全补丁日期**：2023-11-01
- **内核版本**：`5.4.233-qgki-gfd9e0cbf9fc3`
- **硬件平台**：高通 `holi` (Snapdragon 4 Gen 1 家族)

### 3. Logcat 日志（实验结果）
```log
12-11 14:31:07.986 29956 10982 I dfroot  : === setup ===
12-11 14:31:07.986 29956 10982 I dfroot  : found ko_target: /vendor/lib64/libstagefrighthw.so
12-11 14:31:07.986 29956 10982 I dfroot  : encap port: 43049
12-11 14:31:07.986 29956 10982 I dfroot  : spi: 0x30b0d750
12-11 14:31:07.986 29956 10982 I dfroot  : === exploit (patching files) ===
12-11 14:31:07.986 29956 10982 I dfroot  : patch: crash_dump64 <- splicehelper (1408 bytes)
12-11 14:31:07.996 29956 10982 I dfroot  : patched 1408 bytes to /apex/com.android.runtime/bin/crash_dump64+0x0
12-11 14:31:07.998 29956 10982 I dfroot  : Kernel 5.4 android11 -> Using KMI: android11-5.4
12-11 14:31:07.998 29956 10982 I dfroot  : patch: /vendor/lib64/libstagefrighthw.so <- dfroot.ko (10528 bytes)
12-11 14:31:09.757 29956 10982 I dfroot  : patched 10528 bytes to /vendor/lib64/libstagefrighthw.so+0x0
12-11 14:31:09.767 29956 10982 I dfroot  : BTI/PAC preamble at hook site, advancing +4
12-11 14:31:09.767 29956 10982 I dfroot  : Found: hook=0x634c0 shellcode=0xa7a28 len=464
12-11 14:31:09.767 29956 10982 I dfroot  : patch: /system/lib64/libc++.so <- shellcode (464 bytes)
12-11 14:31:09.777 29956 10982 I dfroot  : patched 464 bytes to /system/lib64/libc++.so+0xa7a28
12-11 14:31:09.777 29956 10982 I dfroot  : patch: /system/lib64/libc++.so <- trampoline (16 bytes)
12-11 14:31:09.778 29956 10982 I dfroot  : patched 16 bytes to /system/lib64/libc++.so+0x634c0
12-11 14:31:10.280 29956 10982 I dfroot  : === init  ===
12-11 14:31:10.280 29956 10982 I dfroot  : Triggering hook...
12-11 14:31:11.292 29956 10982 I dfroot  : libc++: loading custom module
```

### 4. 分析与协助请求
- **成功之处**：漏洞原语（通过 IPsec ESP 进行 `crash_dump64` 页面缓存写入）成功执行。此外，将 `5.4-line.ko` 作为 `dfroot-android11-5.4.ko` 引入后，DirtyFrag 成功匹配 `android11-5.4`、修补 `/vendor/lib64/libstagefrighthw.so`、Hook `/system/lib64/libc++.so`，并顺利抵达 **`libc++: loading custom module`**。
- **面临挑战**：加载自定义模块后执行中断，推测是由于目标设备（`sunstone` / `holi`）与编译该 `.ko` 时的内核符号偏移量存在差异。
- **请求**：我们诚挚希望能获得来自 **`Haoyu-UT/sesame-root`** 与 **`mitschud/DirtyFrag`** 维护者的指导、符号偏移调整建议或协同合作，以在 Kernel 5.4 QGKI 设备上实现完整的 Root 权限交接。

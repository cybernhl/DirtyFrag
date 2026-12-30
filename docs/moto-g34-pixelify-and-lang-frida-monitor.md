# Moto G34：Pixelify GPhotos 驗證與浪LIVE Frida 封包監聽紀錄

日期：2026-12-30
裝置：Moto G34 5G（`ZY32K37V77`），Android 14（API 34）
核心：`5.4.274-moto-00501-g81277149b75b`（CFI 核心）
相關文件：[`moto-g34-ci-cfi-fix.md`](moto-g34-ci-cfi-fix.md)、
[`moto-g34-android14-5.4.274-lkm-fix.md`](moto-g34-android14-5.4.274-lkm-fix.md)

## 1. 目的

1. 確認 `pixelify_gphotos_v4.1`（`balti.xposed.pixelifygooglephotos`）在
   Moto G34 + LSPosed 環境是否能正常作用。
2. 安裝浪LIVE APK（`https://assets.lang.live/apk/release.apk`，
   `com.lang.lang`）並以 Frida 驗證能否 hook 網路請求、擷取封包。

## 2. 環境元件

| 元件 | 版本 / 狀態 | 說明 |
| --- | --- | --- |
| Magisk / Zygisk Next | 已啟用 | `/data/adb/modules/zygisksu` |
| LSPosed | v2.2.3 (7982) | `/data/adb/modules/zygisk_lsposed` |
| LSPosed Manager | 2.2.3 | `org.lsposed.manager`（由模組內 `manager.apk` 安裝） |
| Pixelify GPhotos | 4.1 | `balti.xposed.pixelifygooglephotos` |
| Google Photos | 8.4.0.1038368332 | `com.google.android.apps.photos`（模組作用對象） |
| 浪LIVE | 6.6.9.10（versionCode 2377） | `com.lang.lang`，`targetSdk=36` |
| frida-server | 17.32.3（arm64） | 裝置端 `/data/local/tmp/frida-server` |
| Frida 客戶端 | 17.32.3（macOS） | Python venv：`/tmp/frida-work/venv` |
| frida-tools | 14.13.2 | 僅供參考；實測以 Python API 腳本操作 |

## 3. Pixelify GPhotos 驗證（成功）

### 3.1 安裝與啟用

1. 先前環境中 LSPosed 框架已運行，但裝置上沒有 Manager App，
   無法設定模組作用範圍。由模組目錄取出並安裝：

   ```bash
   adb pull /data/adb/modules/zygisk_lsposed/manager.apk
   adb install manager.apk
   # 取得 manager.apk 的另一種方式：adb shell su -c 'cp /data/adb/modules/zygisk_lsposed/manager.apk /sdcard/'
   ```

2. 在 LSPosed Manager 中啟用 `balti.xposed.pixelifygooglephotos`，
   作用範圍勾選 `com.google.android.apps.photos`。
3. 強制停止並重新啟動 Google Photos。

### 3.2 驗證證據

以 root 讀取 LSPosed 模組日誌
`/data/adb/lspd/log/modules_*.log`，確認 Pixelify 已被注入
Google Photos 行程並套用偽裝：

```text
(com.google.android.apps.photos)[balti.xposed.pixelifygooglephotos,...]
PixelifyGooglePhotos: Loaded FeatureSpoofer for com.google.android.apps.photos
PixelifyGooglePhotos: Loaded DeviceSpoofer for com.google.android.apps.photos
PixelifyGooglePhotos: Device spoof: Pixel 5
PixelifyGooglePhotos: Feature flags init: DEFAULT SET
PixelifyGooglePhotos: Pass TRUE for feature flags: [com.google.android.apps.photos.NEXUS_PRELOAD,
  com.google.android.apps.photos.nexus_preload,
  com.google.android.feature.PIXEL_EXPERIENCE,
  com.google.android.apps.photos.PIXEL_PRELOAD,
  com.google.android.apps.photos.PIXEL_2016_PRELOAD,
  com.google.android.feature.PIXEL_2017_EXPERIENCE,
  com.google.android.apps.photos.PIXEL_2017_PRELOAD,
  ... PIXEL_2020_PRELOAD]
PixelifyGooglePhotos: Pass FALSE for feature flags: [PIXEL_2021_MIDYEAR_EXPERIENCE, ...]
```

結論：`pixelify_gphotos_v4.1` **正常作用**，Google Photos 行程內已
成功偽裝為 Pixel 5，並將 Pixel 專屬照片功能旗標（`PIXEL_PRELOAD`、
`PIXEL_EXPERIENCE` 等）設為 `TRUE`。

> 備註：Pixel 5 為模組預設值；後續已改為 Pixel XL 以取得原始畫質無限
> 備份，詳見第 5 節。

## 4. 浪LIVE 安裝與 Frida 封包監聽（成功）

### 4.1 安裝 APK

- APK 下載：`https://assets.lang.live/apk/release.apk`
  （直接以 `curl` 會經代理得到 403，改用瀏覽器下載至
  `/Users/skpackage/Downloads/release.apk`，約 256 MB）。
- 安裝後套件為 `com.lang.lang`，版本 6.6.9.10。

### 4.2 Frida 環境與注意事項

1. 裝置端啟動 `frida-server`（需 root）：

   ```bash
   adb shell su -c 'nohup /data/local/tmp/frida-server >/data/local/tmp/frida.log 2>&1 &'
   ```

   `frida-server` 為手動啟動，**裝置重開機後需重新執行**。

2. Frida 客戶端版本需與裝置端一致（17.32.3）。實測 Mac 端在
   agent 執行沙箱中呼叫 Frida Python API 會發生 SIGSEGV
   （`_frida.abi3.so` 於 `frida-main-loop`），原因是沙箱限制，
   **需以完整網路權限（`full_network`）執行**，並非裝置或 USB 問題。

3. Android 14 上 `dev.spawn(['com.lang.lang'])` 會失敗
   （`PackageManager.queryIntentActivities` NullPointerException），
   因此改用 ADB 啟動 App 後以 `dev.attach(pid)` 附加：

   ```bash
   adb shell 'monkey -p com.lang.lang -c android.intent.category.LAUNCHER 1'
   adb shell pidof com.lang.lang
   ```

4. Frida 17 的獨立腳本需透過 `frida-compile` 搭配
   `frida-java-bridge` 編譯，腳本內 `import Java from "frida-java-bridge"`，
   否則會出現 `ReferenceError: 'Java' is not defined`。

### 4.3 Hook 腳本

工作目錄：`/tmp/frida-work/agent/`

- `hook_net.js`：hook `java.net.URL.openConnection` 與
  `com.android.okhttp.internal.huc.HttpURLConnectionImpl`
  （`getResponseCode` / `getInputStream` / `getOutputStream` /
  `setRequestProperty` / `setRequestMethod`）。
- `hook_cronet.js`：hook Android 系統 Cronet
  （`android.net.http.internal.org.chromium.net.impl.CronetUrlRequest`
  與 `CronetBidirectionalStream`）的 `start`、`onResponseStarted` /
  `onResponseHeadersReceived`、`onReadCompleted`、`onError`，
  可涵蓋 HTTP/2 / QUIC 流量。
- 以 `frida-compile` 編譯為 `hook_net.compiled.js`、
  `hook_cronet.compiled.js`；由 `/tmp/frida-work/run.py` 透過 USB
  附加至 PID 並印出 `send()` 訊息。

Hook 的核心邏輯示意：

```js
import Java from "frida-java-bridge";

setImmediate(function () {
  Java.perform(function () {
    var URL = Java.use('java.net.URL');
    URL.openConnection.overload().implementation = function () {
      send({ tag: 'URL.openConnection', msg: this.toString() });
      return this.openConnection();
    };

    var H = Java.use('com.android.okhttp.internal.huc.HttpURLConnectionImpl');
    H.getResponseCode.overload().implementation = function () {
      var url = this.getURL().toString();
      var code = this.getResponseCode();
      send({ tag: 'HttpURLConnection', msg: 'GET ' + url + ' -> ' + code });
      return code;
    };
    H.setRequestProperty.overload('java.lang.String', 'java.lang.String').implementation =
      function (k, v) {
        send({ tag: 'HttpURLConnection.hdr',
               msg: this.getURL().toString() + ' ' + k + ': ' + v });
        return this.setRequestProperty(k, v);
      };
    // getInputStream / getOutputStream / setRequestMethod 同理
  });
});
```

### 4.4 實測擷取結果

附加到浪LIVE 行程後，掛載訊息：

```text
[hook] Java.perform entered
[hook] URL.openConnection hooked
[hook] HttpURLConnectionImpl hooked
[hook] CronetUrlRequest hooked
[hook] CronetBidirectionalStream hooked
```

啟動浪LIVE 並在登入頁點擊「用 Google 登入」後，擷取到實際請求：

```text
[URL.openConnection] https://z8a4oj.launches.appsflyersdk.com/api/v6.17/androidevent?app_id=com.lang.lang&buildnumber=6.17.6
[HttpURLConnection.method] https://z8a4oj.launches.appsflyersdk.com/api/v6.17/androidevent?app_id=com.lang.lang&buildnumber=6.17.6 POST
[HttpURLConnection.hdr] https://z8a4oj.launches.appsflyersdk.com/api/v6.17/androidevent?app_id=com.lang.lang&buildnumber=6.17.6 Content-Length: 1784
[HttpURLConnection.out] https://z8a4oj.launches.appsflyersdk.com/api/v6.17/androidevent?app_id=com.lang.lang&buildnumber=6.17.6
[HttpURLConnection] GET https://z8a4oj.launches.appsflyersdk.com/api/v6.17/androidevent?app_id=com.lang.lang&buildnumber=6.17.6 -> 200
[HttpURLConnection.in] https://z8a4oj.launches.appsflyersdk.com/api/v6.17/androidevent?app_id=com.lang.lang&buildnumber=6.17.6
```

另有 Chromium/Cronet 以外的請求亦曾攔到
`GET https://firebaselogging-pa.googleapis.com/v1/firelog/legacy/batchlog -> 200`
（Google 登入流程觸發）。

### 4.5 目前能力與限制

| 項目 | 狀態 |
| --- | --- |
| 應用層 HTTP/HTTPS（`HttpURLConnection` / `URL`） | **可攔截**：URL、方法、標頭、request body 串流、狀態碼、response body 串流 |
| Cronet（HTTP/2 / QUIC） | Hook 已成功掛載（`CronetUrlRequest`、`CronetBidirectionalStream`），尚待實際 Cronet 流量出現以檢視 body |
| 目前擷取層級 | Java 應用層（已解密資料），非 TLS 原始封包或 pcap |
| 如需 TLS 層 / pcap | 可追加 native hook（BoringSSL `SSL_read` / `SSL_write`）或裝置端 `tcpdump` |

> 備註：`appsflyersdk.com` 請求中的 `buildnumber=6.17.6` 為 SDK 上報欄位，
> 與 APK `versionName=6.6.9.10` 不同，屬 App 上報內容，非安裝版本。

## 5. Pixel XL 無限備份驗證（2026-12-30 追加）

> 目標：確認 Pixelify GPhotos 偽裝為 Pixel XL 後，Google Photos
> 能享有「原始畫質、無限空間」的備份，而非僅顯示 15 GB 方案。

### 5.1 模組設定改為 Pixel XL

Pixelify 偏好設定檔位於：

```text
/data/misc/apexdata/11de56a2-5cba-4dc6-b143-9ebfb75f212b/prefs/balti.xposed.pixelifygooglephotos/prefs.xml
```

內容需為：

```xml
<?xml version='1.0' encoding='utf-8' standalone='yes' ?>
<map>
    <int name="PREF_LAST_VERSION" value="5" />
    <string name="PREF_DEVICE_TO_SPOOF">Pixel XL</string>
    <set name="PREF_SPOOF_FEATURES_LIST">
        <string>Pixel 2016</string>
    </set>
</map>
```

LSPosed 模組日誌確認已套用：

```text
PixelifyGooglePhotos: Device spoof: Pixel XL
PixelifyGooglePhotos: Pass TRUE for feature flags: [com.google.android.apps.photos.NEXUS_PRELOAD,
  com.google.android.apps.photos.nexus_preload,
  com.google.android.feature.PIXEL_EXPERIENCE,
  com.google.android.apps.photos.PIXEL_PRELOAD,
  com.google.android.apps.photos.PIXEL_2016_PRELOAD]
PixelifyGooglePhotos: Pass FALSE for feature flags: [PIXEL_2017_EXPERIENCE, ... PIXEL_2021_PRELOAD]
```

文件權限需為 **`666`**（`u0_a334:u0_a334`、SELinux context `u:object_r:lsposed_file:s0`）：

```bash
adb shell su -c 'chmod 666 /data/misc/apexdata/11de56a2-5cba-4dc6-b143-9ebfb75f212b/prefs/balti.xposed.pixelifygooglephotos/prefs.xml'
```

> 注意：若把 `prefs.xml` 權限設成 `660`，`com.google.android.apps.photos`
> 行程會讀不到設定，並**默默回退成預設的 Pixel 5**（日誌出現
> `Device spoof: Pixel 5`），造成原始畫質備份改為計入配額。

### 5.2 清除快取與重啟

```bash
adb shell 'am force-stop com.google.android.apps.photos'
adb shell 'su -c "rm -rf /data/data/com.google.android.apps.photos/cache/* /data/data/com.google.android.apps.photos/code_cache/*"'
adb shell 'monkey -p com.google.android.apps.photos -c android.intent.category.LAUNCHER 1'
```

### 5.3 驗證結果

| 檢查項目 | 結果 |
| --- | --- |
| LSPosed 日誌 | `Device spoof: Pixel XL`、`PIXEL_2016_PRELOAD` 等旗標為 `TRUE` |
| 備份設定 → 畫質 | **原始** |
| 開啟備份提示文案 | 「相片和影片會以**原始畫質**備份，這部裝置上備份的內容**不會計入儲存空間配額**。」 |
| 相片詳細資料（關於） | `已備份`、`原始畫質`、**「該項目不占用帳戶儲存空間。瞭解詳情」** |
| 實際備份 1.92 MB + 3.00 MB 兩張測試圖 | 備份完成，帳戶已使用量維持 **4.15 MB 不變**（未計入配額） |
| 用戶資料頁配額條 | 仍顯示「已使用 X% (共 15 GB)」 |

**結論與釐清：**

- Google Photos 用戶資料頁的「共 15 GB」是 **Google 帳戶的基礎總配額**
  （Gmail、Drive、相簿共用），**不是** Pixel 無限備份的計量。
  即使是真實 Pixel XL，該頁同樣顯示 15 GB；這是正常現象，不是偽裝失敗。
- Pixel XL 的無限備份體現在：
  1. 備份畫質鎖為「原始」且提示「不會計入儲存空間配額」；
  2. 相片詳細資料顯示「該項目不占用帳戶儲存空間」；
  3. 上傳大檔後帳戶已使用量不成長。
- 判定是否生效，應以上述三點為準，而非期待用戶資料頁顯示「無限」。

### 5.4 測試中發現的附帶問題

1. **測試相片位置**：Photos 只會索引 `MediaStore` 內的檔案。直接
   `adb push` 到 `/sdcard/Pictures` 需再透過
   `MEDIA_SCANNER_SCAN_FILE` 掃描，或放到 `/sdcard/DCIM/Camera/`
   才會被 Google Photos 偵測到。
2. **Pixel 5 預設狀態**：Pixel 5 偽裝僅提供「無限儲存空間節省畫質」，
   原始畫質（原始）上傳會計入配額；實測 Pixel 5 模式下 4.32 MB 圖片
   使已使用量由 36.54 KB 增加至 4.15 MB。務必確認日誌為 Pixel XL。
3. **驗證後清理**：測試相片已於 Photos 中永久刪除（清空垃圾桶），
   本機測試檔與 MediaStore 紀錄已清除。帳戶顯示的 4.15 MB 為 Pixel 5
   測試上傳遺留，Google 伺服器端配額更新可能延遲後回落。
4. **Pixelify 偏好設定權限**：見 5.1，須為 `666`。

## 6. 結論

1. `pixelify_gphotos_v4.1` 在 Moto G34 + LSPosed 環境**驗證成功**，
   Google Photos 已偽裝為 Pixel XL 且 Pixel 2016 功能旗標為 `TRUE`。
2. Pixel XL 無限原始畫質備份**實測生效**：上傳大檔不計入帳戶配額，
   相片詳細資料顯示「該項目不占用帳戶儲存空間」；用戶資料頁的
   15 GB 為帳戶基礎總配額，屬正常顯示。
3. 浪LIVE（`com.lang.lang`）已安裝，透過 Frida 17.32.3
   `attach(pid)` 搭配 `frida-java-bridge` 編譯腳本，**成功 hook 並擷取
   網路請求封包**（URL、method、headers、串流與狀態碼）。
4. 本次驗證未修改任何 App 原始碼；專案內程式碼變更僅有
   [`moto-g34-ci-cfi-fix.md`](moto-g34-ci-cfi-fix.md) 所述的 CI workflow 修正。

# CI 5.4 LKM CFI 建置修正紀錄

日期：2026-12-30
相關文件：[`moto-g34-android14-5.4.274-lkm-fix.md`](moto-g34-android14-5.4.274-lkm-fix.md)

## 1. 問題

`.github/workflows/build.yml`（`build-lkms-5-4`）與
`lkm/.github/workflows/build-dfroot.yml`（`build-dfroot-54`）在建置前會無條件
以 `sed` 關閉：

- `CONFIG_LTO_CLANG`
- `CONFIG_THINLTO`
- `CONFIG_LTO`
- `CONFIG_CFI_CLANG`（僅 DirtyFrag main repo workflow）
- `CONFIG_CFI_PERMISSIVE`（僅 DirtyFrag main repo workflow）

但 Moto G34（5.4.274、5.4.295 等）及所有 5.4 裝置 config 都帶有
`CONFIG_CFI_CLANG=y`，產出的 LKM 缺少 `__cfi_check` / `.cfi_jt`，
在 CFI 核心上載入會卡住並 timeout（v1.19d release APK 的 9,616 bytes
非 CFI LKM 即為此例）。

另外 `moto-g34-274` matrix 的 `config_file` 指向 5.4.254 的
`fogos-5.4.254-moto-00509-g37ced30109f0-config`，而非該核心實際的
`fogos-5.4.274-config`。

## 2. 修改檔案總覽

| Repo / 檔案 | 狀態 | 修改說明 |
| --- | --- | --- |
| `DirtyFrag/.github/workflows/build.yml` | 修改 | 5.4 LKM job 保留 CFI 核心的 LTO/CFI；修正 5.4.274 config 路徑；新增 CFI metadata 檢查 |
| `lkm/.github/workflows/build-dfroot.yml` | 修改 | 同上（lkm submodule，commit `1760e25`） |
| `DirtyFrag/lkm` submodule pointer | 更新 | 指向 `1760e25` |
| `docs/moto-g34-ci-cfi-fix.md` | 新增 | 本修改文檔 |

## 3. 修正內容

### 3.1 依裝置 config 決定是否保留 LTO/CFI

兩個 workflow 的 5.4 job 都改為：

```bash
if grep -q '^CONFIG_CFI_CLANG=y' .config; then
  echo "Device config enables CONFIG_CFI_CLANG; preserving LTO/ThinLTO/CFI"
else
  # 原本的停用 LTO/CFI sed 保留給非 CFI 裝置
fi
```

目前 lkm 內所有 5.4 裝置 config 都有 `CONFIG_CFI_CLANG=y`，因此皆會以
LTO + ThinLTO + CFI 編譯。所有 5.4 `make olddefconfig / modules_prepare / modules`
步驟加上 `LLVM_IAS=1`，與先前實機驗證過的 Clang 11.0.2 LTO+CFI 建置方式一致。

### 3.2 修正 moto-g34-274 config 路徑

- `build.yml`：`lkm/devices/moto-g34/5.4.274-moto-00501-g81277149b75b/fogos-5.4.274-config`
- `build-dfroot.yml`：`devices/moto-g34/5.4.274-moto-00501-g81277149b75b/fogos-5.4.274-config`

### 3.3 產出 LKM 的 CFI metadata 強制檢查

兩者的 vermagic 檢查 inline Python 區塊擴充為同時掃描 ELF sections；若
`/tmp/linux-5.4/.config` 含有 `CONFIG_CFI_CLANG=y`，要求產出的 `.ko`
必須同時包含 `__cfi_check`、`.cfi_jt` 以及帶 `cfi` 的 section，否則
`sys.exit("::error::CFI metadata missing ...")` 讓 job 失敗，避免再次上傳
無法在 CFI 核心載入的 LKM。

## 4. 驗證

- Ruby `YAML.load_file` 驗證兩個 workflow 語法通過。
- 預期 GitHub Actions 於 push 後執行，結果見 GitHub Actions 紀錄。

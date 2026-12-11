# Xiaomi Redmi 12C (sunstone) Kernel 5.4.233 LKM Compilation Plan

## [Overview]
Target Device: Xiaomi Redmi 12C (`22101317C` / `sunstone`)  
Target Kernel: `5.4.233-qgki-gfd9e0cbf9fc3`  
Target Platform: Qualcomm Snapdragon 4 Gen 1 / SD695 (`holi`)  
Goal: Compile a dedicated `dfroot-android11-5.4.ko` kernel module for DirtyFrag exploitation using Xiaomi kernel source.

---

## [Environment & Tools Requirements]
- **OS**: Linux (Ubuntu 22.04 LTS) or macOS with Docker.
- **COMPILER (STRICT REQUIREMENT)**: **Android Clang 11.0.2** (`r383902b1` / `6877366`).
  > **CRITICAL**: Do **NOT** use NDK Clang r28. The kernel configuration has `CONFIG_CFI_CLANG=y` enabled without permissive mode. Newer Clang versions (like r28) generate mismatched CFI function type hashes (`cfi_type_hash`), causing an immediate Kernel Panic on function invocation.
- **Build Tools**: `make`, `llvm-objcopy`, `aarch64-linux-gnu-` toolchain.
- **Target Kernel Source**: Xiaomi `sunstone` / `earth` kernel source tree.

---

## [Directory Layout Configuration]
```text
kw54/
├── lkm/
│   ├── dfroot.c
│   └── Makefile
└── xiaomi/
    └── build_plan_xiaomi.md (this document)
```

---

## [CRITICAL: Vermagic & LOCALVERSION Alignment Rule]
To match the exact `vermagic` string `5.4.233-qgki-gfd9e0cbf9fc3`:

> **WARNING**: Do **NOT** change `SUBLEVEL` in the root `Makefile`. Modifying `SUBLEVEL` alters the `LINUX_VERSION_CODE` macro, breaking conditional compilation in kernel struct headers.

Instead, set `CONFIG_LOCALVERSION` in `.config` / `LOCALVERSION` in `Makefile` to align the full string:
```makefile
# In .config or Makefile
CONFIG_LOCALVERSION="-qgki-gfd9e0cbf9fc3"
```

---

## [Step-by-Step Execution Plan for Local AI Agent]

### Step 1: Align LOCALVERSION & Prepare Configuration
```bash
cd /path/to/xiaomi-kernel-source

# 1. Load exact sunstone config from backup
zcat /path/to/sunstone-5.4.233-config.gz > .config

# 2. Ensure CONFIG_LOCALVERSION matches target string
sed -i 's/^CONFIG_LOCALVERSION=.*/CONFIG_LOCALVERSION="-qgki-gfd9e0cbf9fc3"/' .config

# 3. Update .config dependencies
make ARCH=arm64 CC=/path/to/clang-11/bin/clang CLANG_TRIPLE=aarch64-linux-gnu- LLVM=1 olddefconfig

# 4. Prepare module headers (takes < 15 seconds)
make ARCH=arm64 CC=/path/to/clang-11/bin/clang CLANG_TRIPLE=aarch64-linux-gnu- LLVM=1 modules_prepare
```

### Step 2: Compile `dfroot.ko` Module
```bash
# Navigate to kw54/lkm directory
cd /path/to/DirtyFrag/kw54/lkm

# Compile dfroot.c using Clang 11.0.2 against prepared Xiaomi kernel headers
make -C /path/to/xiaomi-kernel-source M=$(pwd) ARCH=arm64 CC=/path/to/clang-11/bin/clang CLANG_TRIPLE=aarch64-linux-gnu- LLVM=1 modules
```

### Step 3: Strip & Optimize LKM Binary
```bash
llvm-objcopy --strip-unneeded \
    -R .comment -R .note.gnu.property \
    -R .note.Linux -R .note.GNU-stack \
    -R .BTF -R .BTF.base -R .llvm_addrsig \
    dfroot.ko dfroot-android11-5.4.ko
```

### Step 4: Integrate Output into DirtyFrag Project
1. Copy `dfroot-android11-5.4.ko` to `app/src/main/jni/ko/dfroot-android11-5.4.ko`.
2. Register in `app/src/main/jni/CMakeLists.txt`:
   ```cmake
   set(KO_FILES "${JNI_DIR}/ko/dfroot-android11-5.4.ko" ...)
   ```
3. Register in `app/src/main/jni/exp.c`:
   ```c
   ".global dfroot_ko_11_5_4_start\n.global dfroot_ko_11_5_4_end\n"
   "dfroot_ko_11_5_4_start:\n.incbin \"ko/dfroot-android11-5.4.ko\"\ndfroot_ko_11_5_4_end:\n"
   ```
4. Register in `app/src/main/jni/ko_select.h`:
   ```c
   extern char dfroot_ko_11_5_4_start[], dfroot_ko_11_5_4_end[];
   {11, 5, 4, dfroot_ko_11_5_4_start, dfroot_ko_11_5_4_end},
   ```

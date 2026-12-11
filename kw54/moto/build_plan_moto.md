# Motorola Moto G34 5G (fogos) Kernel 5.4.274 LKM Compilation Plan

## [Overview]
Target Device: Motorola Moto G34 5G (`fogos` / `XT2363-3`)  
Target Kernel: `5.4.274-moto-00501-g81277149b75b`  
Target Platform: Qualcomm Snapdragon 695 (`holi`)  
Goal: Fast-compile a dedicated `dfroot-android14-5.4.ko` kernel module for DirtyFrag exploitation without building the entire kernel/drivers.

---

## [Environment & Tools Requirements]
- **OS**: Linux (Ubuntu 22.04 LTS) or macOS with Docker.
- **COMPILER (STRICT REQUIREMENT)**: **Android Clang 11.0.2** (`r383902b1` / `6877366`).
  > **CRITICAL**: Do **NOT** use NDK Clang r28. Kernel configurations with `CONFIG_CFI_CLANG=y` generate Clang-version-dependent CFI function type hashes (`cfi_type_hash`). Mismatched Clang versions cause immediate Kernel Panics upon calling functions like `usermodehelper` or `kprobes`.
- **Build Tools**: `make`, `llvm-objcopy`, `aarch64-linux-gnu-` toolchain.
- **Target Kernel Source**: Motorola `kernel/msm-5.4` source tree (`fogos` branch).

---

## [Directory Layout Configuration]
```text
kw54/
├── lkm/
│   ├── dfroot.c
│   └── Makefile
└── moto/
    └── build_plan_moto.md (this document)
```

---

## [Step-by-Step Execution Plan for Local AI Agent]

### Step 1: Prepare Kernel Configuration & Headers
Do NOT build the full kernel image or drivers (`camera.ko`, `gpu.ko`, etc.). Only prepare kernel headers and module interfaces.

```bash
cd /path/to/motorola-kernel-source

# 1. Apply Moto G34 default configuration
cp arch/arm64/configs/fogos_defconfig .config

# 2. Update .config with default choices
make ARCH=arm64 CC=/path/to/clang-11/bin/clang CLANG_TRIPLE=aarch64-linux-gnu- LLVM=1 olddefconfig

# 3. Prepare module dependencies and headers (takes < 15 seconds)
make ARCH=arm64 CC=/path/to/clang-11/bin/clang CLANG_TRIPLE=aarch64-linux-gnu- LLVM=1 modules_prepare
```

### Step 2: Compile `dfroot.ko` Module
```bash
# Navigate to kw54/lkm directory
cd /path/to/DirtyFrag/kw54/lkm

# Compile dfroot.c using Clang 11.0.2 against prepared Motorola kernel headers
make -C /path/to/motorola-kernel-source M=$(pwd) ARCH=arm64 CC=/path/to/clang-11/bin/clang CLANG_TRIPLE=aarch64-linux-gnu- LLVM=1 modules
```

### Step 3: Strip & Optimize LKM Binary
```bash
llvm-objcopy --strip-unneeded \
    -R .comment -R .note.gnu.property \
    -R .note.Linux -R .note.GNU-stack \
    -R .BTF -R .BTF.base -R .llvm_addrsig \
    dfroot.ko dfroot-android14-5.4.ko
```

### Step 4: Integrate Output into DirtyFrag Project
1. Copy `dfroot-android14-5.4.ko` to `app/src/main/jni/ko/dfroot-android14-5.4.ko`.
2. Register in `app/src/main/jni/CMakeLists.txt`:
   ```cmake
   set(KO_FILES "${JNI_DIR}/ko/dfroot-android14-5.4.ko" ...)
   ```
3. Register in `app/src/main/jni/exp.c`:
   ```c
   ".global dfroot_ko_14_5_4_start\n.global dfroot_ko_14_5_4_end\n"
   "dfroot_ko_14_5_4_start:\n.incbin \"ko/dfroot-android14-5.4.ko\"\ndfroot_ko_14_5_4_end:\n"
   ```
4. Register in `app/src/main/jni/ko_select.h`:
   ```c
   extern char dfroot_ko_14_5_4_start[], dfroot_ko_14_5_4_end[];
   {14, 5, 4, dfroot_ko_14_5_4_start, dfroot_ko_14_5_4_end},
   ```

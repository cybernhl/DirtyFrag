import os, struct

files = [
    ("DirtyFrag/ref (libkernelpatch.so)", "/Users/neo.chang/Documents/AndroidStudioProjects/DirtyFrag/ref/app/src/main/jniLibs/arm64-v8a/libkernelpatch.so"),
    ("DirtyFrag/ref (5.4.254-00513-kernelpatch.so)", "/Users/neo.chang/Documents/AndroidStudioProjects/DirtyFrag/ref/app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.254-00513-kernelpatch.so"),
    ("DirtyFrag/ref (5.4.254-moto-00509-kernelpatch.so)", "/Users/neo.chang/Documents/AndroidStudioProjects/DirtyFrag/ref/app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.254-moto-00509-kernelpatch.so"),
    ("DirtyFrag/ref (5.4.274-moto-00501-kernelpatch.so)", "/Users/neo.chang/Documents/AndroidStudioProjects/DirtyFrag/ref/app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.274-moto-00501-kernelpatch.so"),
    ("DirtyFrag2 (libkernelpatch.so)", "/Users/neo.chang/Documents/AndroidStudioProjects/DirtyFrag2/app/src/main/jniLibs/arm64-v8a/libkernelpatch.so"),
    ("DirtyFrag2 (5.4.254-00513-kernelpatch.so)", "/Users/neo.chang/Documents/AndroidStudioProjects/DirtyFrag2/app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.254-00513-kernelpatch.so"),
    ("DirtyFrag2 (5.4.254-moto-00509-kernelpatch.so)", "/Users/neo.chang/Documents/AndroidStudioProjects/DirtyFrag2/app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.254-moto-00509-kernelpatch.so"),
    ("DirtyFrag2 (5.4.274-moto-00501-kernelpatch.so)", "/Users/neo.chang/Documents/AndroidStudioProjects/DirtyFrag2/app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.274-moto-00501-kernelpatch.so"),
    ("DirtyFrag2 (lkm/dfroot.ko)", "/Users/neo.chang/Documents/AndroidStudioProjects/DirtyFrag2/lkm/dfroot.ko"),
    ("DirtyFrag2 (dfroot-5.4.274.ko)", "/Users/neo.chang/Documents/AndroidStudioProjects/DirtyFrag2/app/src/main/jni/ko/dfroot-android14-motog34-5.4.274.ko"),
    ("DirtyFrag2 (dfroot-5.4.254-00513.ko)", "/Users/neo.chang/Documents/AndroidStudioProjects/DirtyFrag2/app/src/main/jni/ko/dfroot-android14-motog34-5.4.254-00513.ko"),
    ("DirtyFrag/ref (dfroot-5.4.274.ko)", "/Users/neo.chang/Documents/AndroidStudioProjects/DirtyFrag/ref/app/src/main/jni/ko/dfroot-android14-motog34-5.4.274.ko"),
    ("DirtyFrag/ref (dfroot-5.4.254-00513.ko)", "/Users/neo.chang/Documents/AndroidStudioProjects/DirtyFrag/ref/app/src/main/jni/ko/dfroot-android14-motog34-5.4.254-00513.ko")
]

for label, f in files:
    print(f"[{label}] -> {f}")
    if not os.path.exists(f):
        print("  FILE NOT FOUND\n")
        continue
    with open(f, "rb") as fh:
        content = fh.read()

    # Parse ELF to find .modinfo section content
    try:
        class_type = content[4]
        endian = content[5]
        fmt_end = '<' if endian == 1 else '>'
        e_shoff = struct.unpack_from(fmt_end + 'Q', content, 40)[0]
        e_shentsize = struct.unpack_from(fmt_end + 'H', content, 58)[0]
        e_shnum = struct.unpack_from(fmt_end + 'H', content, 60)[0]
        e_shstrndx = struct.unpack_from(fmt_end + 'H', content, 62)[0]

        shstrtab_offset = e_shoff + e_shstrndx * e_shentsize
        sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size = struct.unpack_from(fmt_end + 'IIQQQQ', content, shstrtab_offset)[:6]
        strtab_data = content[sh_offset:sh_offset+sh_size]

        modinfo_data = None
        for i in range(e_shnum):
            sh_off_i = e_shoff + i * e_shentsize
            name_idx, s_type, s_flags, s_addr, s_offset, s_size = struct.unpack_from(fmt_end + 'IIQQQQ', content, sh_off_i)[:6]
            name_end = strtab_data.find(b'\x00', name_idx)
            sname = strtab_data[name_idx:name_end].decode('latin1', errors='ignore') if name_end != -1 else ""
            if sname == '.modinfo':
                modinfo_data = content[s_offset:s_offset+s_size]
                break

        if modinfo_data:
            # null-separated or zero-padded strings
            parts = [p.decode('latin1', errors='ignore') for p in modinfo_data.split(b'\x00') if p]
            print("  .modinfo fields:", parts)
        else:
            print("  .modinfo section not found")
    except Exception as e:
        print("  Error parsing ELF:", e)
    print()

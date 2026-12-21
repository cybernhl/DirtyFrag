import os, struct

files = [
    "./ref/app/src/main/jniLibs/arm64-v8a/libkernelpatch.so",
    "./ref/app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.254-00513-kernelpatch.so",
    "./ref/app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.254-moto-00509-kernelpatch.so",
    "./ref/app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.274-moto-00501-kernelpatch.so",
    "./app/src/main/jniLibs/arm64-v8a/libkernelpatch.so",
    "./app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.254-00513-kernelpatch.so",
    "./app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.254-moto-00509-kernelpatch.so",
    "./app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.274-moto-00501-kernelpatch.so",
    "./lkm/dfroot.ko",
    "./app/src/main/jni/ko/dfroot-android14-motog34-5.4.274.ko",
    "./app/src/main/jni/ko/dfroot-android14-motog34-5.4.254-00513.ko",
    "./ref/app/src/main/jni/ko/dfroot-android14-motog34-5.4.274.ko",
    "./ref/app/src/main/jni/ko/dfroot-android14-motog34-5.4.254-00513.ko"
]

def get_strings(data, min_len=4):
    result = []
    current = bytearray()
    for b in data:
        if 32 <= b <= 126:
            current.append(b)
        else:
            if len(current) >= min_len:
                result.append(current.decode('latin1', errors='ignore'))
            current = bytearray()
    if len(current) >= min_len:
        result.append(current.decode('latin1', errors='ignore'))
    return result

for f in files:
    print("="*80)
    print(f"File: {f}")
    if not os.path.exists(f):
        print("Status: NOT FOUND")
        continue
    size = os.path.getsize(f)
    print(f"Size: {size} bytes")

    with open(f, "rb") as fh:
        content = fh.read()

    if len(content) < 4 or content[:4] != b'\x7fELF':
        print("Not a valid ELF file")
        continue

    class_type = content[4]
    endian = content[5]
    fmt_end = '<' if endian == 1 else '>'

    if class_type == 2: # 64-bit
        try:
            e_shoff = struct.unpack_from(fmt_end + 'Q', content, 40)[0]
            e_shentsize = struct.unpack_from(fmt_end + 'H', content, 58)[0]
            e_shnum = struct.unpack_from(fmt_end + 'H', content, 60)[0]
            e_shstrndx = struct.unpack_from(fmt_end + 'H', content, 62)[0]

            shstrtab_offset = e_shoff + e_shstrndx * e_shentsize
            sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size = struct.unpack_from(fmt_end + 'IIQQQQ', content, shstrtab_offset)[:6]
            strtab_data = content[sh_offset:sh_offset+sh_size]

            section_names = []
            for i in range(e_shnum):
                sh_off_i = e_shoff + i * e_shentsize
                name_idx = struct.unpack_from(fmt_end + 'I', content, sh_off_i)[0]
                # read name from strtab_data
                name_end = strtab_data.find(b'\x00', name_idx)
                if name_end != -1:
                    sname = strtab_data[name_idx:name_end].decode('latin1', errors='ignore')
                else:
                    sname = ""
                section_names.append(sname)

            target_secs = ['.modinfo', '__versions', '.symtab', '.strtab', '__ksymtab', '__kcrctab']
            found_secs = [s for s in section_names if s in target_secs]
            print("Key Sections:", found_secs)
        except Exception as e:
            print("ELF parse error:", e)

    # Extract strings and look for vermagic, license, version, etc.
    strings = get_strings(content, 4)
    info_lines = [l for l in strings if any(k in l for k in ["vermagic=", "license=", "version=", "int=1", "depends=", "dfroot", "5.4."])]
    print("Relevant Strings/Metadata:", info_lines[:15])

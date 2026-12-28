import os, struct

def parse_sections(path):
    with open(path, "rb") as fh:
        content = fh.read()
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

    secs = []
    for i in range(e_shnum):
        sh_off_i = e_shoff + i * e_shentsize
        name_idx, s_type, s_flags, s_addr, s_offset, s_size = struct.unpack_from(fmt_end + 'IIQQQQ', content, sh_off_i)[:6]
        name_end = strtab_data.find(b'\x00', name_idx)
        sname = strtab_data[name_idx:name_end].decode('latin1', errors='ignore') if name_end != -1 else ""
        secs.append((sname, s_size))
    return secs

print("Local sections:", parse_sections("/jniLibs/arm64-v8a/moto-g34-5.4.254-00513-kernelpatch.so"))
print("APK sections:", parse_sections("../apk_5.4.254.so"))

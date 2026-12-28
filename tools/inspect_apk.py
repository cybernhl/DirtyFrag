import zipfile, os, struct

apk_path = "./dirtyfrag.apk"
with zipfile.ZipFile(apk_path, 'r') as zf:
    data = zf.read("lib/arm64-v8a/libdfroot.so")
    print("libdfroot.so size:", len(data))

    # Check if there is .modinfo or strings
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

    strings = get_strings(data, 4)
    print("libdfroot.so vermagic / license / version strings:")
    for s in strings:
        if any(k in s for k in ["vermagic", "license", "version", "dfroot", "5.4."]):
            print("  ", s)

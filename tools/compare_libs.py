import os, hashlib, zipfile

src_dir = "/jniLibs/arm64-v8a"
apk_path = "./dirtyfrag.apk"

def sha256sum(filepath):
    h = hashlib.sha256()
    with open(filepath, "rb") as f:
        for chunk in iter(lambda: f.read(4096), b""):
            h.update(chunk)
    return h.hexdigest()

print("=== Local jniLibs files ===")
local_files = []
if os.path.exists(src_dir):
    for fn in os.listdir(src_dir):
        if fn.endswith(".so"):
            fp = os.path.join(src_dir, fn)
            sz = os.path.getsize(fp)
            h = sha256sum(fp)
            local_files.append((fn, sz, h))
            print(f"  {fn}: size={sz}, sha256={h[:16]}...")
else:
    print("  Directory not found:", src_dir)

print("\n=== APK packaged files ===")
apk_files = []
if os.path.exists(apk_path):
    with zipfile.ZipFile(apk_path, 'r') as zf:
        for info in zf.infolist():
            if info.filename.startswith("lib/arm64-v8a/") and info.filename.endswith(".so"):
                fn = os.path.basename(info.filename)
                data = zf.read(info.filename)
                sz = len(data)
                h = hashlib.sha256(data).hexdigest()
                apk_files.append((fn, sz, h))
                print(f"  {fn}: size={sz}, sha256={h[:16]}...")
else:
    print("  APK not found:", apk_path)

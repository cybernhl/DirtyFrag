import subprocess

files = [
    ("./app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.254-00513-kernelpatch.so", "Local"),
]
# Let's also check APK extract if needed
import zipfile
apk_path = "./dirtyfrag.apk"
with zipfile.ZipFile(apk_path, 'r') as zf:
    apk_data = zf.read("lib/arm64-v8a/moto-g34-5.4.254-00513-kernelpatch.so")
    with open("../apk_5.4.254.so", "wb") as f:
        f.write(apk_data)

for path, label in [("./app/src/main/jniLibs/arm64-v8a/moto-g34-5.4.254-00513-kernelpatch.so", "Local"), ("apk_5.4.254.so", "APK")]:
    res = subprocess.run(["file", path], capture_output=True, text=True)
    print(f"{label}: {res.stdout.strip()}")

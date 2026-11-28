Import("env")
from pathlib import Path
import re

pioenv = env.subst("$PIOENV")
libdeps_dir = Path(env.subst("$PROJECT_LIBDEPS_DIR"))
lib_file = libdeps_dir / pioenv / "ESP32 BLE Combo Keyboard Mouse" / "BleComboKeyboard.cpp"

print("PIOENV:", pioenv)
print("Patch-Ziel:", lib_file)

if lib_file.exists():
    content = lib_file.read_text(encoding="utf-8")

    content = re.sub(
        r'BLEDevice::init\s*\(\s*bleKeyboardInstance->deviceName\s*\)',
        r'BLEDevice::init(String(bleKeyboardInstance->deviceName.c_str()))',
        content
    )

    content = re.sub(
        r'manufacturer\s*\(\s*\)\s*->\s*setValue\s*\(\s*bleKeyboardInstance->deviceManufacturer\s*\)',
        r'manufacturer()->setValue(String(bleKeyboardInstance->deviceManufacturer.c_str()))',
        content
    )

    lib_file.write_text(content, encoding="utf-8")
    print("✅ BLE Combo Patch angewendet (Regex)")
else:
    print("⚠️ BleComboKeyboard.cpp nicht gefunden")
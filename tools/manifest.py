"""Genera modules.json: el catálogo de módulos que descarga la app ServosC."""
import hashlib
import json
import os
import sys

tag, out = sys.argv[1], sys.argv[2]
repo = os.environ.get("GITHUB_REPOSITORY", "LicJuanRv19/ServosC-firmware")

MODULES = [
    ("avr", "Firmware Arduino Uno / Nano", "servosc_avr.hex", ["UNO", "NANO"]),
    ("esp32", "Firmware ESP32", "servosc_esp32.bin", ["ESP32"]),
    ("esp32s3", "Firmware ESP32-S3", "servosc_esp32s3.bin", ["ESP32_S3"]),
]

modules = []
for mid, name, file, boards in MODULES:
    with open(os.path.join(out, file), "rb") as f:
        data = f.read()
    modules.append({
        "id": mid,
        "name": name,
        "boards": boards,
        "version": tag.lstrip("v"),
        "file": file,
        "size": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
        "url": f"https://github.com/{repo}/releases/download/{tag}/{file}",
    })

json.dump({"version": tag.lstrip("v"), "modules": modules}, sys.stdout, ensure_ascii=False, indent=2)
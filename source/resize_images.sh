#!/bin/bash
set -euo pipefail

cd "$(dirname "$0")"

python3 <<'PY'
from pathlib import Path
from PIL import Image
import shutil

asset_dir = Path("images")
backup_dir = Path("images_original")

if not asset_dir.exists():
    raise SystemExit("Error: images directory not found")

files = sorted(asset_dir.rglob("*.png"))

if not files:
    raise SystemExit("No PNG files found")

print(f"Found {len(files)} PNG files.")

for path in files:
    relative = path.relative_to(asset_dir)
    backup = backup_dir / relative

    # Preserve the original only once.
    if not backup.exists():
        backup.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, backup)

    with Image.open(path) as img:
        original_size = img.size

        if original_size == (256, 256):
            print(f"Skipping: {relative}")
            continue

        resized = img.resize(
            (256, 256),
            Image.Resampling.LANCZOS
        )

        # Preserve embedded color profile when present.
        save_options = {"optimize": True}
        if "icc_profile" in img.info:
            save_options["icc_profile"] = img.info["icc_profile"]

        temp = path.with_suffix(".tmp.png")
        resized.save(temp, **save_options)
        temp.replace(path)

        print(f"Resized: {relative} ({original_size} -> 256x256)")

print()
print(f"Finished resizing {len(files)} PNG files.")
print(f"Originals backed up in: {backup_dir}")
PY

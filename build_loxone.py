#!/usr/bin/env python3
"""Build a SmartEVSE target candidate; never uploads/flashes any device."""
from pathlib import Path
import argparse, datetime, hashlib, os, shutil, subprocess, sys
ROOT = Path(__file__).resolve().parent
PROJECT = ROOT / "SmartEVSE-3"
CANDIDATE = "v3.11.4-loxone-lan-candidate"

def main():
    parser = argparse.ArgumentParser(description="SmartEVSE Loxone target build (no upload)")
    parser.add_argument("--check-config", action="store_true", help="Nur Eingaben prüfen, nicht bauen")
    args = parser.parse_args()
    print("PRÜFSTANDS-BUILD: direktes LAN-Subnetz; keine Modbus-Authentifizierung", flush=True)
    if args.check_config:
        return
    # Keep upstream SDK patches isolated from other ESP32 projects.
    env = dict(os.environ)
    env["PLATFORMIO_CORE_DIR"] = str(ROOT / ".platformio-loxone")
    env["PLATFORMIO_BUILD_FLAGS"] = r'-DVERSION=\"v3.11.4-loxone-lan-candidate\" -DDBG=0'
    venv = ROOT / ".venv-build"
    exe = venv / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
    if not exe.exists():
        subprocess.run([sys.executable, "-m", "venv", str(venv)], check=True)
    if subprocess.run([str(exe), "-m", "platformio", "--version"], env=env).returncode:
        subprocess.run([str(exe), "-m", "pip", "install", "platformio"], check=True, env=env)
    subprocess.run([str(exe), "-m", "platformio", "run", "-e", "loxone"], cwd=PROJECT, env=env, check=True)
    image = PROJECT / ".pio" / "build" / "loxone" / "firmware.bin"
    blob = image.read_bytes()
    limit = 0x1B0000 - 0x1000
    if not blob or blob[0] != 0xE9 or len(blob) > limit:
        raise RuntimeError("Kein gültiger ESP32-App-Image-Header oder OTA-Größenlimit überschritten")
    dest = ROOT / "BUILD_OUTPUT" / datetime.datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    dest.mkdir(parents=True, exist_ok=False)
    shutil.copyfile(image, dest / "firmware.bin")
    digest = hashlib.sha256(blob).hexdigest()
    (dest / "BUILD_INFO.txt").write_text(
        f"{CANDIDATE}\nMode: LAN TEST CANDIDATE - NO MODBUS AUTHENTICATION\nFirmware: {len(blob)} bytes\n"
        f"App slot: {0x1B0000} bytes\nFree app bytes: {0x1B0000-len(blob)}\nSHA256: {digest}\n"
        "UNSIGNED DEVELOPMENT IMAGE. TARGET BUILD != HARDWARE VALIDATION. NO AUTOMATIC FLASHING.\n",
        encoding="utf-8")
    for doc in ("README_LOXONE_DE.md", "loxone_dev/REGISTER_LOXONE.csv", "loxone_dev/WALLBOX_BAUSTEIN_DE.md", "loxone_dev/LOXONE_WALLBOX_MAPPING.csv", "loxone_dev/TEST_RESULTS_WALLBOX.txt"):
        shutil.copy2(ROOT / doc, dest / Path(doc).name)
    print("Build erfolgreich:", dest)
    print("Nur Prüfstands-Kandidat. Keine automatische Installation.")
if __name__ == "__main__":
    try:
        main()
    except (ValueError, argparse.ArgumentTypeError, OSError, subprocess.CalledProcessError, RuntimeError) as exc:
        print("Build fehlgeschlagen:", exc, file=sys.stderr)
        sys.exit(1)

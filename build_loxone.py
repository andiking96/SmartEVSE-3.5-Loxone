#!/usr/bin/env python3
"""Build a SmartEVSE target candidate; never uploads/flashes any device."""
from pathlib import Path
import argparse, datetime, hashlib, ipaddress, os, shutil, subprocess, sys
ROOT = Path(__file__).resolve().parent
PROJECT = ROOT / "SmartEVSE-3"
CANDIDATE = "v3.11.4-loxone-current-phase-candidate"

def valid_ip(value):
    try:
        addr = ipaddress.IPv4Address(value.strip())
    except ValueError as exc:
        raise argparse.ArgumentTypeError("Gültige IPv4-Adresse erforderlich") from exc
    if addr.is_unspecified or addr.is_multicast or addr.is_loopback or addr.is_link_local or int(addr) == 0xffffffff:
        raise argparse.ArgumentTypeError("Lokale, eindeutige Miniserver-IPv4 erforderlich")
    return addr

def main():
    parser = argparse.ArgumentParser(description="SmartEVSE Loxone target build (no upload)")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--ip", type=valid_ip, help="Feste LAN-IPv4 des Loxone Miniservers")
    group.add_argument("--compile-check", action="store_true", help="Compile-check with all external writes locked")
    parser.add_argument("--check-config", action="store_true", help="Nur Eingaben prüfen, nicht bauen")
    args = parser.parse_args()
    addr = ipaddress.IPv4Address("0.0.0.0") if args.compile_check else args.ip or valid_ip(input("Feste IPv4 des Loxone Miniservers: "))
    octets = ",".join(str(x) for x in addr.packed)
    print("COMPILE CHECK - external writes locked" if args.compile_check else "Zugelassener Modbus-Schreibclient: " + str(addr), flush=True)
    if args.check_config:
        return
    # Keep upstream SDK patches isolated from other ESP32 projects.
    env = dict(os.environ)
    env["PLATFORMIO_CORE_DIR"] = str(ROOT / ".platformio-loxone")
    env["PLATFORMIO_BUILD_FLAGS"] = r'-DVERSION=\"v3.11.4-loxone-current-phase-candidate\" -DDBG=0' + " -DLOXONE_MINISERVER_IPV4=" + octets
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
        f"{CANDIDATE}\nMode: {'COMPILE CHECK ONLY - ALL EXTERNAL WRITES LOCKED' if args.compile_check else 'LOCAL CANDIDATE'}\nMiniserver IPv4: {addr}\nFirmware: {len(blob)} bytes\n"
        f"App slot: {0x1B0000} bytes\nFree app bytes: {0x1B0000-len(blob)}\nSHA256: {digest}\n"
        "UNSIGNED DEVELOPMENT IMAGE. TARGET BUILD != HARDWARE VALIDATION. NO AUTOMATIC FLASHING.\n",
        encoding="utf-8")
    print("Build erfolgreich:", dest)
    print("Nur Prüfstands-Kandidat. Keine automatische Installation.")
if __name__ == "__main__":
    try:
        main()
    except (ValueError, argparse.ArgumentTypeError, OSError, subprocess.CalledProcessError, RuntimeError) as exc:
        print("Build fehlgeschlagen:", exc, file=sys.stderr)
        sys.exit(1)

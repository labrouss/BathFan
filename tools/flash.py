#!/usr/bin/env python3
"""Flash BathFan to a NodeMCU / D1 mini (ESP8266) over USB.

    pip install esptool pyserial            # + platformio if you build locally

    python tools/flash.py                                   # build nodemcuv2 with PlatformIO, auto-detect port, flash
    python tools/flash.py --bin bathfan-nodemcuv2-v26.12.21.2.bin   # flash a CI-built binary (no PlatformIO needed)
    python tools/flash.py --port /dev/ttyUSB0 --monitor     # pick the port, open the serial log afterwards
    python tools/flash.py --env d1_mini --erase             # D1 mini, wipe flash first (settings + Wi-Fi)
    python tools/flash.py --list                            # show serial ports

The ESP8266 firmware.bin is a complete image (bootloader included) written at 0x0.
Settings live in LittleFS and Wi-Fi in the SDK area: both survive a normal flash, --erase wipes them.
"""
import argparse
import glob
import os
import shlex
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
USB_HINTS = ("CP210", "CH340", "CH910", "USB-SERIAL", "USB2.0-SER", "FT232", "UART")


def die(msg):
    sys.exit("ERROR: " + msg)


def run(cmd, dry=False, cwd=ROOT):
    print("+ " + " ".join(shlex.quote(c) for c in cmd), flush=True)
    if not dry:
        r = subprocess.run(cmd, cwd=cwd)
        if r.returncode:
            die("command failed (exit %d)" % r.returncode)


def esptool_major():
    try:
        import esptool  # noqa: F401
        v = getattr(esptool, "__version__", "4.0")
        return int(v.split(".")[0])
    except ImportError:
        die("esptool is not installed for this Python. Run:  %s -m pip install esptool pyserial\n"
            "       (Ubuntu/Debian: use a venv, e.g.  python3 -m venv ~/esptool-venv && "
            "~/esptool-venv/bin/pip install esptool pyserial)" % sys.executable)


def list_ports():
    try:
        from serial.tools import list_ports
    except ImportError:
        die("pyserial is not installed: %s -m pip install pyserial" % sys.executable)
    return list(list_ports.comports())


def auto_port():
    ports = list_ports()
    likely = [p for p in ports if any(h in f"{p.description} {p.manufacturer or ''} {p.hwid}".upper() for h in USB_HINTS)
              or "VID:PID=10C4:EA60" in p.hwid.upper() or "VID:PID=1A86:7523" in p.hwid.upper()]
    if len(likely) == 1:
        p = likely[0]
        print(f"Using {p.device}  ({p.description})")
        return p.device
    if not ports:
        die("no serial ports found. Is the board plugged in (data cable, not charge-only)? "
            "On Linux add yourself to 'dialout'; in a VM attach the CP2102 USB device to the guest.")
    print("Serial ports:")
    for p in ports:
        print(f"  {p.device:16} {p.description}")
    die("can't pick a port automatically; pass --port")


def build(env, dry):
    pio = [sys.executable, "-m", "platformio"]
    try:
        import platformio  # noqa: F401
    except ImportError:
        if not any(os.access(os.path.join(d, "pio"), os.X_OK) for d in os.environ.get("PATH", "").split(os.pathsep)):
            die("PlatformIO not found. Install it (pip install platformio) or flash a CI binary with --bin")
        pio = ["pio"]
    run(pio + ["run", "-e", env], dry)
    return os.path.join(ROOT, ".pio", "build", env, "firmware.bin")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="serial port (COMx, /dev/ttyUSBx); auto-detected if omitted")
    ap.add_argument("--env", default="nodemcuv2", choices=["nodemcuv2", "d1_mini"], help="PlatformIO environment")
    ap.add_argument("--bin", help="flash this firmware .bin instead of building (e.g. from GitHub Actions)")
    ap.add_argument("--no-build", action="store_true", help="flash the existing .pio/build/<env>/firmware.bin")
    ap.add_argument("--baud", default="460800", help="flash baud rate (try 115200 if it fails)")
    ap.add_argument("--erase", action="store_true", help="erase the whole flash first (wipes settings and Wi-Fi)")
    ap.add_argument("--monitor", action="store_true", help="open the serial log (115200) after flashing")
    ap.add_argument("--list", action="store_true", help="list serial ports and exit")
    ap.add_argument("--dry-run", action="store_true", help="print the commands without running them")
    a = ap.parse_args()

    if a.list:
        for p in list_ports():
            print(f"{p.device:16} {p.description}   [{p.hwid}]")
        return

    # 1. firmware image
    if a.bin:
        fw = os.path.abspath(a.bin)
    elif a.no_build:
        fw = os.path.join(ROOT, ".pio", "build", a.env, "firmware.bin")
    else:
        fw = build(a.env, a.dry_run)
    if not a.dry_run and not os.path.isfile(fw):
        hits = sorted(glob.glob(os.path.join(ROOT, "**", "bathfan-*.bin"), recursive=True))
        die(f"firmware not found: {fw}" + (f"\n       found: {', '.join(hits)} — pass one with --bin" if hits else ""))
    if not a.dry_run:
        size = os.path.getsize(fw)
        print(f"Firmware: {fw}  ({size // 1024} KB)")
        if size > 1_000_000:
            die("image is larger than the 1 MB app slot — wrong file?")

    # 2. esptool
    major = 5 if a.dry_run else esptool_major()
    hy = (lambda s: s.replace("_", "-")) if major >= 5 else (lambda s: s)
    port = a.port or ("PORT" if a.dry_run else auto_port())
    base = [sys.executable, "-m", "esptool", "--chip", "esp8266", "--port", port]

    if a.erase:
        run(base + [hy("erase_flash")], a.dry_run)
    run(base + ["--baud", a.baud, hy("write_flash"), hy("--flash_mode"), "dio", hy("--flash_size"), "4MB", "0x0", fw],
        a.dry_run)
    print("\nDone. The board resets and starts BathFan.")
    if a.erase:
        print("Flash was erased: join the 'BathFan-Setup' Wi-Fi to configure it.")

    # 3. serial log
    if a.monitor:
        print("Serial log (exit with Ctrl+]):")
        run([sys.executable, "-m", "serial.tools.miniterm", "--raw", port, "115200"], a.dry_run)
    else:
        print(f"Serial log:  {sys.executable} -m serial.tools.miniterm {port} 115200")


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        sys.exit(130)

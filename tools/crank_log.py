#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Record crank edges from the FM-1's USB serial console into a CSV take.

    .venv/bin/python tools/crank_log.py LABEL [--mode scan|test|fast] [--port /dev/cu.usbmodemXXXX]

Writes takes/<date-time>-LABEL.csv (ticks,state: unwrapped 24 MHz ticks; state 0..3 an edge,
-1 a heartbeat, -2 edges lost). Ctrl-C ends the take. Then:

    .venv/bin/python tools/crank_eval.py takes/<file>.csv --plot takes/<file>.png

Needs the Zanfoña crank debug firmware (console command `crank`), and the port free: close any
other serial terminal first.
"""
import argparse
import datetime
import glob
import os
import sys
import time

import serial

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def find_port():
    ports = sorted(glob.glob("/dev/cu.usbmodem*")) + sorted(glob.glob("/dev/ttyACM*"))
    if not ports:
        sys.exit("No USB serial port found. Is the FM-1 on, running the Zanfoña build, with a data cable?")
    if len(ports) > 1:
        print(f"Several ports: {ports}; using {ports[0]} (or pass --port)")
    return ports[0]


def command(ser, line, wait=0.3):
    ser.write((line + "\r").encode())
    ser.flush()
    time.sleep(wait)
    return ser.read(ser.in_waiting or 1).decode(errors="replace")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("label", help="slow, steady, fast, strokes, ...")
    ap.add_argument("--mode", choices=["scan", "test", "fast"], default=None,
                    help="set the sampling mode first (default: leave it)")
    ap.add_argument("--port")
    ap.add_argument("--status", action="store_true", help="print `crank` status and exit")
    args = ap.parse_args()

    port = args.port or find_port()
    ser = serial.Serial(port, 115200, timeout=0.1)
    try:
        ser.dtr = True                                 # the console talks only with DTR up
    except OSError:
        pass                                           # (a pty in the tests has no DTR)
    time.sleep(0.3)
    ser.reset_input_buffer()
    command(ser, "")                                   # a fresh prompt
    if args.mode:
        command(ser, f"crank {args.mode}")
    if args.status:
        print(command(ser, "crank", 0.5))
        return

    os.makedirs(os.path.join(ROOT, "takes"), exist_ok=True)
    name = datetime.datetime.now().strftime("%Y%m%d-%H%M%S") + f"-{args.label}.csv"
    path = os.path.join(ROOT, "takes", name)
    ser.reset_input_buffer()
    ser.write(b"crank stream\r")
    ser.flush()

    hi = 0                                             # unwrapping the 32-bit ticks
    last = None
    edges = lost = 0
    mode = "?"
    t_start = time.time()
    shown = 0.0
    buf = b""
    print(f"Recording to {path}. Crank! Ctrl-C to stop.")
    with open(path, "w") as f:
        f.write(f"# zanfona crank log, port {port}, label {args.label}, tick_hz=24000000\n")
        f.write("ticks,state\n")
        try:
            while True:
                buf += ser.read(4096)
                *lines, buf = buf.split(b"\n")
                for raw in lines:
                    line = raw.decode(errors="replace").strip()
                    if line.startswith("#zanfona-crank"):
                        mode = line.split("mode=")[-1]
                        f.write(f"# {line}\n")
                        continue
                    if not line or line[0] not in "eho" or len(line) < 9:
                        continue
                    try:
                        v = int(line[1:9], 16)
                    except ValueError:
                        continue
                    if line[0] == "o":
                        f.write(f"# lost {v}\n")
                        if last is not None:
                            f.write(f"{hi + last},-2\n")
                        lost = v
                        continue
                    if last is not None and v < last and last - v > 0x80000000:
                        hi += 1 << 32
                    last = v
                    if line[0] == "e" and len(line) >= 10 and line[9] in "0123":
                        f.write(f"{hi + v},{line[9]}\n")
                        edges += 1
                    elif line[0] == "h":
                        f.write(f"{hi + v},-1\n")
                now = time.time()
                if now - shown > 1.0:
                    shown = now
                    print(f"\r  {now - t_start:6.1f} s  mode {mode}  edges {edges}  lost {lost}   ",
                          end="", flush=True)
        except KeyboardInterrupt:
            pass
    ser.write(b"\r")                                   # any key ends the stream
    ser.flush()
    time.sleep(0.2)
    ser.close()
    print(f"\nSaved {edges} edges ({lost} lost) to {path}")
    if edges == 0:
        print("No edges: is the crank the PRESETS knob (bottom-left)? Try `--status`.")


if __name__ == "__main__":
    main()

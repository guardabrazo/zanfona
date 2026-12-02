#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Send one console command to the FM-1 running Zanfoña and print the reply.
    .venv/bin/python tools/zf_cmd.py zf
    .venv/bin/python tools/zf_cmd.py "zf set WEIGHT 1500\""""
import glob, sys, time
import serial

port = (sorted(glob.glob("/dev/cu.usbmodem*")) + sorted(glob.glob("/dev/ttyACM*")) or [None])[0]
if not port:
    sys.exit("No USB serial port: is the FM-1 on, with a data cable?")
s = serial.Serial(port, 115200, timeout=0.2)
try:
    s.dtr = True
except OSError:
    pass
time.sleep(0.3)
s.reset_input_buffer()
s.write(b"\r")
time.sleep(0.2)
s.read(4096)
s.write((" ".join(sys.argv[1:]) or "zf").encode() + b"\r")
time.sleep(0.8)
print(s.read(16384).decode(errors="replace").strip())
s.close()

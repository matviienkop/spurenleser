#!/usr/bin/env python3
import argparse
import time
from pathlib import Path

import serial

parser = argparse.ArgumentParser(description="Capture a bounded diagnostic run, optionally resetting ESP32.")
parser.add_argument("--port", required=True)
parser.add_argument("--seconds", type=int, default=300)
parser.add_argument("--output", type=Path, required=True)
parser.add_argument("--reset", action="store_true")
args = parser.parse_args()
args.output.parent.mkdir(parents=True, exist_ok=True)
with serial.Serial(port=None, baudrate=115200, timeout=0.25) as port:
    port.dtr = False
    port.rts = False
    port.port = args.port
    port.open()
    if args.reset:
        port.rts = True
        time.sleep(0.15)
        port.rts = False
    deadline = time.monotonic() + args.seconds
    with args.output.open("wb") as output:
        while time.monotonic() < deadline:
            data = port.read(port.in_waiting or 1)
            if data:
                output.write(data)
                output.flush()
print(f"Capture saved: {args.output}")

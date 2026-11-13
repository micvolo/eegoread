#!/usr/bin/env python3
"""Print the device serial log. Usage: serial_log.py PORT [SECONDS] (0 = until Ctrl-C)."""
import sys
import time

import serial

port = sys.argv[1]
secs = float(sys.argv[2]) if len(sys.argv) > 2 else 0
end = time.time() + secs if secs else None
try:
    with serial.Serial(port, 115200, timeout=0.2) as s:
        while end is None or time.time() < end:
            data = s.read(4096)
            if data:
                sys.stdout.write(data.decode("utf-8", "replace"))
                sys.stdout.flush()
except KeyboardInterrupt:
    pass

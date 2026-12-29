"""Flash the MicroMod over its serial bootloader, start it, use its console."""
import os
import subprocess
import sys
import time
import serial

PORT = os.environ["BOARD_PORT"]
# Folder with the built libhal-micromod demos
DEMOS = os.environ.get("MICROMOD_DEMOS", "") + "/"


def flash(path):
    for attempt in range(2):
        result = subprocess.run(
            ["stm32loader", "-e", "-w", "-v", "-B", "-p", PORT, path],
            capture_output=True, text=True)
        output = result.stdout + result.stderr
        if result.returncode == 0 and "Verification OK" in output:
            print("flashed", path.split("/")[-1], "attempt", attempt + 1)
            return
        print("flash attempt failed:", output.strip().splitlines()[-1:])
    sys.exit("could not flash")


def start(baud=115200):
    port = serial.Serial()
    port.port = PORT
    port.baudrate = baud
    port.timeout = 0.05
    port.rts = False
    port.dtr = False
    port.open()
    port.dtr = True
    time.sleep(0.1)
    port.reset_input_buffer()
    port.dtr = False
    return port


def read_for(port, seconds):
    data = b""
    end = time.time() + seconds
    while time.time() < end:
        data += port.read(4096)
    return data

"""Send commands to the serial_range board test in random pieces and check the
answers. Takes about a minute. Needs BOARD_PORT; flash the program first."""
import os
import random
import sys
import time
import serial

random.seed(1)
port = serial.Serial()
port.port, port.baudrate, port.timeout = os.environ["BOARD_PORT"], 115200, 2
port.rts = port.dtr = False
port.open()
port.dtr = True
time.sleep(0.1)
port.reset_input_buffer()
port.dtr = False

failures = 0


def check(name, got, want):
    global failures
    if got != want:
        failures += 1
        print("FAILED", name, "got", repr(got), "want", repr(want))
        if failures == 5:
            sys.exit("Stopped after 5 failures")


def line():
    return port.readline().decode(errors="replace").strip()


def send(data, pieces):
    while data:
        size = random.randint(1, 20) if pieces else len(data)
        port.write(data[:size])
        port.flush()
        data = data[size:]
        if pieces:
            time.sleep(random.choice([0, 0, 0.001, 0.005, 0.02]))


def checksum(data):
    value = 0
    for byte in data:
        value = (value * 31 + byte) % 2**32
    return value


for mode in ("polling", "interrupt"):
    check("mode", line(), "ready " + mode)
    failed_before = failures
    count = 0
    end = time.time() + 20
    while time.time() < end:
        speed, turn = (random.randint(-99999, 99999) for _ in range(2))
        json = b'{"speed":%d,"turn":%d}' % (speed, turn)
        send(b"j+IPD,%d:%s" % (len(json), json), pieces=True)
        check("json", line(), f"json 1 {speed} {turn}")
        # Every byte value, and longer than the 128-byte receive buffer
        data = random.randbytes(random.randint(1, 600))
        send(b"b%d:%s" % (len(data), data), pieces=random.random() < 0.5)
        check("bulk", line(), f"bulk {len(data)} {checksum(data)}")
        count += 2
    send(b"t", False)
    answer = line()
    print(mode, "time limit of 500 ms:", answer)
    check("timeout", answer.split()[0] if answer else "", "timeout")
    send(b"o" + b"z" * 300, False)
    check("lost", line(), "lost")
    time.sleep(0.1)
    data = b"after"
    send(b"b5:" + data, False)
    check("after a loss", line(), f"bulk 5 {checksum(data)}")
    print(mode, count, "messages,", failures - failed_before, "failures")
    send(b"x", False)
port.close()
sys.exit(failures != 0)

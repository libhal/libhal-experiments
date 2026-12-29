"""One board retries an unacknowledged frame; does the other start, join and receive it?"""
import os
import time
import serial

OLD = (os.environ["OLD_CANOPENER_PORT"], 115200, "old")
NEW = (os.environ["CANOPENER_PORT"], 2000000, "new")


def start(path, baud):
    port = serial.Serial()
    port.port = path
    port.baudrate = baud
    port.timeout = 0.3
    port.open()
    port.rts = False
    port.dtr = True
    time.sleep(0.1)
    port.dtr = False
    time.sleep(0.3)
    port.reset_input_buffer()
    return port


def ask(port, command):
    port.write(command)
    return port.read(64)


for sender, joiner in ((NEW, OLD), (OLD, NEW)):
    print(f"== {sender[2]} firmware retries a frame, {joiner[2]} firmware starts")
    for rate in (b"S8\r", b"S3\r"):
        quiet = serial.Serial(joiner[0], joiner[1])   # opening holds it in its bootloader
        quiet.dtr = False
        quiet.rts = False
        time.sleep(0.2)
        a = start(*sender[:2])
        replies = [ask(a, b"\r"), ask(a, rate), ask(a, b"O\r"), ask(a, b"t1232AABB\r")]
        quiet.close()
        b = start(*joiner[:2])
        version = ask(b, b"V\r")
        rate_reply = ask(b, rate)
        open_reply = ask(b, b"O\r")
        time.sleep(0.5)
        more = b.read(64)
        print(" ", rate, "sender", replies)
        print("     joiner: V", version, "rate", rate_reply, "open", open_reply, "then", more)
        a.close()
        time.sleep(0.2)
        a = start(*sender[:2])   # reset the sender, so the bus goes quiet
        time.sleep(0.5)
        print("     joiner after the sender is reset:", b.read(64))
        a.close()
        b.close()

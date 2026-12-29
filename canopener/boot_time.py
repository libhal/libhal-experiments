"""How long after a reset each board first answers V, and how long an answer takes."""
import os
import time
import serial

for path, baud in ((os.environ["OLD_CANOPENER_PORT"], 115200), (os.environ["CANOPENER_PORT"], 2000000)):
    port = serial.Serial()
    port.port = path
    port.baudrate = baud
    port.timeout = 0
    port.open()
    port.dtr = False
    port.rts = False
    boots = []
    answers = []
    for trial in range(15):
        port.dtr = True
        time.sleep(0.05)
        port.dtr = False
        start = time.perf_counter()
        port.reset_input_buffer()
        data = b""
        # One V every 5 ms until one is answered
        sent = 0
        while b"V000" not in data and time.perf_counter() - start < 3:
            port.write(b"V\r")
            time.sleep(0.005)
            data += port.read(256)
        boots.append(round((time.perf_counter() - start) * 1000))
        time.sleep(0.5)
        port.reset_input_buffer()
        for repeat in range(10):
            port.write(b"\r\r\r\rV\r")
            begin = time.perf_counter()
            data = b""
            while b"V000" not in data and time.perf_counter() - begin < 2:
                data += port.read(64)
            answers.append(round((time.perf_counter() - begin) * 1000, 1))
            time.sleep(0.05)
            port.reset_input_buffer()
    print(path[-4:], "first answer after reset (ms):", sorted(boots))
    print("     answer time (ms): median", sorted(answers)[len(answers) // 2], "max", max(answers))
    port.close()

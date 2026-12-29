import os
import serial, sys, time
port = serial.Serial()
port.port = os.environ["BOARD_PORT"]
port.baudrate = 115200
port.timeout = 0.2
port.rts = False
port.dtr = False
port.open()
port.dtr = True; time.sleep(0.1); port.dtr = False
deadline = time.time() + 8
buf = b""
while time.time() < deadline:
    buf += port.read(4096)
    if buf.count(b"--- end") >= 2:
        break
text = buf.decode(errors="replace")
start = text.find("--- start")
end = text.find("--- end", start)
print(text[start:end + 7] if start >= 0 and end >= 0 else text)

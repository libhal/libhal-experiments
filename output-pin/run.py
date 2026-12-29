import serial, sys, time
port = sys.argv[1]
s = serial.Serial()
s.port = port; s.baudrate = 115200; s.timeout = 0.2
s.rts = False; s.dtr = False
s.open()
s.reset_input_buffer()
s.dtr = True; time.sleep(0.1); s.dtr = False
end = time.time() + 4
out = b""
while time.time() < end:
    out += s.read(256)
    if b"== done ==" in out:
        break
print(out.decode(errors="replace"))

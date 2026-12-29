import usb.core, usb.backend.libusb1, time, sys
b = usb.backend.libusb1.get_backend(find_library=lambda x: "/opt/homebrew/lib/libusb-1.0.dylib")
d = None
for _ in range(60):
    d = usb.core.find(idVendor=0x1209, idProduct=1, backend=b)
    if d: break
    time.sleep(0.1)
print("device", d is not None)
def ask(title, *a):
    try: print(title, "->", d.ctrl_transfer(*a, timeout=1000))
    except usb.core.USBError as e: print(title, "->", e)
ask("get line coding (supported)", 0xA1, 0x21, 0, 0, 7)
for i in range(int(sys.argv[1])):
    ask("unsupported OUT request", 0x21, 0x7F, 0, 0, None)
    if len(sys.argv) > 2: ask("  supported again", 0xA1, 0x21, 0, 0, 7)
ask("unsupported IN request", 0xA1, 0x7E, 0, 0, 7)
ask("get line coding (supported)", 0xA1, 0x21, 0, 0, 7)

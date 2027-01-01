import socket
s=socket.socket(); s.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1); s.bind(('127.0.0.1',5599)); s.listen()
while True:
    c,_=s.accept()
    try:
        while d:=c.recv(65536): c.sendall(d)
    except OSError: pass

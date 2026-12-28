# Round 197a: a PipeWire "daemon" that never answers: it takes connections on $XDG_RUNTIME_DIR/pipewire-0 and reads what comes,
# but replies nothing, so every client waits for its round trip until its own time limit. Usage: python3 -I slowpw197a.py <socket>
import os, socket, sys, threading
path = sys.argv[1]
try:
    os.unlink(path)
except FileNotFoundError:
    pass
server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
server.bind(path)
server.listen(16)
def drain(c):
    try:
        while c.recv(65536):
            pass
    except OSError:
        pass
while True:
    c, _ = server.accept()
    threading.Thread(target=drain, args=(c,), daemon=True).start()

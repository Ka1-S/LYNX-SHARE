# Round 197a: talks to nsmd (the New Session Manager's server) over OSC, as its GUIs do. Usage:
#   python3 -I nsm197a.py <port> <wait seconds> <address> [string args...]
# Prints every message nsmd sends back within the wait, one per line: "<address> <args...>".
import socket, struct, sys, time

def pad(b):
    return b + b"\0" * (4 - len(b) % 4)

def encode(address, args):
    out = pad(address.encode()) + pad(("," + "s" * len(args)).encode())
    for a in args:
        out += pad(a.encode())
    return out

def decode(data):
    def string(pos):
        end = data.index(b"\0", pos)
        return data[pos:end].decode(errors="replace"), (end + 4) & ~3
    address, pos = string(0)
    if pos >= len(data):
        return address, []
    tags, pos = string(pos)
    args = []
    for t in tags[1:]:
        if t == "s":
            s, pos = string(pos); args.append(s)
        elif t in "if":
            v = struct.unpack(">i" if t == "i" else ">f", data[pos:pos + 4])[0]; pos += 4; args.append(str(v))
    return address, args

port, wait, address, args = int(sys.argv[1]), float(sys.argv[2]), sys.argv[3], sys.argv[4:]
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.bind(("127.0.0.1", 0))
sock.settimeout(0.2)
sock.sendto(encode(address, args), ("127.0.0.1", port))
end = time.time() + wait
while time.time() < end:
    try:
        data, _ = sock.recvfrom(65536)
    except socket.timeout:
        continue
    a, values = decode(data)
    print(a, *values, flush=True)

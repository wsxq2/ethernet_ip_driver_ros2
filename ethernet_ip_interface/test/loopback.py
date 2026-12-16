"""Exercise a single Class 1 connection against a local synthetic adapter."""

import socket
import struct
import subprocess
import sys


def request(stream, command):
    header = stream.recv(24, socket.MSG_WAITALL)
    code, length = struct.unpack_from("<HH", header)
    assert code == command
    return stream.recv(length, socket.MSG_WAITALL)


def reply(stream, command, data):
    stream.sendall(struct.pack("<HHI16x", command, len(data), 1) + data)


def respond_cip(stream, message, address=b""):
    count = 3 if address else 2
    reply(stream, 0x6f, struct.pack("<6xH4xHH", count, 0xb2, len(message)) + message + address)


def exchange(stream, udp, client):
    stream.settimeout(3)
    reply(stream, 0x65, request(stream, 0x65))
    cip = request(stream, 0x6f)[16:]
    assert cip[0] == 0x54
    params = cip[2 + 2 * cip[1]:]
    assert struct.unpack_from("<H", params, 26)[0] & 511 == 13
    assert struct.unpack_from("<H", params, 32)[0] & 511 == 7
    port = udp.getsockname()[1]
    address = struct.pack("<HH", 0x8000, 16) + struct.pack("!HH12x", 2, port)
    opened = struct.pack("<B3xII", 0xd4, 123, 456) + params[10:18]
    respond_cip(stream, opened + struct.pack("<II2x", 100000, 100000), address)
    udp.settimeout(3)
    packet = udp.recv(128)
    assert packet[-11:] == bytes.fromhex("01000000 01000020416400")

    def send(sequence, payload):
        frame = struct.pack("<HHHIIHHH", 2, 0x8002, 8, 456, sequence,
                            0xb1, len(payload) + 2, sequence)
        udp.sendto(frame + payload, ("127.0.0.1", 2222))

    send(1, bytes([7, 0, 0, 0, 0]))
    assert any(line.strip() == "send malformed" for line in client.stdout)
    send(2, bytes([99]))
    assert any(line.strip() == "send recovery" for line in client.stdout)
    send(3, bytes([8, 0, 0, 0, 0]))
    assert request(stream, 0x6f)[16] == 0x4e
    respond_cip(stream, bytes([0xce, 0, 0, 0]))
    request(stream, 0x66)


with socket.socket() as server, socket.socket(type=socket.SOCK_DGRAM) as udp:
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind(("127.0.0.1", 44818))
    server.listen()
    server.settimeout(3)
    udp.bind(("127.0.0.1", 0))
    with subprocess.Popen(sys.argv[1:], stdout=subprocess.PIPE, text=True) as client:
        with server.accept()[0] as stream:
            exchange(stream, udp, client)
        assert client.wait(timeout=3) == 0

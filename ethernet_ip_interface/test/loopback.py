"""Exercise a single Class 1 connection against a local synthetic adapter."""

from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile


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


def open_connection(stream, udp, reject=False, large=False, output_size=7):
    stream.settimeout(3)
    reply(stream, 0x65, request(stream, 0x65))
    cip = request(stream, 0x6f)[16:]
    service = 0x5b if large else 0x54
    assert cip[0] == service
    params = cip[2 + 2 * cip[1]:]
    fmt, flags = ("<I", 0x48000000) if large else ("<H", 0x4800)
    assert struct.unpack_from(fmt, params, 26)[0] == flags + output_size + 6
    assert struct.unpack_from(fmt, params, 30 + struct.calcsize(fmt))[0] == flags + 7
    if reject:
        respond_cip(stream, bytes([service | 0x80, 0, 1, 0]))
        request(stream, 0x66)
        return
    port = udp.getsockname()[1]
    address = struct.pack("<HH", 0x8000, 16) + struct.pack("!HH12x", 2, port)
    opened = struct.pack("<B3xII", service | 0x80, 123, 456) + params[10:18]
    respond_cip(stream, opened + struct.pack("<II2x", 100000, 100000), address)
    udp.settimeout(3)


def send_input(udp, sequence, payload):
    frame = struct.pack("<HHHIIHHH", 2, 0x8002, 8, 456, sequence,
                        0xb1, len(payload) + 2, sequence)
    udp.sendto(frame + payload, ("127.0.0.1", 2222))


def exchange(stream, udp, client):
    open_connection(stream, udp)
    packet = udp.recv(128)
    assert packet[-11:] == bytes.fromhex("01000000 01000020416400")

    send_input(udp, 1, bytes([7, 0, 0, 0, 0]))
    assert any(line.strip() == "send malformed" for line in client.stdout)
    send_input(udp, 2, bytes([99]))
    assert any(line.strip() == "send recovery" for line in client.stdout)
    send_input(udp, 3, bytes([8, 0, 0, 0, 0]))
    close_connection(stream)


def close_connection(stream):
    assert request(stream, 0x6f)[16] == 0x4e
    respond_cip(stream, bytes([0xce, 0, 0, 0]))
    request(stream, 0x66)


def run_adapter(command, scenario):
    with socket.socket() as server, socket.socket(type=socket.SOCK_DGRAM) as udp:
        server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        server.bind(("127.0.0.1", 44818))
        server.listen()
        server.settimeout(3)
        udp.bind(("127.0.0.1", 0))
        with subprocess.Popen(command, stdout=subprocess.PIPE, text=True) as client:
            scenario(server, udp, client)
            assert client.wait(timeout=3) == 0


def scanner_test(server, udp, client):
    with server.accept()[0] as stream:
        exchange(stream, udp, client)


def automatic_large(server, udp, client):
    with server.accept()[0] as stream:
        open_connection(stream, udp, large=True, output_size=506)
        packet = udp.recv(1024)
        assert len(packet) == 24 + 506 and packet[24:] == bytes(506)
        send_input(udp, 1, bytes(5))
        close_connection(stream)


if __name__ == "__main__":
    run_adapter(sys.argv[1:3], scanner_test)
    with tempfile.TemporaryDirectory() as folder:
        large = Path(folder) / "large.yaml"
        large.write_text(Path(sys.argv[2]).read_text().replace("size: 7", "size: 506"))
        run_adapter([sys.argv[3], large, "Connection1", "127.0.0.1", "100000"], automatic_large)

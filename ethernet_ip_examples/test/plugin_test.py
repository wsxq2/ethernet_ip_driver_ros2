"""Run the installed plugin against the synthetic loopback adapter."""

from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from loopback import close_connection, open_connection, run_adapter, send_input


def exchange(server, udp, client):
    for _ in range(2):
        with server.accept()[0] as stream:
            open_connection(stream, udp)
            assert udp.recv(128)[-7:] == bytes(7)
            send_input(udp, 1, struct.pack("<Bf", 7, 250.0))
            assert udp.recv(128)[-7:] == bytes.fromhex("01000020416400")
            close_connection(stream)
    with server.accept()[0] as stream:
        open_connection(stream, udp, reject=True)


with tempfile.TemporaryDirectory() as folder:
    urdf = Path(folder) / "test.urdf"
    subprocess.run(["xacro", sys.argv[2], "is_async:=false", "ip_address:=127.0.0.1",
                    "-o", urdf], check=True)
    run_adapter([sys.argv[1], urdf], exchange)

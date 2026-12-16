"""Run the installed plugin against the synthetic loopback adapter."""

from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from loopback import close_connection, open_connection, run_adapter, send_input


def exchange(server, udp, client, zero):
    for _ in range(2):
        with server.accept()[0] as stream:
            open_connection(stream, udp)
            assert udp.recv(128)[-7:] == bytes(7)
            send_input(udp, 1, struct.pack("<Bf", 7, 250.0))
            previous = bytes.fromhex("01000020416400")
            assert udp.recv(128)[-7:] == previous
            assert udp.recv(128)[-7:] == (bytes(7) if zero else previous)
            send_input(udp, 2, struct.pack("<Bf", 8, 250.0))
            assert udp.recv(128)[-7:] == bytes.fromhex("01000020416500")
            close_connection(stream)
    with server.accept()[0] as stream:
        open_connection(stream, udp, reject=True)


with tempfile.TemporaryDirectory() as folder:
    urdf = Path(folder) / "test.urdf"
    subprocess.run(["xacro", sys.argv[2], "is_async:=false", "ip_address:=127.0.0.1",
                    "-o", urdf], check=True)
    for zero in (False, True):
        if zero:
            urdf.write_text(urdf.read_text().replace(
                "</hardware>", '<param name="zero_output_on_timeout">true</param></hardware>'
            ))
        run_adapter([sys.argv[1], urdf], lambda *args: exchange(*args, zero))

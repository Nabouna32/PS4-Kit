# SPDX-License-Identifier: MIT
import asyncio
import socket
import ssl
import subprocess
import tempfile
from pathlib import Path


async def serve(reader, writer):
    try:
        request = await reader.readline()
        if request == b"GET / HTTP/1.0\r\n":
            await reader.readuntil(b"\r\n")
            writer.write(b"HTTP/1.0 200 OK\r\nContent-Length: 2\r\n\r\nok")
            await writer.drain()
        else:
            await reader.read()
    finally:
        writer.close()
        await writer.wait_closed()


async def request(port, context=None, name="localhost", hang=False, ready=None):
    reader, writer = await asyncio.open_connection(
        "127.0.0.1", port, ssl=context, server_hostname=name if context else None)
    try:
        writer.write(b"wait\r\n" if hang else b"GET / HTTP/1.0\r\n\r\n")
        await writer.drain()
        if ready:
            ready.set()
        assert await reader.read() == b"HTTP/1.0 200 OK\r\nContent-Length: 2\r\n\r\nok"
    finally:
        writer.close()
        await writer.wait_closed()


async def expect(error, operation):
    try:
        await operation
    except error as exc:
        return exc
    raise AssertionError(error)


async def main(folder):
    for family, address in [(socket.AF_INET, "127.0.0.1"), (socket.AF_INET6, "::1")]:
        assert socket.getaddrinfo(address, 0, family, socket.SOCK_STREAM,
                                  0, socket.AI_NUMERICHOST)
        async with await asyncio.start_server(serve, address, 0) as server:
            port = server.sockets[0].getsockname()[1]
            if family == socket.AF_INET6:
                reader, writer = await asyncio.open_connection(address, port)
                writer.close()
                await writer.wait_closed()
                continue
            await request(port)
            await expect(TimeoutError, asyncio.wait_for(request(port, hang=True), .1))
            ready = asyncio.Event()
            task = asyncio.create_task(request(port, hang=True, ready=ready))
            await ready.wait()
            task.cancel()
            await expect(asyncio.CancelledError, task)
        await expect(ConnectionRefusedError, request(port))

    # Reconnexion sur une nouvelle destination locale après perte du service.
    cert, key = folder / "cert.pem", folder / "key.pem"
    subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
                    "-subj", "/CN=localhost", "-addext", "subjectAltName=DNS:localhost",
                    "-days", "1", "-keyout", key, "-out", cert], check=True,
                   stderr=subprocess.PIPE)
    expired = folder / "expired.pem"
    subprocess.run(["openssl", "x509", "-in", cert, "-signkey", key,
                    "-days", "0", "-out", expired], check=True)
    await asyncio.sleep(1.1)  # Dépasser la seconde de validité.
    for path in (cert, expired):
        server_ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        server_ctx.load_cert_chain(path, key)
        client = ssl.create_default_context(cafile=str(path))
        async with await asyncio.start_server(serve, "127.0.0.1", 0, ssl=server_ctx) as server:
            port = server.sockets[0].getsockname()[1]
            if path == cert:
                await request(port, client)
                err = await expect(ssl.SSLCertVerificationError,
                                   request(port, client, "wrong.invalid"))
                assert err.verify_code == 62
                await expect(ssl.SSLCertVerificationError,
                             request(port, ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)))
            else:
                err = await expect(ssl.SSLCertVerificationError, request(port, client))
                assert err.verify_code == 10


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as sandbox:
        asyncio.run(asyncio.wait_for(main(Path(sandbox)), 10))

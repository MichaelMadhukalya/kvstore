import socket
import struct
import zlib
from enum import IntEnum

HEADER = struct.Struct(">I")
METADATA = struct.Struct(">BBHH")
CRC = struct.Struct(">I")

MAX_FRAME_SIZE = 4 + 1 + 1 + 2 + 2 + 256 + 65536 + 4
MAX_NAMESPACE_SIZE = 255

# Communication with server via UNIX domain socket on loopback interface
HOST = "127.0.0.1"
PORT = 1753

class Operation(IntEnum):
    NAMESPACE = 0
    GET = 1
    SET = 2
    DELETE = 3

def encode_frame(op: Operation, namespace: str, key: str, value: str | None = None) -> bytes:
    if not 0 <= len(namespace) <= MAX_NAMESPACE_SIZE:
        raise ValueError("Namespace can't be more than 256 bytes")
    if op == Operation.SET and value is None:
        raise ValueError("SET requires a value")
    if op != Operation.SET and value is not None:
        raise ValueError("Only SET accepts a value")

    namespace_bytes = namespace.encode("utf-8")
    key_bytes = key.encode("utf-8")
    value_bytes = value.encode("utf-8") if value is not None else b""

    body = (
        METADATA.pack(
            int(op), len(namespace_bytes),
            len(key_bytes), len(value_bytes)
        )
        + namespace_bytes
        + key_bytes
        + value_bytes
    )

    total_length = HEADER.size + len(body) + CRC.size
    if total_length > MAX_FRAME_SIZE:
        raise ValueError("Frame exceeds maximum size")
    prefix = HEADER.pack(total_length) + body
    checksum = zlib.crc32(prefix) & 0xFFFFFFFF
    return prefix + CRC.pack(checksum)

def send_frame(sock: socket.socket, frame: bytes) -> None:
    sock.sendall(frame)

def recv_exact(sock: socket.socket, size: int) -> bytes:
    chunks = bytearray()
    while len(chunks) < size:
        chunk = sock.recv(size - len(chunks))
        if not chunk:
            raise ConnectionError("Connection closed mid-frame")
        chunks.extend(chunk)
    return bytes(chunks)

def recv_frame(sock: socket.socket) -> tuple:
    header = recv_exact(sock, HEADER.size)
    total_length, = HEADER.unpack(header)
    return recv_exact(sock, 1), recv_exact(sock, total_length - 1)

if __name__ == "__main__":
    # Socket semantics: AF_INET (IPv4), SOCK_STREAM (TCP)
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as socket:
        socket.connect((HOST, PORT))
        print("Connected to server ...")

        # Send binary frame
        frame = encode_frame(
            Operation.SET,
            namespace="default",
            key="user:123",
            value="Alice"
        )
        socket.sendall(frame)

        # Read response
        status_code, response_text = recv_frame(socket)
        status_code = int.from_bytes(status_code, byteorder="big", signed=False)
        response_text = response_text.decode("utf-8")
        print(status_code, response_text)
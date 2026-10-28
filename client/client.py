import socket
import struct
import zlib
from enum import IntEnum

ENDIAN = struct.Struct(">B")
HEADER = struct.Struct(">I")
METADATA = struct.Struct(">BBHH")
CRC = struct.Struct(">I")

# Define maximum sizes for the frame
MAX_FRAME_SIZE = 1 + 4 + 1 + 1 + 2 + 2 + 1024 + 4096 + 4
MAX_NAMESPACE_SIZE = 256

# Communication with server via UNIX domain socket on loopback interface
HOST = "127.0.0.1"
PORT = 1753

# Define operations as an enumeration for clarity and type safety
class Operation(IntEnum):
    NAMESPACE = 0
    GET = 1
    SET = 2
    DELETE = 3

# Define endianness types for encoding and decoding frames
class EndianType(IntEnum):
    BIG = 0
    LITTLE = 1

def encode_frame(op: Operation, namespace: str, key: str, value: str | None = None, endian: EndianType = EndianType.BIG) -> bytes:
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

    total_length = ENDIAN.size + HEADER.size + len(body) + CRC.size
    if total_length > MAX_FRAME_SIZE:
        raise ValueError("Frame exceeds maximum size")
    prefix = ENDIAN.pack(int(endian)) + HEADER.pack(total_length) + body
    checksum = zlib.crc32(prefix) & 0xFFFFFFFF
    return prefix + CRC.pack(checksum)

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

def send_frame(sock: socket.socket, frame: bytes) -> tuple:
    sock.sendall(frame)
    status_code, response_text = recv_frame(sock)
    status_code = int.from_bytes(status_code, byteorder="big", signed=False)
    response_text = response_text.decode("utf-8")
    return status_code, response_text

def run(sock: socket.socket, op: str, args=None) -> tuple | None:
    if op == "get":
        frame = encode_frame(Operation.GET, namespace=args[0], key=args[1], value=None)
        return send_frame(sock, frame)
    elif op == "set":
        frame = encode_frame(Operation.SET, namespace=args[0], key=args[1], value=args[2])
        return send_frame(sock, frame)
    elif op == "del":
        frame = encode_frame(Operation.DELETE, namespace=args[0], key=args[1], value=None)
        return send_frame(sock, frame)
    else:
        return None

def show_help():
    print("""
        KVStore Client — Help
        --------------------
        Commands:
          SET <namespace> <key> <value>  Store a value
          GET <namespace> <key>          Retrieve a value
          DEL <namespace> <key>          Delete a key
          HELP                           Show this help
          EXIT                           Disconnect and exit
        
        Examples:
          SET default user:123 Alice
          GET default user:123
          DEL default user:123
          HELP
          EXIT
    """)

if __name__ == "__main__":
    import os
    import sys

    # OS check
    if "nt" in os.name:
        os.system("cls")
    else:
        os.system("clear")

    # Socket semantics for connection set up
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as socket:
        socket.connect((HOST, PORT))
        print("> Connected to kvstore " + HOST + " on " +
              str(PORT) + ". Enter commands to execute. Type exit to end.")
        # Execute commands
        while True:
            cmd = input("> ")
            args = cmd.split(" ")
            if len(args) > 0:
                args[0] = args[0].lower()
                if args[0] == "exit":
                    sys.exit(0)
                elif args[0] == "namespace":
                    print("Unsupported command")
                elif args[0] == "help":
                    show_help()
                else:
                    if args[0] == "set" and len(args) < 4:
                        print("> SET requires four arguments. Usage SET <namespace> <key> <value>")
                    else:
                        result = run(socket, args[0], args=args[1: ])
                        print(result)

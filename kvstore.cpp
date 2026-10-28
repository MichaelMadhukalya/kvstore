#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "util/kvstore.h"
#include "util/logger.h"

#include <zlib.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
#else
#include <cerrno>
#include <cstdio>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

#ifdef _WIN32
using Socket = SOCKET;
constexpr Socket INVALID_SOCKET_VALUE = INVALID_SOCKET;

void close_socket(Socket s)
{
    closesocket(s);
}
#else
using Socket = int;
constexpr Socket INVALID_SOCKET_VALUE = -1;

void close_socket(Socket s)
{
    close(s);
}
#endif

// KVStore instance to handle key-value operations
KVStore kvstore;

// Logging utility to log messages and errors
using namespace util;
auto logger = util::get_logger();

// Default endian type
extern const Endian_Type DEFAULT_ENDIAN_TYPE;

static bool send_all(Socket s, char* data, size_t size)
{
    size_t sent = 0;
    while (sent < size)
    {
#ifdef _WIN32
        int n = send(s, data + sent, static_cast<int>(size - sent), 0);
#else
        ssize_t n = send(s, data + sent, size - sent, 0);
#endif
        if (n <= 0)
            return false;
        sent += static_cast<size_t>(n);
    }
    return true;
}

static bool recv_exact(Socket s, char* data, size_t size)
{
    size_t received = 0;
    while (received < size)
    {
#ifdef _WIN32
        int n = recv(s, data + received, static_cast<int>(size - received), 0);
#else
        ssize_t n = recv(s, data + received, size - received, 0);
#endif
        if (n <= 0)
            return false;
        received += static_cast<size_t>(n);
    }
    return true;
}

static uint32_t read_u32(const uint8_t* p, Endian_Type endian_type)
{
    if (endian_type == Endian_Type::LITTLE_ENDIAN)
    {
        return (uint32_t(p[3]) << 24) | (uint32_t(p[2]) << 16) |
               (uint32_t(p[1]) << 8) | uint32_t(p[0]);
    }
    else // BIG_ENDIAN
    {
        return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
               (uint32_t(p[2]) << 8) | uint32_t(p[3]);
    }
}

static uint16_t read_u16(const uint8_t* p, Endian_Type endian_type)
{
    if (endian_type == Endian_Type::LITTLE_ENDIAN)
    {
        return (uint16_t(p[1]) << 8) | uint16_t(p[0]);
    }
    else // BIG_ENDIAN
    {
        return (uint16_t(p[0]) << 8) | uint16_t(p[1]);
    }
}

static void append_u32(std::vector<uint8_t>& out, uint32_t v,
                       Endian_Type endian_type)
{
    if (endian_type == Endian_Type::LITTLE_ENDIAN)
    {
        out.push_back(static_cast<uint8_t>(v));
        out.push_back(static_cast<uint8_t>(v >> 8));
        out.push_back(static_cast<uint8_t>(v >> 16));
        out.push_back(static_cast<uint8_t>(v >> 24));
    }
    else // BIG_ENDIAN
    {
        out.push_back(static_cast<uint8_t>(v >> 24));
        out.push_back(static_cast<uint8_t>(v >> 16));
        out.push_back(static_cast<uint8_t>(v >> 8));
        out.push_back(static_cast<uint8_t>(v));
    }
}

static bool send_frame(Socket s, uint8_t type,
                       const std::vector<uint8_t>& payload)
{
    uint32_t length = static_cast<uint32_t>(payload.size() + 1);
    std::vector<uint8_t> frame;
    frame.reserve(4 + length);

    append_u32(frame, length, DEFAULT_ENDIAN_TYPE);
    frame.push_back(type);
    frame.insert(frame.end(), payload.begin(), payload.end());

    return send_all(s, reinterpret_cast<char*>(frame.data()), frame.size());
}

static bool error(Socket s, const std::string& message)
{
    std::vector<uint8_t> payload(message.begin(), message.end());
    return send_frame(s, FRAME_ERROR, payload);
}

static bool ok(Socket s, const std::string& message)
{
    std::vector<uint8_t> payload(message.begin(), message.end());
    return send_frame(s, OK, payload);
}

// Process the operation based on the received frame and perform the
// corresponding action on the KVStore instance. Returns an optional string
static std::optional<std::string> process(uint8_t operation,
                                          const std::string& ns,
                                          const std::string& key,
                                          const std::string& value)
{
    logger->info("Processing operation: {}, Namespace: {}, Key: {}, Value: {}",
                 static_cast<int>(operation), ns, key, value);
    std::optional<std::string> result;
    switch (operation)
    {
    case 0x00: // NAMESPACE
        return std::optional<std::string>("Unsupported operation");
    case 0x01: // GET
        result = kvstore.get(ns, key);
        break;
    case 0x02: // SET
        kvstore.set(ns, key, value);
        break;
    case 0x03: // DELETE
        kvstore.del(ns, key);
        break;
    default:
        return std::nullopt;
    }
    return result.has_value() ? result : std::nullopt;
}

// CRC32 check function to validate the integrity of the received frame
static bool crc32_check(const Frame& frame, int length, Endian_Type endian_type)
{
    std::vector<uint8_t> data;
    data.reserve(length);

    data.insert(data.end(), frame.header.begin(), frame.header.end());
    data.insert(data.end(), frame.operation);
    data.insert(data.end(), frame.namespace_length);
    data.insert(data.end(), frame.key_length.begin(), frame.key_length.end());
    data.insert(data.end(), frame.value_length.begin(),
                frame.value_length.end());
    data.insert(data.end(), frame._namespace.begin(), frame._namespace.end());
    data.insert(data.end(), frame.key.begin(), frame.key.end());
    data.insert(data.end(), frame.value.begin(), frame.value.end());

    uLong checksum = crc32(0L, reinterpret_cast<const Bytef*>(data.data()),
                           static_cast<uInt>(data.size()));
    logger->info("Calculated CRC32: {:08X}, Received CRC32: {:08X}", checksum,
                 read_u32(frame.footer.data(), endian_type));

    return (static_cast<uint32_t>(checksum)) ==
           read_u32(frame.footer.data(), endian_type);
}

// Validate the payload lengths against the lengths specified in the frame
static bool validate_payload(const Frame& frame, Endian_Type endian_type)
{
    if (frame._namespace.size() != frame.namespace_length)
    {
        logger->error("Namespace length mismatch: expected {}, got {}",
                      frame.namespace_length, frame._namespace.size());
        return false;
    }
    if (frame.key.size() != read_u16(frame.key_length.data(), endian_type))
    {
        logger->error("Key length mismatch: expected {}, got {}",
                      read_u16(frame.key_length.data(), endian_type),
                      frame.key.size());
        return false;
    }
    if (frame.value.size() != read_u16(frame.value_length.data(), endian_type))
    {
        logger->error("Value length mismatch: expected {}, got {}",
                      read_u16(frame.value_length.data(), endian_type),
                      frame.value.size());
        return false;
    }
    return true;
}

// Validate the endianness value received in the frame
static bool validate_endianness(uint8_t endian)
{
    switch (endian)
    {
    case Endian_Type::BIG_ENDIAN:
    case Endian_Type::LITTLE_ENDIAN:
        return true;
    }
    logger->error("Invalid endianness value: {:02X}. BIG_ENDIAN or "
                  "LITTLE_ENDIAN expected.",
                  endian);
    return false;
}

static bool handle_client(Socket client)
{
    while (true)
    {
        Frame frame{};
        uint32_t total_length = 0;

        if (!recv_exact(client, reinterpret_cast<char*>(&frame.endian), 1))
        {
            logger->error("Failed to determine endianness");
            error(client, "Failed to determine endianness");
            continue;
        }

        Endian_Type endian_type =
            Endian_Type::BIG_ENDIAN; // Default to BIG_ENDIAN if not specified
        if (!validate_endianness(frame.endian))
        {
            logger->error("Invalid endianness. BIG_ENDIAN expected.");
        }
        else
        {
            endian_type = static_cast<Endian_Type>(frame.endian);
        }
        total_length += sizeof(frame.endian);

        if (!recv_exact(client, reinterpret_cast<char*>(frame.header.data()),
                        frame.header.size()))
        {
            logger->error("Bad header received");
            error(client, "Bad header received");
            continue;
        }

        uint32_t frame_length = read_u32(frame.header.data(), endian_type);
        // Zero length frames are treated as pings and responded with OK
        if (frame_length == 0)
        {
            ok(client, "OK");
            return false;
        }

        if (frame_length > MAX_FRAME_SIZE)
        {
            logger->error("Invalid frame length: {}. Max: {}", frame_length,
                          MAX_FRAME_SIZE);
            error(client, "Invalid frame length");
            continue;
        }
        total_length += sizeof(uint32_t);

        if (!recv_exact(client, reinterpret_cast<char*>(&frame.operation), 1))
        {
            logger->error("Failed to determine operation");
            error(client, "Failed to determine operation");
            continue;
        }
        total_length += sizeof(frame.operation);

        if (!recv_exact(client,
                        reinterpret_cast<char*>(&frame.namespace_length), 1))
        {
            logger->error("Failed to get length of namespace");
            error(client, "Failed to get length of namespace");
            continue;
        }
        total_length += sizeof(frame.namespace_length);

        if (!recv_exact(client, reinterpret_cast<char*>(&frame.key_length), 2))
        {
            logger->error("Failed to get length of key");
            error(client, "Failed to get length of key");
            continue;
        }
        total_length += sizeof(frame.key_length);

        recv_exact(client, reinterpret_cast<char*>(&frame.value_length), 2);
        total_length += sizeof(frame.value_length);

        frame._namespace = std::vector<uint8_t>(frame.namespace_length);
        if (!recv_exact(client,
                        reinterpret_cast<char*>(frame._namespace.data()),
                        frame._namespace.size()))
        {
            logger->error("Failed to get namespace");
            error(client, "Failed to get namespace");
            continue;
        }
        total_length += static_cast<uint32_t>(frame._namespace.size());

        uint32_t key_length = static_cast<uint32_t>(
            read_u16(frame.key_length.data(), endian_type));
        frame.key = std::vector<uint8_t>(key_length);
        if (!recv_exact(client, reinterpret_cast<char*>(frame.key.data()),
                        frame.key.size()))
        {
            logger->error("Failed to get key");
            error(client, "Failed to get key");
            continue;
        }
        total_length += static_cast<uint32_t>(frame.key.size());

        uint32_t value_length = static_cast<uint32_t>(
            read_u16(frame.value_length.data(), endian_type));
        if (value_length > 0)
        {
            frame.value = std::vector<uint8_t>(value_length);
            recv_exact(client, reinterpret_cast<char*>(frame.value.data()),
                       frame.value.size());
            total_length += static_cast<uint32_t>(frame.value.size());
        }

        // Validate payload against max allowed for namespace, key, and value
        if (!validate_payload(frame, endian_type))
        {
            error(client, "Frame payload validation failed");
            continue;
        }

        // Read the footer for CRC check. Footer is 4 bytes long and is used for
        // CRC validation
        if (!recv_exact(client, reinterpret_cast<char*>(frame.footer.data()),
                        frame.footer.size()))
        {
            logger->error("Failed to get footer");
            error(client, "Failed to get footer");
            continue;
        }
        total_length += static_cast<uint32_t>(frame.footer.size());
        if (!crc32_check(frame, total_length - 4, endian_type))
        {
            logger->error("crc32 check failed failed for frame");
            error(client, "crc32 check failed. Please check footer");
            return false;
        }

        if (frame_length == total_length)
        {
            std::optional<std::string> result = process(
                frame.operation,
                std::string(reinterpret_cast<char*>(frame._namespace.data()),
                            frame._namespace.size()),
                std::string(reinterpret_cast<char*>(frame.key.data()),
                            frame.key.size()),
                std::string(reinterpret_cast<char*>(frame.value.data()),
                            frame.value.size()));
            if (result.has_value())
            {
                ok(client, result.value());
            }
            else
            {
                ok(client, "");
            }
        }
        else
        {
            logger->error("Error in frame processing");
            error(client, "Error");
        }
    }
}

int main()
{
#ifdef _WIN32
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        logger->error("WSAStartup failed");
        return 1;
    }

    Socket listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET_VALUE)
    {
        logger->error("socket() failed");
        WSACleanup();
        return 1;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(PORT);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (::bind(listener, reinterpret_cast<sockaddr*>(&address),
               sizeof(address)) == SOCKET_ERROR ||
        listen(listener, 1) == SOCKET_ERROR)
    {
        logger->error("bind/listen failed: {}", WSAGetLastError());
        close_socket(listener);
        WSACleanup();
        return 1;
    }

    std::cout << "Listening on address = " << HOST << ", port=" << PORT << '\n';
#else
    const char* path = "/tmp/binaryipc.sock";
    std::remove(path);

    Socket listener = socket(AF_UNIX, SOCK_STREAM, 0);
    if (listener == INVALID_SOCKET_VALUE)
    {
        logger->error("socket() failed");
        return 1;
    }

    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    if (std::strlen(path) >= sizeof(address.sun_path))
    {
        logger->error("Unix socket path too long");
        close_socket(listener);
        return 1;
    }
    std::strcpy(address.sun_path, path);

    if (bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) <
            0 ||
        listen(listener, 1) < 0)
    {
        logger->error("bind/listen failed");
        close_socket(listener);
        std::remove(path);
        return 1;
    }

    std::cerr << "Listening on " << path << '\n';
#endif

    while (true)
    {
        auto client = accept(listener, nullptr, nullptr);
        if (client == INVALID_SOCKET_VALUE)
        {
            logger->error("Failed to accept connection from client");
        }
        else
        {
            handle_client(client);
            logger->info("Closing client connection");
        }
    }

    close_socket(listener);

#ifdef _WIN32
    WSACleanup();
#else
    std::remove(path);
#endif

    return 0;
}

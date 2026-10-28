#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

// Status codes for responses sent to the client
const uint8_t OK = 0x00;
const uint8_t FRAME_ERROR = 0x01;

// Host and port information
const std::string HOST = "127.0.0.1";
const uint16_t PORT = 1753;

// Maximum sizes for components of the frame such as namespace, key, and value
const uint32_t MAX_FRAME_SIZE = 4 + 1 + 1 + 2 + 2 + 256 + 1024 + 4096 + 4;
const uint8_t MAX_NAMESPACE_LENGTH = 256;
const uint16_t MAX_KEY_PAYLOAD_SIZE = 1024;
const uint16_t MAX_VALUE_PAYLOAD_SIZE = 4096;

// Endianass types for interpreting the frame data
enum Endian_Type
{
    BIG_ENDIAN = 0x00,
    LITTLE_ENDIAN = 0x01
};

// Default endian type
const Endian_Type DEFAULT_ENDIAN_TYPE = BIG_ENDIAN;

// Structure of a binary frame sent by the client
struct Frame
{
    uint8_t endian; // endianness of the frame, 0x00 for big-endian, 0x01 for
                    // little-endian. Anything else is treated as an error
    std::array<uint8_t, 4> header{}; // length of the frame
    uint8_t operation; // operation: NAMESPACE(0x00), GET(0x01), SET(0x02),
                       // DELETE(0x03)
    uint8_t namespace_length;              // length of namespace
    std::array<uint8_t, 2> key_length{};   // length of the frame
    std::array<uint8_t, 2> value_length{}; // length of the frame
    std::vector<uint8_t> _namespace;       // namespace
    std::vector<uint8_t> key;              // key
    std::vector<uint8_t> value;            // value
    std::array<uint8_t, 4> footer{};       // footer for CRC check
};

// KVStore class definition
class KVStore
{
  public:
    using Key = std::string;
    using Value = std::string;

    KVStore() = default;
    ~KVStore() = default;

    bool set(const std::string& ns, const std::string& key,
             const std::string& value);
    std::optional<std::string> get(const std::string& ns,
                                   const std::string& key);
    bool del(const std::string& ns, const std::string& key);

  private:
    std::unordered_map<Key, Value> storage;
};

bool KVStore::set(const std::string& ns, const std::string& key,
                  const std::string& value)
{
    std::string namespaced_key = ns + ":" + key;
    storage[namespaced_key] = value;
    return true;
}

std::optional<std::string> KVStore::get(const std::string& ns,
                                        const std::string& key)
{
    std::string namespaced_key = ns + ":" + key;
    auto it = storage.find(namespaced_key);
    if (it != storage.end())
    {
        return it->second;
    }
    return std::nullopt;
}

bool KVStore::del(const std::string& ns, const std::string& key)
{
    std::string namespaced_key = ns + ":" + key;
    return storage.erase(namespaced_key) > 0;
}
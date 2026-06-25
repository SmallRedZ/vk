// proto_decode.cpp
//
// orig:
//   function_1800d2d00 @0x1800d2d00  -- protoDecodeHeader
//   function_1800d1570 @0x1800d1570  -- protoDecodeBody
//
// These implement the XOR + session-key decryption applied to inbound frames.
// The session key is the per-byte key array decoded in clientBootstrap (g_perByteKey).

#include <cstdint>
#include <cstring>

extern std::uint8_t  g_sessionKeyLen;
extern char          g_perByteKey[];
extern std::uint8_t  g_obfKey;

// ---------------------------------------------------------------------------
// orig: function_1800d2d00 @0x1800d2d00
// Decrypt the 32-byte frame header in-place using the per-byte session key.
// Each byte i of the header is XOR'd with g_perByteKey[i % g_sessionKeyLen].
// ---------------------------------------------------------------------------
void protoDecodeHeader(void* dstBuf, void* /*keyGlobal*/, void* outBuf, std::uint8_t keyLen)
{
    if (!dstBuf || keyLen == 0) return;
    std::uint8_t* dst = static_cast<std::uint8_t*>(dstBuf);
    const std::uint8_t* key = static_cast<const std::uint8_t*>(
        outBuf ? outBuf : static_cast<void*>(g_perByteKey));
    for (int i = 0; i < 32; ++i)
        dst[i] ^= key[i % keyLen];
}

// ---------------------------------------------------------------------------
// orig: function_1800d1570 @0x1800d1570
// Decrypt the body of an inbound frame using the same per-byte key scheme,
// then write the decrypted length into *outLenOut.
// ---------------------------------------------------------------------------
void protoDecodeBody(std::int64_t body, std::int64_t bodyLen, std::int64_t bodyOut,
                     std::int64_t* outLenOut, void* outBuf, std::uint8_t keyLen)
{
    if (!body || bodyLen <= 0 || keyLen == 0) {
        if (outLenOut) *outLenOut = 0;
        return;
    }
    const std::uint8_t* key = static_cast<const std::uint8_t*>(
        outBuf ? outBuf : static_cast<void*>(g_perByteKey));
    std::uint8_t* src = reinterpret_cast<std::uint8_t*>(body);
    std::uint8_t* dst = reinterpret_cast<std::uint8_t*>(bodyOut ? bodyOut : body);
    for (std::int64_t i = 0; i < bodyLen; ++i)
        dst[i] = src[i] ^ key[i % keyLen];
    if (outLenOut) *outLenOut = bodyLen;
}

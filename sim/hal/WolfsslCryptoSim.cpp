// Host simulator: content-protection crypto backend with hashes only.
#include <CommonCrypto/CommonDigest.h>
#include <WolfsslCrypto.h>

#include <cstdlib>

namespace freeink {
namespace content {
WolfsslCrypto::WolfsslCrypto() { lastError = "not available in simulator"; }
WolfsslCrypto::~WolfsslCrypto() = default;
int32_t WolfsslCrypto::rsaPrivateRaw(const uint8_t*, size_t, const uint8_t*, size_t, uint8_t*, size_t) { return -1; }
bool WolfsslCrypto::aes128CbcDecrypt(const uint8_t*, const uint8_t*, const uint8_t*, size_t, uint8_t*) { return false; }
bool WolfsslCrypto::aes256CbcDecrypt(const uint8_t*, const uint8_t*, const uint8_t*, size_t, uint8_t*) { return false; }
bool WolfsslCrypto::x25519MakeKey(uint8_t*, uint8_t*) { return false; }
bool WolfsslCrypto::x25519SharedSecret(const uint8_t*, const uint8_t*, uint8_t*) { return false; }
bool WolfsslCrypto::hkdfSha256(const uint8_t*, size_t, const uint8_t*, size_t, uint8_t*, size_t) { return false; }
bool WolfsslCrypto::aes256GcmDecrypt(const uint8_t*, const uint8_t*, const uint8_t*, size_t, const uint8_t*, uint8_t*) {
  return false;
}
void WolfsslCrypto::sha1(const uint8_t* d, size_t n, uint8_t out[20]) { CC_SHA1(d, static_cast<CC_LONG>(n), out); }
void WolfsslCrypto::sha256(const uint8_t* d, size_t n, uint8_t out[32]) { CC_SHA256(d, static_cast<CC_LONG>(n), out); }
bool WolfsslCrypto::rsaGenerate(RsaKeyPairDer*) { return false; }
bool WolfsslCrypto::rsaPublicEncrypt(const uint8_t*, size_t, const uint8_t*, size_t, uint8_t*, size_t, size_t*) {
  return false;
}
bool WolfsslCrypto::rsaPrivateSignRaw(const uint8_t*, size_t, const uint8_t*, uint8_t*) { return false; }
bool WolfsslCrypto::aes128CbcEncrypt(const uint8_t*, const uint8_t*, const uint8_t*, size_t, uint8_t*) { return false; }
bool WolfsslCrypto::pkcs12Extract(const uint8_t*, size_t, const std::string&, std::vector<uint8_t>*,
                                  std::vector<uint8_t>*) {
  return false;
}
void WolfsslCrypto::randomBytes(uint8_t* out, size_t len) { arc4random_buf(out, len); }
}  // namespace content
}  // namespace freeink

#include "LeoSign.h"

#include <cstring>

namespace leo {
namespace {

constexpr uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

inline uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

class Sha256 {
 public:
  void update(const uint8_t* data, size_t len) {
    for (size_t i = 0; i < len; ++i) {
      block[fill++] = data[i];
      if (fill == 64) {
        compress();
        fill = 0;
      }
    }
    bits += static_cast<uint64_t>(len) * 8;
  }
  void update(const std::string& s) { update(reinterpret_cast<const uint8_t*>(s.data()), s.size()); }
  void finish(uint8_t out[32]) {
    const uint64_t total = bits;
    const uint8_t one = 0x80, zero = 0;
    update(&one, 1);
    while (fill != 56) update(&zero, 1);
    uint8_t length[8];
    for (int i = 0; i < 8; ++i) length[i] = static_cast<uint8_t>(total >> (56 - 8 * i));
    update(length, 8);
    for (int i = 0; i < 8; ++i)
      for (int j = 0; j < 4; ++j) out[4 * i + j] = static_cast<uint8_t>(h[i] >> (24 - 8 * j));
  }

 private:
  void compress() {
    uint32_t w[64];
    for (int i = 0; i < 16; ++i)
      w[i] = (uint32_t(block[4 * i]) << 24) | (uint32_t(block[4 * i + 1]) << 16) | (uint32_t(block[4 * i + 2]) << 8) |
             uint32_t(block[4 * i + 3]);
    for (int i = 16; i < 64; ++i) {
      const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
      const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; ++i) {
      const uint32_t t1 = hh + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
      const uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
      hh = g;
      g = f;
      f = e;
      e = d + t1;
      d = c;
      c = b;
      b = a;
      a = t1 + t2;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += hh;
  }

  uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  uint8_t block[64] = {};
  size_t fill = 0;
  uint64_t bits = 0;
};

std::string hex(const uint8_t* bytes, size_t len) {
  static const char digits[] = "0123456789abcdef";
  std::string out(len * 2, '0');
  for (size_t i = 0; i < len; ++i) {
    out[2 * i] = digits[bytes[i] >> 4];
    out[2 * i + 1] = digits[bytes[i] & 15];
  }
  return out;
}

bool isHex(const std::string& s, size_t len) {
  if (s.size() != len) return false;
  for (char c : s)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  return true;
}

}  // namespace

std::string sha256Hex(const std::string& data) {
  Sha256 sha;
  sha.update(data);
  uint8_t out[32];
  sha.finish(out);
  return hex(out, 32);
}

namespace {

struct Piece {
  const char* data;
  size_t size;
};

// HMAC over `count` pieces as if they were one message. The pieces are read
// where they are: a reply can be a third of the free memory.
std::string hmacPieces(const std::string& key, const Piece* pieces, const size_t count) {
  uint8_t k[64] = {};
  if (key.size() > 64) {
    Sha256 sha;
    sha.update(key);
    sha.finish(k);
  } else {
    memcpy(k, key.data(), key.size());
  }
  uint8_t pad[64];
  Sha256 inner;
  for (int i = 0; i < 64; ++i) pad[i] = k[i] ^ 0x36;
  inner.update(pad, 64);
  for (size_t i = 0; i < count; ++i) inner.update(reinterpret_cast<const uint8_t*>(pieces[i].data), pieces[i].size);
  uint8_t innerSum[32];
  inner.finish(innerSum);
  Sha256 outer;
  for (int i = 0; i < 64; ++i) pad[i] = k[i] ^ 0x5c;
  outer.update(pad, 64);
  outer.update(innerSum, 32);
  uint8_t out[32];
  outer.finish(out);
  return hex(out, 32);
}

std::string signAt(const std::string& token, const char* label, const std::string& nonce, const char* body,
                   const size_t size) {
  const Piece pieces[] = {{label, strlen(label)}, {"\n", 1}, {nonce.data(), nonce.size()}, {"\n", 1}, {body, size}};
  return hmacPieces(token, pieces, 5);
}

}  // namespace

std::string hmacSha256Hex(const std::string& key, const std::string& message) {
  const Piece whole{message.data(), message.size()};
  return hmacPieces(key, &whole, 1);
}

std::string syncSign(const std::string& token, const char* label, const std::string& nonce, const std::string& body) {
  return signAt(token, label, nonce, body.data(), body.size());
}

bool sameSecret(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  unsigned char diff = 0;
  for (size_t i = 0; i < a.size(); ++i) diff |= static_cast<unsigned char>(a[i] ^ b[i]);
  return diff == 0;
}

bool checkHello(const std::string& token, const std::string& challenge, const std::string& answer, std::string& nonce) {
  // "leo1 " + 32 hex + " " + 64 hex, then an optional newline.
  if (answer.compare(0, 5, "leo1 ") != 0 || answer.size() < 5 + 32 + 1 + 64) return false;
  const std::string got = answer.substr(5, 32);
  const std::string proof = answer.substr(38, 64);
  if (answer[37] != ' ' || !isHex(got, 32) || !isHex(proof, 64)) return false;
  if (answer.size() > 102 && answer.substr(102) != "\n") return false;
  if (!sameSecret(proof, syncSign(token, "hello", challenge, got))) return false;
  nonce = got;
  return true;
}

bool checkReply(const std::string& token, const std::string& nonce, std::string& reply) {
  if (reply.size() < 4 + 64 + 1 || reply.compare(0, 4, "sig ") != 0 || reply[68] != '\n') return false;
  const std::string signature = reply.substr(4, 64);
  if (!sameSecret(signature, signAt(token, "down", nonce, reply.data() + 69, reply.size() - 69))) return false;
  reply.erase(0, 69);
  return true;
}

}  // namespace leo

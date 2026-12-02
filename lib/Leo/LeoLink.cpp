#include "LeoLink.h"

#include <new>

namespace leo::link {

std::string frame(const char kind, const std::string& payload) {
  std::string out;
  out.reserve(HEADER_BYTES + payload.size());
  out.push_back(kind);
  const uint32_t length = static_cast<uint32_t>(payload.size());
  for (int i = 0; i < 4; ++i) out.push_back(static_cast<char>((length >> (8 * i)) & 0xFF));
  out.append(payload);
  return out;
}

void Assembler::reset() {
  state = State::Header;
  headerFill = 0;
  messageKind = 0;
  expected = 0;
  payload = std::string();
}

bool Assembler::feed(const uint8_t* data, size_t size) {
  while (size > 0) {
    if (state == State::Ready) {
      // A new message began before the last was taken: the caller fell behind.
      reset();
      return false;
    }
    if (state == State::Header) {
      header[headerFill++] = *data++;
      --size;
      if (headerFill < HEADER_BYTES) continue;
      messageKind = static_cast<char>(header[0]);
      expected = static_cast<size_t>(header[1]) | static_cast<size_t>(header[2]) << 8 |
                 static_cast<size_t>(header[3]) << 16 | static_cast<size_t>(header[4]) << 24;
      if (expected > MAX_MESSAGE_BYTES) {
        reset();
        return false;
      }
      payload = std::string();
      // One allocation of the whole size, refused cleanly when the heap cannot give it.
      char* probe = new (std::nothrow) char[expected + 1];
      if (probe == nullptr) {
        reset();
        return false;
      }
      delete[] probe;
      payload.reserve(expected);
      state = expected == 0 ? State::Ready : State::Payload;
      continue;
    }
    const size_t take = expected - payload.size() < size ? expected - payload.size() : size;
    payload.append(reinterpret_cast<const char*>(data), take);
    data += take;
    size -= take;
    if (payload.size() == expected) state = State::Ready;
  }
  return true;
}

std::string Assembler::take() {
  std::string out = std::move(payload);
  reset();
  return out;
}

std::string uploadPayload(const std::string& nonce, const std::string& signature, const std::string& body) {
  std::string out;
  out.reserve(nonce.size() + signature.size() + 2 + body.size());
  out.append(nonce).append("\n").append(signature).append("\n").append(body);
  return out;
}

bool parseUpload(const std::string& payload, std::string& nonce, std::string& signature, std::string& body) {
  const size_t first = payload.find('\n');
  if (first == std::string::npos) return false;
  const size_t second = payload.find('\n', first + 1);
  if (second == std::string::npos) return false;
  nonce = payload.substr(0, first);
  signature = payload.substr(first + 1, second - first - 1);
  body = payload.substr(second + 1);
  return !nonce.empty() && !signature.empty();
}

}  // namespace leo::link

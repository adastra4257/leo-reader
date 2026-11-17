#pragma once
// Signed sync with Leo's service. The reader never sends its token: it sends a
// random challenge, Leo answers with a one-time number and proof that it holds
// the token, and only then is the list uploaded, signed over that number. Leo's
// reply is signed too, so nothing on the way can read the token, pose as Leo,
// or change or replay what is sent. Must match leo/reader.py.
#include <cstdint>
#include <string>

namespace leo {

// SHA-256 and HMAC-SHA256 (FIPS 180-4, RFC 2104), as lowercase hex.
std::string sha256Hex(const std::string& data);
std::string hmacSha256Hex(const std::string& key, const std::string& message);

// HMAC(token, label "\n" nonce "\n" body), as leo/reader.py sign().
std::string syncSign(const std::string& token, const char* label, const std::string& nonce, const std::string& body);

// Checks Leo's answer to `challenge` ("leo1 <nonce> <proof>\n"). On success,
// `nonce` receives the one-time number to sign the upload with.
bool checkHello(const std::string& token, const std::string& challenge, const std::string& answer,
                std::string& nonce);

// Checks a signed reply ("sig <hex>\n" then the reply) and leaves the reply
// itself in `reply`. False, with `reply` untouched, if the signature is wrong.
bool checkReply(const std::string& token, const std::string& nonce, std::string& reply);

// Equal-time comparison of two strings.
bool sameSecret(const std::string& a, const std::string& b);

}  // namespace leo

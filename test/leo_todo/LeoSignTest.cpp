#include <LeoSign.h>
#include <gtest/gtest.h>

using namespace leo;

TEST(LeoSign, Sha256KnownAnswers) {
  EXPECT_EQ(sha256Hex(""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  EXPECT_EQ(sha256Hex("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  EXPECT_EQ(sha256Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
            "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  EXPECT_EQ(sha256Hex(std::string(1000000, 'a')),
            "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST(LeoSign, HmacRfc4231) {
  EXPECT_EQ(hmacSha256Hex(std::string(20, '\x0b'), "Hi There"),
            "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7");
  EXPECT_EQ(hmacSha256Hex("Jefe", "what do ya want for nothing?"),
            "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
  // A key longer than the block is hashed first (test case 6).
  EXPECT_EQ(hmacSha256Hex(std::string(131, '\xaa'), "Test Using Larger Than Block-Size Key - Hash Key First"),
            "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54");
}

// The same values leo/reader.py produces.
const std::string TOKEN = "0123456789abcdef0123456789abcdef";


TEST(LeoSign, MatchesTheServer) {
  std::string challenge, nonce;
  for (int i = 0; i < 16; ++i) challenge += "ab", nonce += "cd";
  EXPECT_EQ(syncSign(TOKEN, "hello", challenge, nonce),
            "90277fad39abd574e1043cc29055c01612dc462c768e412cff1675571ee08326");
  EXPECT_EQ(syncSign(TOKEN, "down", nonce, "rev 3\nT a task\n"),
            "d388e71ddfc6e0cc0651590acd999bb3e5a01a72b7eec8dd7473b651a7852139");
}

TEST(LeoSign, Hello) {
  std::string challenge, sent;
  for (int i = 0; i < 16; ++i) challenge += "ab", sent += "cd";
  const std::string answer = "leo1 " + sent + " 90277fad39abd574e1043cc29055c01612dc462c768e412cff1675571ee08326\n";
  std::string nonce;
  ASSERT_TRUE(checkHello(TOKEN, challenge, answer, nonce));
  EXPECT_EQ(nonce, sent);

  std::string untouched = "x";
  EXPECT_FALSE(checkHello("other-token", challenge, answer, untouched));
  EXPECT_EQ(untouched, "x");
  std::string otherChallenge(32, 'e');
  EXPECT_FALSE(checkHello(TOKEN, otherChallenge, answer, untouched));
  EXPECT_FALSE(checkHello(TOKEN, challenge, "leo! 8377", untouched));
  EXPECT_FALSE(checkHello(TOKEN, challenge, answer + "extra", untouched));
  EXPECT_FALSE(checkHello(TOKEN, challenge, "", untouched));
}

TEST(LeoSign, Reply) {
  std::string nonce;
  for (int i = 0; i < 16; ++i) nonce += "cd";
  const std::string body = "rev 3\nT a task\n";
  std::string reply = "sig d388e71ddfc6e0cc0651590acd999bb3e5a01a72b7eec8dd7473b651a7852139\n" + body;
  ASSERT_TRUE(checkReply(TOKEN, nonce, reply));
  EXPECT_EQ(reply, body);

  std::string changed = "sig d388e71ddfc6e0cc0651590acd999bb3e5a01a72b7eec8dd7473b651a7852139\nrev 3\nT another\n";
  EXPECT_FALSE(checkReply(TOKEN, nonce, changed));
  std::string unsigned_ = body;
  EXPECT_FALSE(checkReply(TOKEN, nonce, unsigned_));
  EXPECT_EQ(unsigned_, body);
  std::string otherNonce(32, 'e');
  std::string replayed = "sig d388e71ddfc6e0cc0651590acd999bb3e5a01a72b7eec8dd7473b651a7852139\n" + body;
  EXPECT_FALSE(checkReply(TOKEN, otherNonce, replayed));
}

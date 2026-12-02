#include <LeoLink.h>
#include <gtest/gtest.h>

#include <string>

using leo::link::Assembler;

// The app's Link.swift is tested against these same bytes.
TEST(LeoLinkTest, AFrameIsKindLengthPayload) {
  EXPECT_EQ(leo::link::frame('C', "abc"), std::string("C\x03\x00\x00\x00" "abc", 8));
  const std::string big(300, 'x');
  const std::string framed = leo::link::frame('R', big);
  EXPECT_EQ(framed.substr(0, 5), std::string("R\x2c\x01\x00\x00", 5));
  EXPECT_EQ(framed.size(), 305u);
}

TEST(LeoLinkTest, PiecesOfAnySizeMakeTheSameMessages) {
  // Each message is cut into pieces on its own, as the device and the phone send them.
  const std::string messages[] = {leo::link::frame('U', "first message"), leo::link::frame('S', ""),
                                  leo::link::frame('E', std::string(1000, 'e'))};
  for (size_t piece : {1u, 2u, 5u, 7u, 20u, 244u, 4000u}) {
    Assembler assembler;
    std::string kinds;
    std::string last;
    for (const std::string& framed : messages) {
      for (size_t pos = 0; pos < framed.size(); pos += piece) {
        const size_t n = std::min(piece, framed.size() - pos);
        ASSERT_TRUE(assembler.feed(reinterpret_cast<const uint8_t*>(framed.data() + pos), n));
      }
      ASSERT_TRUE(assembler.ready()) << "piece " << piece;
      kinds.push_back(assembler.kind());
      last = assembler.take();
    }
    EXPECT_EQ(kinds, "USE") << "piece " << piece;
    EXPECT_EQ(last, std::string(1000, 'e'));
  }
}

TEST(LeoLinkTest, AWholeMessageInOnePiece) {
  Assembler assembler;
  const std::string framed = leo::link::frame('H', "leo1 aa bb\n");
  ASSERT_TRUE(assembler.feed(reinterpret_cast<const uint8_t*>(framed.data()), framed.size()));
  ASSERT_TRUE(assembler.ready());
  EXPECT_EQ(assembler.kind(), 'H');
  EXPECT_EQ(assembler.take(), "leo1 aa bb\n");
  EXPECT_FALSE(assembler.ready());
}

TEST(LeoLinkTest, AMessageTooLongIsRefused) {
  Assembler assembler;
  const uint8_t header[] = {'R', 0xFF, 0xFF, 0xFF, 0x7F};
  EXPECT_FALSE(assembler.feed(header, sizeof(header)));
  EXPECT_FALSE(assembler.ready());
  const std::string ok = leo::link::frame('S', "");
  EXPECT_TRUE(assembler.feed(reinterpret_cast<const uint8_t*>(ok.data()), ok.size()));  // starts clean
  EXPECT_TRUE(assembler.ready());
}

TEST(LeoLinkTest, TheUploadCarriesItsNonceAndSignature) {
  const std::string payload = leo::link::uploadPayload("n0nce", "516", "- [ ] one\n- [x] two\n");
  std::string nonce, signature, body;
  ASSERT_TRUE(leo::link::parseUpload(payload, nonce, signature, body));
  EXPECT_EQ(nonce, "n0nce");
  EXPECT_EQ(signature, "516");
  EXPECT_EQ(body, "- [ ] one\n- [x] two\n");
  EXPECT_FALSE(leo::link::parseUpload("no newline", nonce, signature, body));
}

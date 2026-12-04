#include <gtest/gtest.h>
#include <tether/bluetooth/tapbacks.hpp>

using namespace tether::bluetooth;

TEST(Tapbacks, ParsesEachVerbWithAQuote) {
    const std::vector<std::pair<std::string, std::string>> cases{
        {"Loved “dinner at seven”", "\xE2\x9D\xA4\xEF\xB8\x8F"},
        {"Liked “dinner at seven”", "\xF0\x9F\x91\x8D"},
        {"Disliked “dinner at seven”", "\xF0\x9F\x91\x8E"},
        {"Laughed at “dinner at seven”", "\xF0\x9F\x98\x82"},
        {"Emphasized “dinner at seven”", "\xE2\x80\xBC\xEF\xB8\x8F"},
        {"Questioned “dinner at seven”", "\xE2\x9D\x93"},
    };
    for (const auto& [body, emoji] : cases) {
        Tapback tapback;
        ASSERT_TRUE(parse_tapback(body, tapback)) << body;
        EXPECT_EQ(tapback.emoji, emoji) << body;
        EXPECT_EQ(tapback.quoted, "dinner at seven") << body;
        EXPECT_FALSE(tapback.attachment) << body;
    }
}

TEST(Tapbacks, ParsesACustomEmojiReaction) {
    Tapback tapback;
    ASSERT_TRUE(parse_tapback("Reacted \xF0\x9F\x8E\x89 to “we did it”", tapback));
    EXPECT_EQ(tapback.emoji, "\xF0\x9F\x8E\x89");
    EXPECT_EQ(tapback.quoted, "we did it");
}

TEST(Tapbacks, ParsesAReactionToAnAttachment) {
    Tapback tapback;
    ASSERT_TRUE(parse_tapback("Loved an image", tapback));
    EXPECT_TRUE(tapback.attachment);
    ASSERT_TRUE(parse_tapback("Laughed at a photo", tapback));
    EXPECT_TRUE(tapback.attachment);
}

TEST(Tapbacks, KeepsAQuoteThatSpansLines) {
    Tapback tapback;
    ASSERT_TRUE(parse_tapback("Loved “line one\n\nline two”", tapback));
    EXPECT_EQ(tapback.quoted, "line one\n\nline two");
}

TEST(Tapbacks, RejectsOrdinaryMessages) {
    Tapback tapback;
    EXPECT_FALSE(parse_tapback("Loved it, thanks!", tapback));
    EXPECT_FALSE(parse_tapback("Liked", tapback));
    EXPECT_FALSE(parse_tapback("Loved “”", tapback)) << "an empty quote names nothing";
    EXPECT_FALSE(parse_tapback("Removed a heart from “hi”", tapback));
    EXPECT_FALSE(parse_tapback("Reacted to nothing", tapback));
    EXPECT_FALSE(parse_tapback("", tapback));
}

TEST(Tapbacks, TargetsTheNearestEarlierMessageWithTheQuotedText) {
    const std::vector<std::string> bodies{
        "ok",
        "see you soon",
        "ok",
        "Liked “ok”",
        "Loved “see you soon”",
    };
    const auto targets = tapback_targets(bodies);
    EXPECT_EQ(targets, (std::vector<int>{-1, -1, -1, 2, 1}));
}

TEST(Tapbacks, IgnoresTrailingWhitespaceOnTheTarget) {
    const std::vector<std::string> bodies{"John Smith ", "Loved “John Smith ”"};
    EXPECT_EQ(tapback_targets(bodies), (std::vector<int>{-1, 0}));
}

TEST(Tapbacks, MatchesAQuoteShortenedWithAnEllipsis) {
    const std::vector<std::string> bodies{"a very long message that goes on", "Loved “a very long…”"};
    EXPECT_EQ(tapback_targets(bodies), (std::vector<int>{-1, 0}));
}

TEST(Tapbacks, TargetsTheNearestEarlierAttachment) {
    const std::vector<std::string> bodies{
        "Attachment: 1 Photo", "nice", "Attachment: 1 Photo", "Loved an image", "Laughed at an image"};
    EXPECT_EQ(tapback_targets(bodies), (std::vector<int>{-1, -1, -1, 2, 2}));
}

TEST(Tapbacks, LeavesAReactionWithNoTargetUnattached) {
    const std::vector<std::string> bodies{"hello", "Loved “something not here”", "Loved an image"};
    EXPECT_EQ(tapback_targets(bodies), (std::vector<int>{-1, -1, -1}));
}

TEST(Tapbacks, NeverTargetsAnotherReaction) {
    const std::vector<std::string> bodies{"Loved “x”", "Liked “Loved “x””"};
    EXPECT_EQ(tapback_targets(bodies), (std::vector<int>{-1, -1}));
}

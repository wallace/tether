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

TEST(Tapbacks, ParsesAReactionThatStartsWithTheSendersName) {
    Tapback tapback;
    ASSERT_TRUE(parse_tapback("Kelly reacted \xE2\x9D\xA4\xEF\xB8\x8F to “thanks for sharing”", tapback));
    EXPECT_EQ(tapback.emoji, "\xE2\x9D\xA4\xEF\xB8\x8F");
    EXPECT_EQ(tapback.quoted, "thanks for sharing");

    ASSERT_TRUE(parse_tapback("Callie liked “apply to honors ”", tapback));
    EXPECT_EQ(tapback.emoji, "\xF0\x9F\x91\x8D");
    EXPECT_EQ(tapback.quoted, "apply to honors ");

    ASSERT_TRUE(parse_tapback("Mary Ann laughed at an image", tapback));
    EXPECT_TRUE(tapback.attachment);
}

TEST(Tapbacks, RejectsNameFirstLookalikes) {
    Tapback tapback;
    EXPECT_FALSE(parse_tapback("She loved it", tapback));
    EXPECT_FALSE(parse_tapback("I said “hi” and she liked “that”", tapback)) << "a quote before the verb is not a name";
    EXPECT_FALSE(parse_tapback("Kelly Loved “x”", tapback)) << "after a name the verb is lower case";
}

namespace {
    Message stored(const std::string& handle, const std::string& thread, const std::string& body) {
        Message message;
        message.handle = handle;
        message.thread_key = thread;
        message.body = body;
        message.timestamp = 1000;
        return message;
    }
} // namespace

TEST(Tapbacks, FindsTheOneThreadHoldingAQuote) {
    MessageStore store;
    store.add(stored("1", "group:name:trip", "Great pic! And I love your stories"));
    store.add(stored("2", "tel:+15550000001", "see you soon"));
    EXPECT_EQ(thread_of_quote(store, "Great pic! And I love your stories"), "group:name:trip");
    EXPECT_EQ(thread_of_quote(store, "Great pic!…"), "group:name:trip");
    EXPECT_EQ(thread_of_quote(store, "not stored anywhere"), "");
}

TEST(Tapbacks, GivesNoThreadWhenAQuoteIsInTwo) {
    MessageStore store;
    store.add(stored("1", "group:name:trip", "ok"));
    store.add(stored("2", "tel:+15550000001", "ok"));
    EXPECT_EQ(thread_of_quote(store, "ok"), "");
}

TEST(Tapbacks, IgnoresReactionsWhenFindingAQuote) {
    MessageStore store;
    store.add(stored("1", "tel:+15550000001", "Loved “ok”"));
    EXPECT_EQ(thread_of_quote(store, "Loved “ok”"), "");
}

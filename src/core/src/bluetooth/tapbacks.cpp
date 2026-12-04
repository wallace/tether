#include "tether/bluetooth/tapbacks.hpp"

#include <algorithm>
#include <array>

namespace tether::bluetooth {

    namespace {

        const std::string OPEN_QUOTE = "\xE2\x80\x9C";  // “
        const std::string CLOSE_QUOTE = "\xE2\x80\x9D"; // ”
        const std::string ELLIPSIS = "\xE2\x80\xA6";    // …

        struct Verb {
            const char* prefix;
            const char* emoji;
        };

        constexpr std::array<Verb, 6> VERBS{{
            {"Loved ", "\xE2\x9D\xA4\xEF\xB8\x8F"},      // ❤️
            {"Liked ", "\xF0\x9F\x91\x8D"},              // 👍
            {"Disliked ", "\xF0\x9F\x91\x8E"},           // 👎
            {"Laughed at ", "\xF0\x9F\x98\x82"},         // 😂
            {"Emphasized ", "\xE2\x80\xBC\xEF\xB8\x8F"}, // ‼️
            {"Questioned ", "\xE2\x9D\x93"},             // ❓
        }};

        // What iOS says in place of a quote for a reaction to an attachment.
        constexpr std::array<const char*, 6> ATTACHMENT_OBJECTS{
            "an image", "a photo", "a video", "a movie", "an attachment", "a sticker"};

        bool starts_with(const std::string& text, const std::string& prefix) { return text.rfind(prefix, 0) == 0; }

        bool ends_with(const std::string& text, const std::string& suffix) {
            return text.size() >= suffix.size() &&
                   text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
        }

        std::string trim(const std::string& text) {
            const size_t begin = text.find_first_not_of(" \t\r\n");
            if (begin == std::string::npos)
                return {};
            const size_t end = text.find_last_not_of(" \t\r\n");
            return text.substr(begin, end - begin + 1);
        }

        // The object of the verb: a quoted message or an attachment.
        bool parse_object(const std::string& object, Tapback& out) {
            for (const char* word : ATTACHMENT_OBJECTS) {
                if (object == word) {
                    out.attachment = true;
                    return true;
                }
            }
            if (object.size() <= OPEN_QUOTE.size() + CLOSE_QUOTE.size() || !starts_with(object, OPEN_QUOTE) ||
                !ends_with(object, CLOSE_QUOTE))
                return false;
            const size_t length = object.size() - OPEN_QUOTE.size() - CLOSE_QUOTE.size();
            out.quoted = object.substr(OPEN_QUOTE.size(), length);
            return true;
        }

        bool is_attachment(const std::string& body) { return starts_with(body, "Attachment:"); }

        // Whether a message body is what a reaction quoted. iOS may shorten a
        // long quote with an ellipsis, and trims the whitespace a body can keep.
        bool quotes(const std::string& quoted, const std::string& body) {
            const std::string q = trim(quoted);
            const std::string b = trim(body);
            if (q.empty())
                return false;
            if (q == b)
                return true;
            if (ends_with(q, ELLIPSIS)) {
                const std::string head = trim(q.substr(0, q.size() - ELLIPSIS.size()));
                return !head.empty() && starts_with(b, head);
            }
            return false;
        }

    } // namespace

    namespace {

        // "Loved “…”" or "Reacted 🎉 to “…”". Some senders' reactions arrive
        // after their name instead, with the verb in lower case.
        bool parse_phrase(const std::string& text, bool capitalized, Tapback& out) {
            for (const auto& verb : VERBS) {
                std::string prefix = verb.prefix;
                if (!capitalized)
                    prefix[0] = static_cast<char>(prefix[0] - 'A' + 'a');
                if (!starts_with(text, prefix))
                    continue;
                Tapback parsed;
                parsed.emoji = verb.emoji;
                if (!parse_object(text.substr(prefix.size()), parsed))
                    return false;
                out = std::move(parsed);
                return true;
            }

            const std::string reacted = capitalized ? "Reacted " : "reacted ";
            static const std::string TO = " to ";
            if (!starts_with(text, reacted))
                return false;
            const size_t to = text.find(TO, reacted.size());
            if (to == std::string::npos || to == reacted.size())
                return false;
            Tapback parsed;
            parsed.emoji = text.substr(reacted.size(), to - reacted.size());
            if (!parse_object(text.substr(to + TO.size()), parsed))
                return false;
            out = std::move(parsed);
            return true;
        }

        // Longest name accepted before a lower-case verb, in bytes.
        constexpr size_t MAX_NAME_LENGTH = 64;

    } // namespace

    bool parse_tapback(const std::string& body, Tapback& out) {
        const std::string text = trim(body);
        if (parse_phrase(text, true, out))
            return true;

        // "Kelly reacted ❤️ to “…”", "Callie liked “…”": a name, then the verb.
        const size_t limit = std::min({text.size(), MAX_NAME_LENGTH, text.find(OPEN_QUOTE), text.find('\n')});
        for (size_t space = text.find(' '); space != std::string::npos && space < limit;
             space = text.find(' ', space + 1)) {
            if (parse_phrase(text.substr(space + 1), false, out))
                return true;
        }
        return false;
    }

    bool tapback_quotes(const std::string& quoted, const std::string& body) { return quotes(quoted, body); }

    std::string thread_of_quote(const MessageStore& store, const std::string& quoted) {
        if (trim(quoted).empty())
            return {};
        std::string found;
        for (const Thread& thread : store.threads()) {
            for (const Message& message : store.messages(thread.key)) {
                Tapback ignored;
                if (!quotes(quoted, message.body) || parse_tapback(message.body, ignored))
                    continue;
                // The same text in two conversations says nothing about which one.
                if (!found.empty() && found != thread.key)
                    return {};
                found = thread.key;
                break;
            }
        }
        return found;
    }

    std::vector<int> tapback_targets(const std::vector<std::string>& bodies) {
        std::vector<int> targets(bodies.size(), -1);
        std::vector<bool> reaction(bodies.size(), false);
        std::vector<Tapback> parsed(bodies.size());
        for (size_t i = 0; i < bodies.size(); ++i)
            reaction[i] = parse_tapback(bodies[i], parsed[i]);

        for (size_t i = 0; i < bodies.size(); ++i) {
            if (!reaction[i])
                continue;
            for (size_t j = i; j-- > 0;) {
                if (reaction[j])
                    continue;
                const bool hit = parsed[i].attachment ? is_attachment(bodies[j]) : quotes(parsed[i].quoted, bodies[j]);
                if (hit) {
                    targets[i] = static_cast<int>(j);
                    break;
                }
            }
        }
        return targets;
    }

} // namespace tether::bluetooth

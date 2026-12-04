#pragma once

#include <string>
#include <vector>

#include "tether/bluetooth/messages.hpp"

namespace tether::bluetooth {

    // A reaction ("tapback") as it arrives over MAP: plain text such as
    // Loved “See you at 7” or Laughed at an image. MAP has no reaction type
    // and no reference to the message reacted to, so both come from the text.
    struct Tapback {
        // What the bubble shows: ❤️, 👍, 👎, 😂, ‼️, ❓ or the emoji of "Reacted … to".
        std::string emoji;
        // The quoted text of the message reacted to, without the quotes.
        std::string quoted;
        // Reacted to a photo or other attachment rather than to text.
        bool attachment = false;
    };

    // Parses an English iOS reaction, either verb first (Loved “…”) or after
    // the sender's name (Kelly reacted ❤️ to “…”, Callie liked “…”). False for
    // anything else, including the "Removed a heart from …" forms, which stay
    // ordinary messages.
    bool parse_tapback(const std::string& body, Tapback& out);

    // Whether `body` is the message a reaction quoted as `quoted`: equal once
    // trimmed, or starting with a quote iOS shortened with "…".
    bool tapback_quotes(const std::string& quoted, const std::string& body);

    // The one thread holding a non-reaction message with the quoted text, or
    // empty when no thread does or more than one does.
    std::string thread_of_quote(const MessageStore& store, const std::string& quoted);

    // For each body, the index of the earlier message it reacts to, or -1 when
    // it is not a reaction or the message it names is not among `bodies`.
    // Quoted text matches the nearest earlier non-reaction message with that
    // text; an attachment reaction matches the nearest earlier attachment.
    std::vector<int> tapback_targets(const std::vector<std::string>& bodies);

} // namespace tether::bluetooth

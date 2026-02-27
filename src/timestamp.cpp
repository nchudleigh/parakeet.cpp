#include "parakeet/timestamp.hpp"

namespace parakeet {

// ─── Word-Level Grouping
// ──────────────────────────────────────────────────────

// SentencePiece word boundary marker: U+2581 (▁) encoded as 3 bytes
static const std::string SP_MARKER = "\xe2\x96\x81";

static bool starts_with_marker(const std::string &piece) {
    return piece.size() >= 3 && piece.compare(0, 3, SP_MARKER) == 0;
}

// WordPiece continuation token: starts with ##
static bool is_wordpiece_continuation(const std::string &piece) {
    return piece.size() >= 2 && piece[0] == '#' && piece[1] == '#';
}

static bool is_sentence_end(const std::string &word) {
    if (word.empty())
        return false;
    char last = word.back();
    return last == '.' || last == '?' || last == '!';
}

// Detect vocab format from pieces
enum class VocabFormat { SentencePiece, WordPiece };
static VocabFormat detect_format(const std::vector<std::string> &pieces) {
    for (const auto &p : pieces) {
        if (starts_with_marker(p))
            return VocabFormat::SentencePiece;
        if (is_wordpiece_continuation(p))
            return VocabFormat::WordPiece;
    }
    return VocabFormat::SentencePiece;
}

std::vector<WordTimestamp>
group_timestamps(const std::vector<TimestampedToken> &tokens,
                 const std::vector<std::string> &pieces, TimestampMode mode) {
    if (tokens.empty())
        return {};

    auto fmt = detect_format(pieces);

    std::vector<WordTimestamp> words;
    std::string current_word;
    int word_start_frame = tokens[0].start_frame;
    int word_end_frame = tokens[0].end_frame;

    for (const auto &tok : tokens) {
        if (tok.token_id < 0 ||
            tok.token_id >= static_cast<int>(pieces.size())) {
            continue;
        }

        const std::string &piece = pieces[tok.token_id];

        bool new_word;
        if (fmt == VocabFormat::WordPiece) {
            // WordPiece: new word = no ## prefix
            new_word = !is_wordpiece_continuation(piece) &&
                       !current_word.empty();
        } else {
            // SentencePiece: new word = has ▁ prefix
            new_word = starts_with_marker(piece);
        }

        if (new_word && !current_word.empty()) {
            words.push_back({current_word, frame_to_seconds(word_start_frame),
                             frame_to_seconds(word_end_frame)});
            current_word.clear();
            word_start_frame = tok.start_frame;
        }

        // Append piece to current word (strip markers)
        if (starts_with_marker(piece)) {
            current_word += piece.substr(3);
        } else if (is_wordpiece_continuation(piece)) {
            current_word += piece.substr(2);
        } else {
            current_word += piece;
        }
        word_end_frame = tok.end_frame;
    }

    // Flush last word
    if (!current_word.empty()) {
        words.push_back({current_word, frame_to_seconds(word_start_frame),
                         frame_to_seconds(word_end_frame)});
    }

    // If sentence mode, merge words into sentences
    if (mode == TimestampMode::Sentences) {
        std::vector<WordTimestamp> sentences;
        std::string current_sentence;
        float sent_start = 0.0f;
        float sent_end = 0.0f;

        for (const auto &w : words) {
            if (current_sentence.empty()) {
                sent_start = w.start;
            } else {
                current_sentence += ' ';
            }
            current_sentence += w.word;
            sent_end = w.end;

            if (is_sentence_end(w.word)) {
                sentences.push_back({current_sentence, sent_start, sent_end});
                current_sentence.clear();
            }
        }

        // Flush remaining
        if (!current_sentence.empty()) {
            sentences.push_back({current_sentence, sent_start, sent_end});
        }

        return sentences;
    }

    return words;
}

} // namespace parakeet

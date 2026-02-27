#include "parakeet/vocab.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace parakeet {

void Tokenizer::load(const std::string &vocab_path) {
    std::ifstream file(vocab_path);
    if (!file) {
        throw std::runtime_error("Cannot open vocab file: " + vocab_path);
    }

    pieces_.clear();
    std::string line;
    while (std::getline(file, line)) {
        // SentencePiece .vocab format: piece<tab>score
        auto tab_pos = line.find('\t');
        if (tab_pos != std::string::npos) {
            pieces_.push_back(line.substr(0, tab_pos));
        } else if (!line.empty()) {
            pieces_.push_back(line);
        }
    }

    // Detect format: if any piece starts with ##, it's WordPiece
    format_ = VocabFormat::SentencePiece;
    for (const auto &p : pieces_) {
        if (p.size() >= 2 && p[0] == '#' && p[1] == '#') {
            format_ = VocabFormat::WordPiece;
            break;
        }
    }
}

std::string Tokenizer::decode(const std::vector<int> &token_ids) const {
    std::string result;

    if (format_ == VocabFormat::WordPiece) {
        // WordPiece: ## prefix = continuation, otherwise new word
        for (int id : token_ids) {
            if (id < 0 || id >= static_cast<int>(pieces_.size())) {
                result += "[" + std::to_string(id) + "]";
                continue;
            }
            const std::string &piece = pieces_[id];
            if (piece.size() >= 2 && piece[0] == '#' && piece[1] == '#') {
                result += piece.substr(2);
            } else {
                if (!result.empty())
                    result += ' ';
                result += piece;
            }
        }
    } else {
        // SentencePiece: concatenate pieces, then replace ▁ with space
        for (int id : token_ids) {
            if (id < 0 || id >= static_cast<int>(pieces_.size())) {
                result += "[" + std::to_string(id) + "]";
                continue;
            }
            result += pieces_[id];
        }

        const std::string marker = "\xe2\x96\x81";
        std::string output;
        size_t pos = 0;
        while (pos < result.size()) {
            if (pos + 3 <= result.size() &&
                result.compare(pos, 3, marker) == 0) {
                output += ' ';
                pos += 3;
            } else {
                output += result[pos];
                ++pos;
            }
        }
        result = output;
    }

    // Strip leading space
    if (!result.empty() && result[0] == ' ') {
        result.erase(0, 1);
    }

    return result;
}

} // namespace parakeet

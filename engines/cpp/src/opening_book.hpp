#pragma once

#include "chess.hpp"

#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

// Polyglot .bin opening book. Lookup uses a Polyglot-correct Zobrist key.
class OpeningBook {
public:
    bool load(const std::string& path);
    void clear();
    bool loaded() const { return !entries_.empty(); }

    std::optional<chess::Move> probe(const chess::Board& board);

    static std::uint64_t polyglot_key(const chess::Board& board);

private:
    struct Entry {
        std::uint64_t key = 0;
        std::uint16_t move = 0;
        std::uint16_t weight = 0;
    };

    std::optional<chess::Move> decode_move(const chess::Board& board, std::uint16_t packed) const;

    std::vector<Entry> entries_;
    std::mt19937 rng_{std::random_device{}()};
};

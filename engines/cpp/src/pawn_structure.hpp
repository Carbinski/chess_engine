#pragma once

#include "chess.hpp"
#include "tapered_score.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

class PawnTable {
public:
    PawnTable();

    TaperedScore score(const chess::Board& board);

private:
    struct Entry {
        chess::Bitboard white_pawns;
        chess::Bitboard black_pawns;
        chess::Bitboard passed;
        std::int16_t midgame = 0;
        std::int16_t endgame = 0;
    };
    static_assert(sizeof(Entry) == 32);  // 32 bytes = 1/2 of 64-byte cache line

    static constexpr int table_bits = 14;
    static constexpr std::size_t table_size = std::size_t{1} << table_bits;

    static std::size_t index_of(std::uint64_t white_pawns, std::uint64_t black_pawns);
    static TaperedScore score_side(chess::Color us, chess::Bitboard our_pawns, chess::Bitboard enemy_pawns,
                                   Entry& entry);
    static TaperedScore blocked_and_king_race(const chess::Board& board, const Entry& entry);
    static void fill_entry(chess::Bitboard white_pawns, chess::Bitboard black_pawns, Entry& entry);

    std::vector<Entry> entries_;
};

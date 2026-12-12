#include "pawn_structure.hpp"
#include "bitboard.hpp"
#include "eval_weights.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace {

struct PawnMasks {
    chess::Bitboard passed[2][64]{};
    chess::Bitboard connected[64]{};

    constexpr PawnMasks() {
        for (chess::Color color : {chess::Color::WHITE, chess::Color::BLACK}) {
            for (int sq = 0; sq < 64; ++sq) {
                passed[color][sq] = bits::passed_pawn_span(color, chess::Square(sq));
            }
        }
        for (int sq = 0; sq < 64; ++sq) {
            connected[sq] = bits::connected_neighbors(chess::Square(sq));
        }
    }
};

constexpr PawnMasks masks;

bool is_passed_pawn(chess::Color us, chess::Square sq, chess::Bitboard enemy_pawns) {
    return (enemy_pawns & masks.passed[us][sq.index()]).empty();
}

int king_distance(chess::Square a, chess::Square b) {
    const int file = std::abs(static_cast<int>(a.file()) - static_cast<int>(b.file()));
    const int rank = std::abs(static_cast<int>(a.rank()) - static_cast<int>(b.rank()));
    return std::max(file, rank);
}

bool supported_passer(chess::Color us, chess::Square sq, chess::Bitboard our_pawns) {
    return !(chess::attacks::pawn(~us, sq) & our_pawns).empty();
}

bool connected_passer(chess::Color us, chess::Square sq, chess::Bitboard our_pawns,
                      chess::Bitboard enemy_pawns) {
    chess::Bitboard neighbors = our_pawns & masks.connected[sq.index()];
    while (neighbors) {
        const chess::Square other(neighbors.pop());
        if (is_passed_pawn(us, other, enemy_pawns)) {
            return true;
        }
    }
    return false;
}

struct PawnEntry {
    chess::Bitboard white_pawns;
    chess::Bitboard black_pawns;
    chess::Bitboard passed;
    std::int16_t midgame = 0;
    std::int16_t endgame = 0;
};
static_assert(sizeof(PawnEntry) == 32); // 32 bytes = 1/2 of 64-byte cache line

PawnScore score_side(chess::Color us, chess::Bitboard our_pawns, chess::Bitboard enemy_pawns, PawnEntry& entry) {
    PawnScore score;
    chess::Bitboard remaining = our_pawns;
    while (remaining) {
        const chess::Square sq(remaining.pop());
        if (!is_passed_pawn(us, sq, enemy_pawns)) {
            continue;
        }
        const int rank = bits::relative_rank(us, sq);
        score.midgame += weights::passed_midgame[rank];
        score.endgame += weights::passed_endgame[rank];
        entry.passed = bits::with_square(entry.passed, sq);
        if (supported_passer(us, sq, our_pawns)) {
            score.midgame += weights::passed_supported_midgame;
            score.endgame += weights::passed_supported_endgame;
        }
        if (connected_passer(us, sq, our_pawns, enemy_pawns)) {
            score.midgame += weights::passed_connected_midgame;
            score.endgame += weights::passed_connected_endgame;
        }
    }
    return score;
}

PawnScore score_passer_pieces(chess::Color us, chess::Bitboard passers, chess::Bitboard occupied,
                              chess::Square our_king, chess::Square enemy_king) {
    PawnScore score;
    while (passers) {
        const chess::Square sq(passers.pop());
        const int rank = bits::relative_rank(us, sq);
        // A blocked next square keeps half the rank bonus.
        if (const auto ahead = bits::square_ahead(us, sq); ahead && bits::occupied(occupied, *ahead)) {
            const int midgame = weights::passed_midgame[rank];
            const int endgame = weights::passed_endgame[rank];
            score.midgame -= midgame - midgame / 2;
            score.endgame -= endgame - endgame / 2;
        }
        if (rank >= weights::passed_king_min_rank) {
            const chess::Square promo = bits::promotion_square(us, sq);
            const int race = king_distance(enemy_king, promo) - king_distance(our_king, promo);
            score.endgame += race * rank * weights::passed_king_scale;
        }
    }
    return score;
}

PawnScore blocked_and_king_race(const chess::Board& board, const PawnEntry& entry) {
    if (entry.passed.empty()) {
        return {};
    }
    const chess::Bitboard occupied = board.occ();
    const chess::Square white_king = board.kingSq(chess::Color::WHITE);
    const chess::Square black_king = board.kingSq(chess::Color::BLACK);
    const PawnScore white = score_passer_pieces(
        chess::Color::WHITE, entry.passed & entry.white_pawns, occupied, white_king, black_king);
    const PawnScore black = score_passer_pieces(
        chess::Color::BLACK, entry.passed & entry.black_pawns, occupied, black_king, white_king);
    return {white.midgame - black.midgame, white.endgame - black.endgame};
}

constexpr int pawn_table_bits = 14;
constexpr int pawn_table_size = 1 << pawn_table_bits;
PawnEntry pawn_table[pawn_table_size];

std::size_t pawn_table_index(std::uint64_t white_pawns, std::uint64_t black_pawns) {
    const std::uint64_t hash =
        (white_pawns * 0x9E3779B97F4A7C15ULL) ^ (black_pawns * 0xBF58476D1CE4E5B9ULL);
    return static_cast<std::size_t>(hash >> (64 - pawn_table_bits));
}

void fill_pawn_entry(chess::Bitboard white_pawns, chess::Bitboard black_pawns, PawnEntry& entry) {
    entry.white_pawns = white_pawns;
    entry.black_pawns = black_pawns;
    entry.passed = {};
    const PawnScore white = score_side(chess::Color::WHITE, white_pawns, black_pawns, entry);
    const PawnScore black = score_side(chess::Color::BLACK, black_pawns, white_pawns, entry);
    entry.midgame = static_cast<std::int16_t>(white.midgame - black.midgame);
    entry.endgame = static_cast<std::int16_t>(white.endgame - black.endgame);
}

}

PawnScore pawn_score(const chess::Board& board) {
    const chess::Bitboard white_pawns = board.pieces(chess::PieceType::PAWN, chess::Color::WHITE);
    const chess::Bitboard black_pawns = board.pieces(chess::PieceType::PAWN, chess::Color::BLACK);
    if ((white_pawns | black_pawns).empty()) {
        return {};
    }

    PawnEntry& entry = pawn_table[pawn_table_index(white_pawns.getBits(), black_pawns.getBits())];
    if (entry.white_pawns != white_pawns || entry.black_pawns != black_pawns) {
        fill_pawn_entry(white_pawns, black_pawns, entry);
    }

    PawnScore score{entry.midgame, entry.endgame};
    const PawnScore pieces = blocked_and_king_race(board, entry);

    score.midgame += pieces.midgame;
    score.endgame += pieces.endgame;
    return score;
}

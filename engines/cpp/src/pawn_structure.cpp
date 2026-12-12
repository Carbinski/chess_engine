#include "pawn_structure.hpp"
#include "eval_weights.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace {

// Files immediately to the left and right (excludes `file` itself).
constexpr chess::Bitboard adjacent_files_mask(chess::File file) {
    chess::Bitboard mask;
    if (file > chess::File::FILE_A) {
        mask |= chess::Bitboard(chess::File(file - 1));
    }
    if (file < chess::File::FILE_H) {
        mask |= chess::Bitboard(chess::File(file + 1));
    }
    return mask;
}

constexpr chess::Bitboard forward_ranks_mask(chess::Color color, chess::Rank rank) {
    const int bit_offset = rank * 8;
    if (color == chess::Color::WHITE) {
        return (~std::uint64_t{0} << 8) << bit_offset;
    }
    return (std::uint64_t{1} << bit_offset) - 1;
}

constexpr chess::Bitboard passed_pawn_mask(chess::Color color, chess::Square sq) {
    const chess::File file = sq.file();
    const chess::Bitboard promotion_files = chess::Bitboard(file) | adjacent_files_mask(file);
    return promotion_files & forward_ranks_mask(color, sq.rank());
}

struct PawnMasks {
    chess::Bitboard passed[2][64]{};

    constexpr PawnMasks() {
        for (chess::Color color : {chess::Color::WHITE, chess::Color::BLACK}) {
            for (int sq = 0; sq < 64; ++sq) {
                passed[color][sq] = passed_pawn_mask(color, chess::Square(sq));
            }
        }
    }
};

constexpr PawnMasks masks;

bool is_passed_pawn(chess::Color us, chess::Square sq, chess::Bitboard enemy_pawns) {
    return (enemy_pawns & masks.passed[us][sq.index()]).empty();
}

int relative_rank(chess::Color us, chess::Square sq) {
    return chess::Rank::rank(sq.rank(), us);
}

int king_distance(chess::Square a, chess::Square b) {
    const int file = std::abs(static_cast<int>(a.file()) - static_cast<int>(b.file()));
    const int rank = std::abs(static_cast<int>(a.rank()) - static_cast<int>(b.rank()));
    return std::max(file, rank);
}

chess::Square promotion_square(chess::Color us, chess::Square sq) {
    const int index = static_cast<int>(sq.file()) + (us == chess::Color::WHITE ? 56 : 0);
    return chess::Square(index);
}

bool pawn_on(chess::Bitboard pawns, int file, int rank) {
    if (file < 0 || file > 7 || rank < 0 || rank > 7) {
        return false;
    }
    return pawns.check((rank << 3) + file);
}

bool supported_passer(chess::Color us, chess::Square sq, chess::Bitboard our_pawns) {
    const int file = sq.file();
    const int behind = static_cast<int>(sq.rank()) + (us == chess::Color::WHITE ? -1 : 1);
    return pawn_on(our_pawns, file - 1, behind) || pawn_on(our_pawns, file + 1, behind);
}

bool connected_passer(chess::Color us, chess::Square sq, chess::Bitboard our_pawns,
                      chess::Bitboard enemy_pawns) {
    const int file = sq.file();
    const int rank = sq.rank();
    for (const int file_delta : {-1, 1}) {
        for (int rank_delta = -1; rank_delta <= 1; ++rank_delta) {
            const int other_file = file + file_delta;
            const int other_rank = rank + rank_delta;
            if (!pawn_on(our_pawns, other_file, other_rank)) {
                continue;
            }
            const chess::Square other((other_rank << 3) + other_file);
            if (is_passed_pawn(us, other, enemy_pawns)) {
                return true;
            }
        }
    }
    return false;
}

struct PawnEntry {
    std::uint64_t white_pawns = 0;
    std::uint64_t black_pawns = 0;
    std::uint64_t passed = 0;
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
        const int rank = relative_rank(us, sq);
        score.midgame += weights::passed_midgame[rank];
        score.endgame += weights::passed_endgame[rank];
        entry.passed |= std::uint64_t{1} << sq.index();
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
    const int step = us == chess::Color::WHITE ? 8 : -8;
    while (passers) {
        const chess::Square sq(passers.pop());
        const int rank = relative_rank(us, sq);
        // A blocked next square keeps half the rank bonus.
        const int block = sq.index() + step;
        if (block >= 0 && block < 64 && occupied.check(block)) {
            const int midgame = weights::passed_midgame[rank];
            const int endgame = weights::passed_endgame[rank];
            score.midgame -= midgame - midgame / 2;
            score.endgame -= endgame - endgame / 2;
        }
        if (rank >= weights::passed_king_min_rank) {
            const chess::Square promo = promotion_square(us, sq);
            const int race = king_distance(enemy_king, promo) - king_distance(our_king, promo);
            score.endgame += race * rank * weights::passed_king_scale;
        }
    }
    return score;
}

PawnScore blocked_and_king_race(const chess::Board& board, const PawnEntry& entry) {
    if (entry.passed == 0) {
        return {};
    }
    const chess::Bitboard occupied = board.occ();
    const chess::Square white_king = board.kingSq(chess::Color::WHITE);
    const chess::Square black_king = board.kingSq(chess::Color::BLACK);
    const PawnScore white = score_passer_pieces(
        chess::Color::WHITE, chess::Bitboard(entry.passed & entry.white_pawns), occupied, white_king, black_king);
    const PawnScore black = score_passer_pieces(
        chess::Color::BLACK, chess::Bitboard(entry.passed & entry.black_pawns), occupied, black_king, white_king);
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

void fill_pawn_entry(std::uint64_t white_pawns, std::uint64_t black_pawns, PawnEntry& entry) {
    entry.white_pawns = white_pawns;
    entry.black_pawns = black_pawns;
    entry.passed = 0;
    const chess::Bitboard white_bb(white_pawns);
    const chess::Bitboard black_bb(black_pawns);
    const PawnScore white = score_side(chess::Color::WHITE, white_bb, black_bb, entry);
    const PawnScore black = score_side(chess::Color::BLACK, black_bb, white_bb, entry);
    entry.midgame = static_cast<std::int16_t>(white.midgame - black.midgame);
    entry.endgame = static_cast<std::int16_t>(white.endgame - black.endgame);
}

}

PawnScore pawn_score(const chess::Board& board) {
    const std::uint64_t white_pawns = board.pieces(chess::PieceType::PAWN, chess::Color::WHITE).getBits();
    const std::uint64_t black_pawns = board.pieces(chess::PieceType::PAWN, chess::Color::BLACK).getBits();
    if ((white_pawns | black_pawns) == 0) {
        return {};
    }

    PawnEntry& entry = pawn_table[pawn_table_index(white_pawns, black_pawns)];
    if (entry.white_pawns != white_pawns || entry.black_pawns != black_pawns) {
        fill_pawn_entry(white_pawns, black_pawns, entry);
    }

    PawnScore score{entry.midgame, entry.endgame};
    const PawnScore pieces = blocked_and_king_race(board, entry);

    score.midgame += pieces.midgame;
    score.endgame += pieces.endgame;
    return score;
}

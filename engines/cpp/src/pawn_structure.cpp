#include "pawn_structure.hpp"
#include "eval_weights.hpp"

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

bool enemy_blocks_pass(chess::Color us, chess::Square sq, chess::Bitboard enemy_pawns) {
    return !(enemy_pawns & masks.passed[us][sq.index()]).empty();
}

int relative_rank(chess::Color us, chess::Square sq) {
    return chess::Rank::rank(sq.rank(), us);
}

struct SideCounts {
    int passed[8] = {};
    int isolated = 0;
    int doubled = 0;
};

SideCounts count_side(const chess::Board& board, chess::Color us) {
    SideCounts counts;
    const chess::Bitboard our_pawns = board.pieces(chess::PieceType::PAWN, us);
    const chess::Bitboard enemy_pawns = board.pieces(chess::PieceType::PAWN, ~us);
    chess::Bitboard remaining = our_pawns;

    while (remaining) {
        const chess::Square sq(remaining.pop());
        const chess::File file = sq.file();
        const chess::Bitboard file_bb(file);
        // A friendly pawn closer to promotion on this file keeps the rear pawn
        // from being passed. An enemy pawn on the same rank, or behind, does not.
        const bool front = (our_pawns & file_bb & forward_ranks_mask(us, sq.rank())).empty();
        if (front && !enemy_blocks_pass(us, sq, enemy_pawns)) {
            ++counts.passed[relative_rank(us, sq)];
        }
        if ((our_pawns & adjacent_files_mask(file)).empty()) {
            ++counts.isolated;
        }
        if ((our_pawns & file_bb).count() > 1) {
            ++counts.doubled;
        }
    }
    return counts;
}

constexpr bool any_passed_weight() {
    for (int rank = 0; rank < 8; ++rank) {
        if (weights::passed_midgame[rank] != 0 || weights::passed_endgame[rank] != 0) {
            return true;
        }
    }
    return false;
}

}  // namespace

PawnFeatures pawn_features(const chess::Board& board) {
    const SideCounts white = count_side(board, chess::Color::WHITE);
    const SideCounts black = count_side(board, chess::Color::BLACK);
    PawnFeatures features;
    for (int rank = 0; rank < 8; ++rank) {
        features.passed[rank] = white.passed[rank] - black.passed[rank];
    }
    features.isolated = white.isolated - black.isolated;
    features.doubled = white.doubled - black.doubled;
    return features;
}

PawnScore pawn_score(const chess::Board& board) {
    constexpr bool use_passed = any_passed_weight();
    constexpr bool use_isolated = weights::isolated_midgame != 0 || weights::isolated_endgame != 0;
    constexpr bool use_doubled = weights::doubled_midgame != 0 || weights::doubled_endgame != 0;
    if constexpr (!use_passed && !use_isolated && !use_doubled) {
        return {};
    } else {
        const PawnFeatures features = pawn_features(board);
        PawnScore score;
        if constexpr (use_passed) {
            for (int rank = 0; rank < 8; ++rank) {
                score.midgame += features.passed[rank] * weights::passed_midgame[rank];
                score.endgame += features.passed[rank] * weights::passed_endgame[rank];
            }
        }
        if constexpr (use_isolated) {
            score.midgame += features.isolated * weights::isolated_midgame;
            score.endgame += features.isolated * weights::isolated_endgame;
        }
        if constexpr (use_doubled) {
            score.midgame += features.doubled * weights::doubled_midgame;
            score.endgame += features.doubled * weights::doubled_endgame;
        }
        return score;
    }
}

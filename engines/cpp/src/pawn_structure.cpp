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

bool is_passed_pawn(chess::Color us, chess::Square sq, chess::Bitboard enemy_pawns) {
    return (enemy_pawns & masks.passed[us][sq.index()]).empty();
}

int relative_rank(chess::Color us, chess::Square sq) {
    return chess::Rank::rank(sq.rank(), us);
}

PawnScore score_side(const chess::Board& board, chess::Color us) {
    PawnScore score;
    const chess::Bitboard our_pawns = board.pieces(chess::PieceType::PAWN, us);
    const chess::Bitboard enemy_pawns = board.pieces(chess::PieceType::PAWN, ~us);

    for (int file = 0; file < 8; ++file) {
        const int count = (our_pawns & chess::Bitboard(chess::File(file))).count();
        if (count > 1) {
            score.midgame += (count - 1) * weights::doubled_midgame;
            score.endgame += (count - 1) * weights::doubled_endgame;
        }
    }

    chess::Bitboard remaining = our_pawns;
    while (remaining) {
        const chess::Square sq(remaining.pop());
        if (is_passed_pawn(us, sq, enemy_pawns)) {
            const int rank = relative_rank(us, sq);
            score.midgame += weights::passed_midgame[rank];
            score.endgame += weights::passed_endgame[rank];
        }
        if ((our_pawns & adjacent_files_mask(sq.file())).empty()) {
            score.midgame += weights::isolated_midgame;
            score.endgame += weights::isolated_endgame;
        }
    }
    return score;
}

}

PawnScore pawn_score(const chess::Board& board) {
    const PawnScore white = score_side(board, chess::Color::WHITE);
    const PawnScore black = score_side(board, chess::Color::BLACK);
    return {white.midgame - black.midgame, white.endgame - black.endgame};
}

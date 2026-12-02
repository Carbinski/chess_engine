#include "pawn_structure.hpp"
#include "eval_weights.hpp"

#include <algorithm>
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

void score_passer(PawnScore& score, const chess::Board& board, chess::Color us, chess::Square sq,
                  chess::Bitboard our_pawns, chess::Bitboard enemy_pawns, chess::Square our_king,
                  chess::Square enemy_king) {
    const int rank = relative_rank(us, sq);
    int midgame = weights::passed_midgame[rank];
    int endgame = weights::passed_endgame[rank];
    if (weights::passed_blocked_half) {
        const int block = sq.index() + (us == chess::Color::WHITE ? 8 : -8);
        if (block >= 0 && block < 64 && board.occ().check(block)) {
            midgame /= 2;
            endgame /= 2;
        }
    }
    if (supported_passer(us, sq, our_pawns)) {
        midgame += weights::passed_supported_midgame;
        endgame += weights::passed_supported_endgame;
    }
    if (connected_passer(us, sq, our_pawns, enemy_pawns)) {
        midgame += weights::passed_connected_midgame;
        endgame += weights::passed_connected_endgame;
    }
    if (weights::passed_king_scale != 0 && rank >= weights::passed_king_min_rank) {
        const chess::Square promo = promotion_square(us, sq);
        const int race = king_distance(enemy_king, promo) - king_distance(our_king, promo);
        endgame += race * rank * weights::passed_king_scale;
    }
    score.midgame += midgame;
    score.endgame += endgame;
}

PawnScore score_side(const chess::Board& board, chess::Color us) {
    PawnScore score;
    const chess::Bitboard our_pawns = board.pieces(chess::PieceType::PAWN, us);
    const chess::Bitboard enemy_pawns = board.pieces(chess::PieceType::PAWN, ~us);
    const chess::Square our_king = board.kingSq(us);
    const chess::Square enemy_king = board.kingSq(~us);

    chess::Bitboard remaining = our_pawns;
    while (remaining) {
        const chess::Square sq(remaining.pop());
        if (is_passed_pawn(us, sq, enemy_pawns)) {
            score_passer(score, board, us, sq, our_pawns, enemy_pawns, our_king, enemy_king);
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

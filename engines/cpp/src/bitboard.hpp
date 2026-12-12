#pragma once

#include "chess.hpp"

#include <optional>

namespace bits {

inline constexpr chess::Bitboard square_bit(chess::Square sq) {
    return chess::Bitboard::fromSquare(sq);
}

inline constexpr bool occupied(chess::Bitboard bb, chess::Square sq) {
    return bb.check(sq.index());
}

inline constexpr chess::Bitboard with_square(chess::Bitboard bb, chess::Square sq) {
    return bb | square_bit(sq);
}

inline constexpr bool on_board(int file, int rank) {
    return file >= 0 && file <= 7 && rank >= 0 && rank <= 7;
}

inline constexpr chess::Square square_at(int file, int rank) {
    return chess::Square(chess::File(file), chess::Rank(rank));
}

inline constexpr bool occupied_at(chess::Bitboard bb, int file, int rank) {
    return on_board(file, rank) && occupied(bb, square_at(file, rank));
}

// Files immediately to the left and right (excludes `file` itself).
inline constexpr chess::Bitboard adjacent_files(chess::File file) {
    chess::Bitboard mask;
    if (file > chess::File::FILE_A) {
        mask |= chess::Bitboard(chess::File(file - 1));
    }
    if (file < chess::File::FILE_H) {
        mask |= chess::Bitboard(chess::File(file + 1));
    }
    return mask;
}

inline constexpr chess::Bitboard ranks_ahead(chess::Color color, chess::Rank rank) {
    chess::Bitboard mask;
    if (color == chess::Color::WHITE) {
        for (int r = static_cast<int>(rank) + 1; r <= 7; ++r) {
            mask |= chess::Bitboard(chess::Rank(r));
        }
    } else {
        for (int r = static_cast<int>(rank) - 1; r >= 0; --r) {
            mask |= chess::Bitboard(chess::Rank(r));
        }
    }
    return mask;
}

inline constexpr chess::Bitboard passed_pawn_span(chess::Color color, chess::Square sq) {
    const chess::Bitboard promotion_files = chess::Bitboard(sq.file()) | adjacent_files(sq.file());
    return promotion_files & ranks_ahead(color, sq.rank());
}

inline constexpr std::optional<chess::Square> offset(chess::Square sq, int file_delta, int rank_delta) {
    const int file = static_cast<int>(sq.file()) + file_delta;
    const int rank = static_cast<int>(sq.rank()) + rank_delta;
    if (!on_board(file, rank)) {
        return std::nullopt;
    }
    return square_at(file, rank);
}

inline constexpr chess::Bitboard connected_neighbors(chess::Square sq) {
    chess::Bitboard mask;
    for (const int file_delta : {-1, 1}) {
        for (int rank_delta = -1; rank_delta <= 1; ++rank_delta) {
            if (const auto other = offset(sq, file_delta, rank_delta)) {
                mask = with_square(mask, *other);
            }
        }
    }
    return mask;
}

inline constexpr int forward_step(chess::Color color) {
    return color == chess::Color::WHITE ? 8 : -8;
}

inline constexpr std::optional<chess::Square> square_ahead(chess::Color color, chess::Square sq) {
    const int next = sq.index() + forward_step(color);
    if (next < 0 || next > 63) {
        return std::nullopt;
    }
    return chess::Square(next);
}

inline constexpr chess::Square promotion_square(chess::Color us, chess::Square sq) {
    return square_at(static_cast<int>(sq.file()), us == chess::Color::WHITE ? 7 : 0);
}

inline constexpr int relative_rank(chess::Color us, chess::Square sq) {
    return chess::Rank::rank(sq.rank(), us);
}

inline constexpr int relative_square(int sq, chess::Color color) {
    return color == chess::Color::WHITE ? sq : sq ^ 56;
}

}

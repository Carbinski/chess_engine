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

// Rank bonus stored at full value. Blocked squares and the king race depend on
// pieces other than pawns, so they are applied after the pawn hash lookup.
struct Passer {
    std::uint8_t square = 0;
    std::uint8_t color = 0;
    std::uint8_t rank = 0;
    std::int16_t rank_midgame = 0;
    std::int16_t rank_endgame = 0;
};

struct PasserList {
    Passer passers[16]{};
    int count = 0;

    void add(chess::Color us, chess::Square sq, int rank, int midgame, int endgame) {
        if (count >= 16) {
            return;
        }
        Passer& passer = passers[count++];
        passer.square = static_cast<std::uint8_t>(sq.index());
        passer.color = static_cast<std::uint8_t>(static_cast<int>(us));
        passer.rank = static_cast<std::uint8_t>(rank);
        passer.rank_midgame = static_cast<std::int16_t>(midgame);
        passer.rank_endgame = static_cast<std::int16_t>(endgame);
    }
};

PawnScore score_side(const chess::Board& board, chess::Color us, PasserList& passers) {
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
            const int midgame = weights::passed_midgame[rank];
            const int endgame = weights::passed_endgame[rank];
            score.midgame += midgame;
            score.endgame += endgame;
            passers.add(us, sq, rank, midgame, endgame);
            if (supported_passer(us, sq, our_pawns)) {
                score.midgame += weights::passed_supported_midgame;
                score.endgame += weights::passed_supported_endgame;
            }
            if (connected_passer(us, sq, our_pawns, enemy_pawns)) {
                score.midgame += weights::passed_connected_midgame;
                score.endgame += weights::passed_connected_endgame;
            }
        }
        if ((our_pawns & adjacent_files_mask(sq.file())).empty()) {
            score.midgame += weights::isolated_midgame;
            score.endgame += weights::isolated_endgame;
        }
    }
    return score;
}

PawnScore dynamic_passer_score(const chess::Board& board, const Passer* passers, int count) {
    PawnScore score;
    for (int i = 0; i < count; ++i) {
        const Passer& passer = passers[i];
        const chess::Color us(passer.color);
        const int sign = us == chess::Color::WHITE ? 1 : -1;
        const chess::Square sq(passer.square);
        if (weights::passed_blocked_half) {
            const int block = sq.index() + (us == chess::Color::WHITE ? 8 : -8);
            if (block >= 0 && block < 64 && board.occ().check(block)) {
                score.midgame += sign * (passer.rank_midgame / 2 - passer.rank_midgame);
                score.endgame += sign * (passer.rank_endgame / 2 - passer.rank_endgame);
            }
        }
        if (weights::passed_king_scale != 0 && passer.rank >= weights::passed_king_min_rank) {
            const chess::Square promo = promotion_square(us, sq);
            const int race = king_distance(board.kingSq(~us), promo) - king_distance(board.kingSq(us), promo);
            score.endgame += sign * race * static_cast<int>(passer.rank) * weights::passed_king_scale;
        }
    }
    return score;
}

std::uint64_t pawn_key(const chess::Board& board) {
    std::uint64_t key = board.pieces(chess::PieceType::PAWN, chess::Color::WHITE).getBits();
    key ^= board.pieces(chess::PieceType::PAWN, chess::Color::BLACK).getBits() * 0x9E3779B97F4A7C15ULL;
    return key == 0 ? 1 : key;
}

struct PawnEntry {
    std::uint64_t key = 0;
    int midgame = 0;
    int endgame = 0;
    std::uint8_t passer_count = 0;
    Passer passers[16]{};
};

constexpr int pawn_table_size = 1 << 14;
PawnEntry pawn_table[pawn_table_size];

}

PawnScore pawn_score(const chess::Board& board) {
    const std::uint64_t key = pawn_key(board);
    PawnEntry& entry = pawn_table[key & (pawn_table_size - 1)];
    if (entry.key != key) {
        PasserList passers;
        const PawnScore white = score_side(board, chess::Color::WHITE, passers);
        const PawnScore black = score_side(board, chess::Color::BLACK, passers);
        entry.key = key;
        entry.midgame = white.midgame - black.midgame;
        entry.endgame = white.endgame - black.endgame;
        entry.passer_count = static_cast<std::uint8_t>(passers.count);
        for (int i = 0; i < passers.count; ++i) {
            entry.passers[i] = passers.passers[i];
        }
    }

    PawnScore score{entry.midgame, entry.endgame};
    const PawnScore dynamic = dynamic_passer_score(board, entry.passers, entry.passer_count);
    score.midgame += dynamic.midgame;
    score.endgame += dynamic.endgame;
    return score;
}

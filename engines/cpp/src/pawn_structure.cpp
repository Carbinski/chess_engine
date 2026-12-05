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

// One passed pawn. The rank bonus is looked up from the tables, so the entry
// does not store it. A position has at most 16 pawns, so the list below holds
// every passer.
struct Passer {
    std::uint8_t square = 0;
    std::uint8_t color = 0;
    std::uint8_t rank = 0;
};

// Pawn-only score, from White's point of view, plus the passers it came from.
// Blocked squares and the king race are not in `midgame` / `endgame`.
struct PawnEntry {
    std::uint64_t key = 0;
    int midgame = 0;
    int endgame = 0;
    std::uint8_t passer_count = 0;
    Passer passers[16]{};
};

// Adds this side's pawn-only score and records each passer on `entry`.
PawnScore score_side(const chess::Board& board, chess::Color us, PawnEntry& entry) {
    PawnScore score;
    const chess::Bitboard our_pawns = board.pieces(chess::PieceType::PAWN, us);
    const chess::Bitboard enemy_pawns = board.pieces(chess::PieceType::PAWN, ~us);

    chess::Bitboard remaining = our_pawns;
    while (remaining) {
        const chess::Square sq(remaining.pop());
        if (!is_passed_pawn(us, sq, enemy_pawns)) {
            continue;
        }
        const int rank = relative_rank(us, sq);
        score.midgame += weights::passed_midgame[rank];
        score.endgame += weights::passed_endgame[rank];
        Passer& passer = entry.passers[entry.passer_count++];
        passer.square = static_cast<std::uint8_t>(sq.index());
        passer.color = static_cast<std::uint8_t>(static_cast<int>(us));
        passer.rank = static_cast<std::uint8_t>(rank);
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

// The cached score has the full rank bonus. A blocked next square keeps half of
// it, and the king race uses the kings, so both are applied on every lookup.
PawnScore blocked_and_king_race(const chess::Board& board, const PawnEntry& entry) {
    PawnScore score;
    const chess::Square white_king = board.kingSq(chess::Color::WHITE);
    const chess::Square black_king = board.kingSq(chess::Color::BLACK);
    for (int i = 0; i < entry.passer_count; ++i) {
        const Passer& passer = entry.passers[i];
        const chess::Color us(passer.color);
        const int sign = us == chess::Color::WHITE ? 1 : -1;
        const chess::Square sq(passer.square);
        if (weights::passed_blocked_half) {
            const int block = sq.index() + (us == chess::Color::WHITE ? 8 : -8);
            if (block >= 0 && block < 64 && board.occ().check(block)) {
                const int midgame = weights::passed_midgame[passer.rank];
                const int endgame = weights::passed_endgame[passer.rank];
                score.midgame -= sign * (midgame - midgame / 2);
                score.endgame -= sign * (endgame - endgame / 2);
            }
        }
        if (weights::passed_king_scale != 0 && passer.rank >= weights::passed_king_min_rank) {
            const chess::Square our_king = us == chess::Color::WHITE ? white_king : black_king;
            const chess::Square enemy_king = us == chess::Color::WHITE ? black_king : white_king;
            const chess::Square promo = promotion_square(us, sq);
            const int race = king_distance(enemy_king, promo) - king_distance(our_king, promo);
            score.endgame += sign * race * static_cast<int>(passer.rank) * weights::passed_king_scale;
        }
    }
    return score;
}

// Empty slots use key 0, so the all-pawns-missing position is stored as 1.
std::uint64_t pawn_key(const chess::Board& board) {
    std::uint64_t key = board.pieces(chess::PieceType::PAWN, chess::Color::WHITE).getBits();
    key ^= board.pieces(chess::PieceType::PAWN, chess::Color::BLACK).getBits() * 0x9E3779B97F4A7C15ULL;
    return key == 0 ? 1 : key;
}

void fill_pawn_entry(const chess::Board& board, std::uint64_t key, PawnEntry& entry) {
    entry = {};
    entry.key = key;
    const PawnScore white = score_side(board, chess::Color::WHITE, entry);
    const PawnScore black = score_side(board, chess::Color::BLACK, entry);
    entry.midgame = white.midgame - black.midgame;
    entry.endgame = white.endgame - black.endgame;
}

constexpr int pawn_table_size = 1 << 14;
PawnEntry pawn_table[pawn_table_size];

}

PawnScore pawn_score(const chess::Board& board) {
    const std::uint64_t key = pawn_key(board);
    PawnEntry& entry = pawn_table[key & (pawn_table_size - 1)];
    if (entry.key != key) {
        fill_pawn_entry(board, key, entry);
    }

    PawnScore score{entry.midgame, entry.endgame};
    const PawnScore pieces = blocked_and_king_race(board, entry);
    score.midgame += pieces.midgame;
    score.endgame += pieces.endgame;
    return score;
}

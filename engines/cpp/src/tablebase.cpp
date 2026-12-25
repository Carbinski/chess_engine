#include "tablebase.hpp"

#include "tbprobe.h"

#include <algorithm>
#include <filesystem>

namespace {

void fill_bitboards(const chess::Board& board,
                    std::uint64_t& white,
                    std::uint64_t& black,
                    std::uint64_t& kings,
                    std::uint64_t& queens,
                    std::uint64_t& rooks,
                    std::uint64_t& bishops,
                    std::uint64_t& knights,
                    std::uint64_t& pawns) {
    white = board.us(chess::Color::WHITE).getBits();
    black = board.us(chess::Color::BLACK).getBits();
    kings = board.pieces(chess::PieceType::KING).getBits();
    queens = board.pieces(chess::PieceType::QUEEN).getBits();
    rooks = board.pieces(chess::PieceType::ROOK).getBits();
    bishops = board.pieces(chess::PieceType::BISHOP).getBits();
    knights = board.pieces(chess::PieceType::KNIGHT).getBits();
    pawns = board.pieces(chess::PieceType::PAWN).getBits();
}

int stm_wdl_score(unsigned wdl, int ply) {
    if (wdl == TB_WIN) {
        return tablebase_win_score - ply;
    }
    if (wdl == TB_LOSS) {
        return -tablebase_win_score + ply;
    }
    return 0;
}

}  // namespace

Tablebase::~Tablebase() {
    free();
}

bool Tablebase::init(const std::string& path) {
    free();
    path_ = path;
    if (path.empty() || path == "<empty>") {
        return false;
    }
    if (!std::filesystem::exists(path)) {
        return false;
    }
    if (!tb_init(path.c_str())) {
        max_pieces_ = 0;
        return false;
    }
    max_pieces_ = TB_LARGEST;
    return max_pieces_ > 0;
}

void Tablebase::free() {
    if (max_pieces_ > 0 || TB_LARGEST > 0) {
        tb_free();
    }
    max_pieces_ = 0;
}

void Tablebase::set_probe_limit(int limit) {
    probe_limit_ = std::clamp(limit, 0, 5);
}

bool Tablebase::can_probe(const chess::Board& board) const {
    if (max_pieces_ <= 0 || probe_limit_ <= 0) {
        return false;
    }
    if (!board.castlingRights().isEmpty()) {
        return false;
    }
    const int pieces = board.occ().count();
    return pieces <= std::min(probe_limit_, max_pieces_);
}

unsigned Tablebase::ep_square(const chess::Board& board) const {
    const chess::Square ep = board.enpassantSq();
    if (ep == chess::Square::NO_SQ) {
        return 0;
    }
    chess::Movelist moves;
    chess::movegen::legalmoves(moves, board);
    for (const chess::Move& move : moves) {
        if (move.typeOf() == chess::Move::ENPASSANT) {
            return static_cast<unsigned>(ep.index());
        }
    }
    return 0;
}

std::optional<int> Tablebase::probe_wdl(const chess::Board& board, int ply) const {
    if (!can_probe(board)) {
        return std::nullopt;
    }

    std::uint64_t white, black, kings, queens, rooks, bishops, knights, pawns;
    fill_bitboards(board, white, black, kings, queens, rooks, bishops, knights, pawns);
    const unsigned result = tb_probe_wdl(
        white, black, kings, queens, rooks, bishops, knights, pawns,
        ep_square(board), board.sideToMove() == chess::Color::WHITE);
    if (result == TB_RESULT_FAILED) {
        return std::nullopt;
    }

    const int stm_score = stm_wdl_score(result, ply);
    return board.sideToMove() == chess::Color::WHITE ? stm_score : -stm_score;
}

std::optional<chess::Move> Tablebase::move_from_pyrrhic(const chess::Board& board, std::uint16_t packed) const {
    const chess::Square from(PYRRHIC_MOVE_FROM(packed));
    const chess::Square to(PYRRHIC_MOVE_TO(packed));

    chess::PieceType promo = chess::PieceType::NONE;
    if (PYRRHIC_MOVE_IS_QPROMO(packed)) {
        promo = chess::PieceType::QUEEN;
    } else if (PYRRHIC_MOVE_IS_RPROMO(packed)) {
        promo = chess::PieceType::ROOK;
    } else if (PYRRHIC_MOVE_IS_BPROMO(packed)) {
        promo = chess::PieceType::BISHOP;
    } else if (PYRRHIC_MOVE_IS_NPROMO(packed)) {
        promo = chess::PieceType::KNIGHT;
    }

    chess::Movelist legal;
    chess::movegen::legalmoves(legal, board);
    for (const chess::Move& move : legal) {
        if (move.from() != from || move.to() != to) {
            continue;
        }
        if (promo != chess::PieceType::NONE) {
            if (move.typeOf() == chess::Move::PROMOTION && move.promotionType() == promo) {
                return move;
            }
            continue;
        }
        if (PYRRHIC_MOVE_IS_ENPASS(packed)) {
            if (move.typeOf() == chess::Move::ENPASSANT) {
                return move;
            }
            continue;
        }
        if (move.typeOf() != chess::Move::PROMOTION) {
            return move;
        }
    }
    return std::nullopt;
}

std::optional<chess::Move> Tablebase::move_from_tb_result(const chess::Board& board, unsigned result) const {
    if (result == TB_RESULT_FAILED || result == TB_RESULT_CHECKMATE || result == TB_RESULT_STALEMATE) {
        return std::nullopt;
    }

    PyrrhicMove packed = 0;
    packed |= static_cast<PyrrhicMove>(TB_GET_TO(result) << PYRRHIC_SHIFT_TO);
    packed |= static_cast<PyrrhicMove>(TB_GET_FROM(result) << PYRRHIC_SHIFT_FROM);
    packed |= static_cast<PyrrhicMove>(TB_GET_PROMOTES(result) << PYRRHIC_SHIFT_FLAGS);
    if (TB_GET_EP(result)) {
        packed |= static_cast<PyrrhicMove>(PYRRHIC_FLAG_ENPASS << PYRRHIC_SHIFT_FLAGS);
    }
    return move_from_pyrrhic(board, packed);
}

std::optional<chess::Move> Tablebase::probe_root(const chess::Board& board) const {
    if (!can_probe(board)) {
        return std::nullopt;
    }

    std::uint64_t white, black, kings, queens, rooks, bishops, knights, pawns;
    fill_bitboards(board, white, black, kings, queens, rooks, bishops, knights, pawns);
    const unsigned ep = ep_square(board);
    const bool turn = board.sideToMove() == chess::Color::WHITE;
    const unsigned rule50 = board.halfMoveClock();

    // tb_probe_root picks the winning move with the smallest DTZ, so the
    // engine makes progress instead of shuffling among equal-ranked wins.
    const unsigned dtz_result = tb_probe_root(
        white, black, kings, queens, rooks, bishops, knights, pawns,
        rule50, ep, turn, nullptr);
    if (const std::optional<chess::Move> move = move_from_tb_result(board, dtz_result)) {
        return move;
    }

    TbRootMoves results{};
    const int probed = tb_probe_root_wdl(
        white, black, kings, queens, rooks, bishops, knights, pawns,
        rule50, ep, turn, true, &results);
    if (probed == 0 || results.size == 0) {
        return std::nullopt;
    }

    unsigned best = 0;
    for (unsigned i = 1; i < results.size; ++i) {
        if (results.moves[i].tbRank > results.moves[best].tbRank) {
            best = i;
        }
    }
    return move_from_pyrrhic(board, results.moves[best].move);
}

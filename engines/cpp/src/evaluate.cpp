#include "evaluate.hpp"
#include "eval_weights.hpp"

#include <algorithm>

namespace {

int interpolate(const TaperedScore& score, int phase) {
    return (score.midgame * phase + score.endgame * (weights::max_phase - phase)) / weights::max_phase;
}

TaperedScore add_piece(chess::PieceType type, chess::Color color, chess::Square sq) {
    const int piece = static_cast<int>(type);
    const int side = static_cast<int>(color);
    const int square = sq.index();
    return {
        weights::piece_square_tables.midgame[side][piece][square],
        weights::piece_square_tables.endgame[side][piece][square],
    };
}

TaperedScore remove_piece(chess::PieceType type, chess::Color color, chess::Square sq) {
    return -add_piece(type, color, sq);
}

TaperedScore relocate_piece(chess::PieceType type, chess::Color color, chess::Square from, chess::Square to) {
    return add_piece(type, color, to) - add_piece(type, color, from);
}

struct MoveDelta {
    TaperedScore score;
    int phase = 0;
};

// The move is still unplayed. sideToMove, the piece on from, and a captured piece on to are read from this board.
MoveDelta move_delta(const chess::Board& board, const chess::Move& move) {
    const chess::Color mover = board.sideToMove();
    const chess::Color opponent = ~mover;
    MoveDelta delta;

    switch (move.typeOf()) {
        case chess::Move::CASTLING: {
            const bool king_side = move.to() > move.from();
            delta.score += relocate_piece(chess::PieceType::KING, mover, move.from(),
                                          chess::Square::castling_king_square(king_side, mover));
            delta.score += relocate_piece(chess::PieceType::ROOK, mover, move.to(),
                                          chess::Square::castling_rook_square(king_side, mover));
            break;
        }
        case chess::Move::PROMOTION: {
            const chess::PieceType type = move.promotionType();
            delta.score += remove_piece(chess::PieceType::PAWN, mover, move.from());
            delta.score += add_piece(type, mover, move.to());
            delta.phase += weights::piece_phases[static_cast<int>(type)];

            // board.isCaptured() re-checks move.typeOf(); We know this isn't ENPASSANT
            const chess::PieceType captured = board.at<chess::PieceType>(move.to());
            if (captured != chess::PieceType::NONE) {
                delta.phase -= weights::piece_phases[static_cast<int>(captured)];
                delta.score += remove_piece(captured, opponent, move.to());
            }
            break;
        }
        case chess::Move::ENPASSANT: {
            delta.score += relocate_piece(chess::PieceType::PAWN, mover, move.from(), move.to());
            delta.score += remove_piece(chess::PieceType::PAWN, opponent, move.to().ep_square());
            break;
        }
        default: {
            delta.score += relocate_piece(board.at<chess::PieceType>(move.from()), mover, move.from(), move.to());

            const chess::PieceType captured = board.at<chess::PieceType>(move.to());
            if (captured != chess::PieceType::NONE) {
                delta.phase -= weights::piece_phases[static_cast<int>(captured)];
                delta.score += remove_piece(captured, opponent, move.to());
            }
            break;
        }
    }

    return delta;
}

}

int Evaluator::clamped_phase() const {
    return std::min(phase_, weights::max_phase);
}

int Evaluator::evaluate(const chess::Board& board) {
    return interpolate(score_ + pawn_table_.score(board), clamped_phase());
}

void Evaluator::set(const chess::Board& board) {
    score_ = {};
    phase_ = 0;

    chess::Bitboard occupied = board.occ();
    while (occupied) {
        const chess::Square sq(occupied.pop());
        const chess::Piece piece = board.at(sq);
        score_ += add_piece(piece.type(), piece.color(), sq);
        phase_ += weights::piece_phases[static_cast<int>(piece.type())];
    }
}

void Evaluator::make_move(const chess::Board& board, const chess::Move& move) {
    const MoveDelta delta = move_delta(board, move);
    score_ += delta.score;
    phase_ += delta.phase;
}

void Evaluator::unmake_move(const chess::Board& board, const chess::Move& move) {
    const MoveDelta delta = move_delta(board, move);
    score_ -= delta.score;
    phase_ -= delta.phase;
}

bool is_insufficient_material(const chess::Board& board) {
    return board.isInsufficientMaterial();
}

bool is_path_draw(const chess::Board& board) {
    return board.isHalfMoveDraw() || board.isRepetition();
}

int mate_or_stalemate(const chess::Board& board) {
    if (board.inCheck()) {
        return board.sideToMove() == chess::Color::WHITE ? -checkmate_score : checkmate_score;
    }
    return 0;
}

int piece_value(chess::PieceType type) {
    return weights::piece_values_naive[static_cast<int>(type)];
}

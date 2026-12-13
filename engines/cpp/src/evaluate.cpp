#include "evaluate.hpp"
#include "eval_weights.hpp"
#include "pawn_structure.hpp"

#include <algorithm>

namespace {

struct EvaluationState {
    int midgame = 0;
    int endgame = 0;
};

EvaluationState evaluation_state;
int phase = 0;

int clamped_phase() {
    return std::min(phase, weights::max_phase);
}

int interpolate(const int midgame, const int endgame, int phase) {
    return (midgame * phase + endgame * (weights::max_phase - phase)) / weights::max_phase;
}

void apply(EvaluationState& total, const EvaluationState& delta) {
    total.midgame += delta.midgame;
    total.endgame += delta.endgame;
}

EvaluationState add_piece(chess::PieceType type, chess::Color color, chess::Square sq) {
    const int piece = static_cast<int>(type);
    const int side = static_cast<int>(color);
    const int square = sq.index();
    return {
        weights::piece_square_tables.midgame[side][piece][square],
        weights::piece_square_tables.endgame[side][piece][square],
    };
}

EvaluationState remove_piece(chess::PieceType type, chess::Color color, chess::Square sq) {
    EvaluationState delta = add_piece(type, color, sq);
    delta.midgame = -delta.midgame;
    delta.endgame = -delta.endgame;
    return delta;
}

EvaluationState relocate_piece(chess::PieceType type, chess::Color color, chess::Square from, chess::Square to) {
    EvaluationState delta = remove_piece(type, color, from);
    apply(delta, add_piece(type, color, to));
    return delta;
}

struct MoveDelta {
    EvaluationState score;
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
            apply(delta.score, relocate_piece(chess::PieceType::KING, mover, move.from(),
                                              chess::Square::castling_king_square(king_side, mover)));
            apply(delta.score, relocate_piece(chess::PieceType::ROOK, mover, move.to(),
                                              chess::Square::castling_rook_square(king_side, mover)));
            break;
        }
        case chess::Move::PROMOTION: {
            const chess::PieceType type = move.promotionType();
            apply(delta.score, remove_piece(chess::PieceType::PAWN, mover, move.from()));
            apply(delta.score, add_piece(type, mover, move.to()));
            delta.phase += weights::piece_phases[static_cast<int>(type)];

            // board.isCaptured() re-checks move.typeOf(); We know this isn't ENPASSANT
            const chess::PieceType captured = board.at<chess::PieceType>(move.to());
            if (captured != chess::PieceType::NONE) {
                delta.phase -= weights::piece_phases[static_cast<int>(captured)];
                apply(delta.score, remove_piece(captured, opponent, move.to()));
            }
            break;
        }
        case chess::Move::ENPASSANT: {
            apply(delta.score, relocate_piece(chess::PieceType::PAWN, mover, move.from(), move.to()));
            apply(delta.score, remove_piece(chess::PieceType::PAWN, opponent, move.to().ep_square()));
            break;
        }
        default: {
            apply(delta.score, relocate_piece(board.at<chess::PieceType>(move.from()), mover, move.from(), move.to()));

            const chess::PieceType captured = board.at<chess::PieceType>(move.to());
            if (captured != chess::PieceType::NONE) {
                delta.phase -= weights::piece_phases[static_cast<int>(captured)];
                apply(delta.score, remove_piece(captured, opponent, move.to()));
            }
            break;
        }
    }

    return delta;
}

}

int evaluate(const chess::Board& board) {
    const PawnScore pawns = pawn_score(board);
    return interpolate(evaluation_state.midgame + pawns.midgame,
                       evaluation_state.endgame + pawns.endgame, clamped_phase());
}

void set_evaluation(const chess::Board& board) {
    evaluation_state = {};
    phase = 0;

    chess::Bitboard occupied = board.occ();
    while (occupied) {
        const chess::Square sq(occupied.pop());
        const chess::Piece piece = board.at(sq);
        apply(evaluation_state, add_piece(piece.type(), piece.color(), sq));
        phase += weights::piece_phases[static_cast<int>(piece.type())];
    }
}

void make_move(const chess::Board& board, const chess::Move& move) {
    const MoveDelta delta = move_delta(board, move);
    apply(evaluation_state, delta.score);
    phase += delta.phase;
}

void unmake_move(const chess::Board& board, const chess::Move& move) {
    const MoveDelta delta = move_delta(board, move);
    evaluation_state.midgame -= delta.score.midgame;
    evaluation_state.endgame -= delta.score.endgame;
    phase -= delta.phase;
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

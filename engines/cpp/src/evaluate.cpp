#include "evaluate.hpp"
#include "bitboard.hpp"
#include "eval_weights.hpp"
#include "pawn_structure.hpp"

#include <algorithm>
#include <vector>
#include <array>

namespace {

struct EvaluationState {
    int midgame = 0;
    int endgame = 0;
    int material_midgame = 0;
    int material_endgame = 0;
};

EvaluationState evaluation_state;
std::array<EvaluationState, max_stack_depth> evaluation_stack{};
int phase = 0;
std::array<int, max_stack_depth> phase_stack{};

int clamped_phase() {
    return std::min(phase, weights::max_phase);
}

int interpolate(const int midgame, const int endgame, int phase) {
    return (midgame * phase + endgame * (weights::max_phase - phase)) / weights::max_phase;
}

int sign(chess::Color color) {
    return color == chess::Color::WHITE ? 1 : -1;
}

void apply(EvaluationState& total, const EvaluationState& delta) {
    total.midgame += delta.midgame;
    total.endgame += delta.endgame;
    total.material_midgame += delta.material_midgame;
    total.material_endgame += delta.material_endgame;
}

int piece_value_midgame(chess::PieceType type) {
    return weights::piece_values_midgame[static_cast<int>(type)];
}

int piece_value_endgame(chess::PieceType type) {
    return weights::piece_values_endgame[static_cast<int>(type)];
}

EvaluationState add_piece(chess::PieceType type, chess::Color color, chess::Square sq) {
    const int piece = static_cast<int>(type);
    const int placed = bits::relative_square(sq.index(), color);
    const int s = sign(color);
    return {
        s * weights::midgame_pst[piece][placed],
        s * weights::endgame_pst[piece][placed],
        s * piece_value_midgame(type),
        s * piece_value_endgame(type),
    };
}

EvaluationState remove_piece(chess::PieceType type, chess::Color color, chess::Square sq) {
    EvaluationState delta = add_piece(type, color, sq);
    delta.midgame = -delta.midgame;
    delta.endgame = -delta.endgame;
    delta.material_midgame = -delta.material_midgame;
    delta.material_endgame = -delta.material_endgame;
    return delta;
}

EvaluationState relocate_piece(chess::PieceType type, chess::Color color, chess::Square from, chess::Square to) {
    EvaluationState delta = remove_piece(type, color, from);
    apply(delta, add_piece(type, color, to));
    return delta;
}

}

int stack_top = 0;

int evaluate(const chess::Board& board) {
    const PawnScore pawns = pawn_score(board);
    return interpolate(evaluation_state.midgame + pawns.midgame + evaluation_state.material_midgame,
                       evaluation_state.endgame + pawns.endgame + evaluation_state.material_endgame, clamped_phase());
}

void set_evaluation(const chess::Board& board) {
    evaluation_state = {};
    stack_top = 0;
    phase = 0;

    chess::Bitboard occupied = board.occ();
    while (occupied) {
        const chess::Square sq(occupied.pop());
        const chess::Piece piece = board.at(sq);
        apply(evaluation_state, add_piece(piece.type(), piece.color(), sq));
        phase += weights::piece_phases[static_cast<int>(piece.type())];
    }
}

// The move is still unplayed. sideToMove, the piece on from, and a captured piece on to are read from this board.
void make_move(const chess::Board& board, const chess::Move& move) {
    const chess::Color mover = board.sideToMove();
    const chess::Color opponent = ~mover;
    EvaluationState delta;
    phase_stack[stack_top] = phase;

    switch (move.typeOf()) {
        case chess::Move::CASTLING: {
            const bool king_side = move.to() > move.from();
            apply(delta, relocate_piece(chess::PieceType::KING, mover, move.from(),
                                        chess::Square::castling_king_square(king_side, mover)));
            apply(delta, relocate_piece(chess::PieceType::ROOK, mover, move.to(),
                                        chess::Square::castling_rook_square(king_side, mover)));
            break;
        }
        case chess::Move::PROMOTION: {
            const chess::PieceType type = move.promotionType();
            apply(delta, remove_piece(chess::PieceType::PAWN, mover, move.from()));
            apply(delta, add_piece(type, mover, move.to()));
            phase += weights::piece_phases[static_cast<int>(type)];
            
            // board.isCaptured() re-checks move.typeOf(); We know this isn't ENPASSANT
            const chess::PieceType captured = board.at<chess::PieceType>(move.to());
            if (captured != chess::PieceType::NONE) {
                phase -= weights::piece_phases[static_cast<int>(captured)];
                apply(delta, remove_piece(board.at<chess::PieceType>(move.to()), opponent, move.to()));
            }
            break;
        }
        case chess::Move::ENPASSANT: {
            apply(delta, relocate_piece(chess::PieceType::PAWN, mover, move.from(), move.to()));
            apply(delta, remove_piece(chess::PieceType::PAWN, opponent, move.to().ep_square()));
            break;
        }
        default: {
            apply(delta, relocate_piece(board.at<chess::PieceType>(move.from()), mover, move.from(), move.to()));
            
            const chess::PieceType captured = board.at<chess::PieceType>(move.to());
            if (captured != chess::PieceType::NONE) {
                phase -= weights::piece_phases[static_cast<int>(captured)];
                apply(delta, remove_piece(board.at<chess::PieceType>(move.to()), opponent, move.to()));
            }
            break;
        }
    }

    evaluation_stack[stack_top++] = evaluation_state;
    apply(evaluation_state, delta);
}

void unmake_move(const chess::Move&) {
    evaluation_state = evaluation_stack[--stack_top];
    phase = phase_stack[stack_top];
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
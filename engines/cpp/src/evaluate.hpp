#pragma once

#include "chess.hpp"
#include "pawn_structure.hpp"
#include "tapered_score.hpp"

// Checkmate, before search counts the plies.
inline constexpr int checkmate_score = 1'000'000;

class Evaluator {
public:
    void set(const chess::Board& board);
    int evaluate(const chess::Board& board);

    // The move is still unplayed. sideToMove, the piece on from, and a captured piece on to are read from this board.
    void make_move(const chess::Board& board, const chess::Move& move);
    // The board has already been restored to the position before the move.
    void unmake_move(const chess::Board& board, const chess::Move& move);

private:
    int clamped_phase() const;

    TaperedScore score_{};
    int phase_ = 0;
    PawnTable pawn_table_;
};

bool is_insufficient_material(const chess::Board& board);
bool is_path_draw(const chess::Board& board);
int mate_or_stalemate(const chess::Board& board);

int piece_value(chess::PieceType type);
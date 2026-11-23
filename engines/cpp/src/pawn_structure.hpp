#pragma once

#include "chess.hpp"

struct PawnScore {
    int midgame = 0;
    int endgame = 0;
};

PawnScore pawn_score(const chess::Board& board);

#pragma once

#include "chess.hpp"

struct PawnScore {
    int midgame = 0;
    int endgame = 0;
};

// White minus black. passed[0] is the back rank and passed[7] the promotion rank.
struct PawnFeatures {
    int passed[8] = {};
    int isolated = 0;
    int doubled = 0;
};

PawnFeatures pawn_features(const chess::Board& board);
PawnScore pawn_score(const chess::Board& board);

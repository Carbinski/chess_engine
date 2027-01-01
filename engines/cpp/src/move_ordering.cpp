#include "move_ordering.hpp"

#include <algorithm>
#include <cstdlib>

namespace {

void sort(chess::Movelist& moves) {
    std::stable_sort(moves.begin(), moves.end(), [](const chess::Move& a, const chess::Move& b) {
        return a.score() > b.score();
    });
}

}

void MoveOrdering::age() {
    int* const history = &history_[0][0][0];
    constexpr int size = 2 * 64 * 64;
    for (int i = 0; i < size; ++i) {
        history[i] /= 2;
    }
}

void MoveOrdering::clear_killers() {
    for (int ply = 0; ply < max_killer_ply; ++ply) {
        killers_[ply][0] = chess::Move::NO_MOVE;
        killers_[ply][1] = chess::Move::NO_MOVE;
    }
}

MoveOrdering::Picker MoveOrdering::pick(chess::Movelist& moves, chess::Move previous_best,
                                        const chess::Board& board, int ply) const {
    return Picker(moves, previous_best, board, *this, ply);
}

MoveOrdering::Picker::Picker(chess::Movelist& moves, chess::Move previous_best, const chess::Board& board,
                             const MoveOrdering& ordering, int ply)
    : moves_(moves), board_(board), ordering_(ordering), ply_(ply) {
    if (previous_best == chess::Move::NO_MOVE) {
        return;
    }
    for (int i = 0; i < moves.size(); ++i) {
        if (moves[i] == previous_best) {
            previous_best_ = moves[i];
            yield_previous_best_ = true;
            return;
        }
    }
}

void MoveOrdering::Picker::score_loud() {
    const bool has_best = previous_best_ != chess::Move::NO_MOVE;
    for (int i = 0; i < moves_.size(); ++i) {
        chess::Move move = moves_[i];
        if (has_best && move == previous_best_) {
            continue;
        }
        if (is_quiet(board_, move)) {
            continue;
        }
        move.setScore(static_cast<std::int16_t>(loud_score(board_, move)));
        loud_.add(move);
    }
}

bool MoveOrdering::Picker::usable_killer(chess::Move killer) const {
    if (killer == chess::Move::NO_MOVE) {
        return false;
    }
    if (previous_best_ != chess::Move::NO_MOVE && killer == previous_best_) {
        return false;
    }
    if (!is_quiet(board_, killer)) {
        return false;
    }
    for (int i = 0; i < moves_.size(); ++i) {
        if (moves_[i] == killer) {
            return true;
        }
    }
    return false;
}

void MoveOrdering::Picker::score_quiet() {
    const int side = side_index(board_.sideToMove());
    const bool has_best = previous_best_ != chess::Move::NO_MOVE;
    chess::Move killer0 = chess::Move::NO_MOVE;
    chess::Move killer1 = chess::Move::NO_MOVE;
    if (ply_ >= 0 && ply_ < max_killer_ply) {
        killer0 = ordering_.killers_[ply_][0];
        killer1 = ordering_.killers_[ply_][1];
    }
    for (int i = 0; i < moves_.size(); ++i) {
        chess::Move move = moves_[i];
        if (has_best && move == previous_best_) {
            continue;
        }
        if (!is_quiet(board_, move)) {
            continue;
        }
        if (move == killer0 || move == killer1) {
            continue;
        }
        move.setScore(static_cast<std::int16_t>(ordering_.history_[side][move.from().index()][move.to().index()]));
        quiet_.add(move);
    }
}

std::optional<chess::Move> MoveOrdering::Picker::next() {
    std::optional<chess::Move> move;
    if (yield_previous_best_) {
        yield_previous_best_ = false;
        move = previous_best_;
    } else {
        if (!is_loud_sorted_) {
            score_loud();
            sort(loud_);
            is_loud_sorted_ = true;
        }
        if (loud_index_ < loud_.size()) {
            move = loud_[loud_index_++];
        } else {
            while (!move && killer_index_ < 2) {
                chess::Move killer = chess::Move::NO_MOVE;
                if (ply_ >= 0 && ply_ < max_killer_ply) {
                    killer = ordering_.killers_[ply_][killer_index_];
                }
                const int slot = killer_index_++;
                if (!usable_killer(killer)) {
                    continue;
                }
                if (slot == 1 && killer == ordering_.killers_[ply_][0]) {
                    continue;
                }
                move = killer;
            }
            if (!move) {
                if (!is_quiet_sorted_) {
                    score_quiet();
                    sort(quiet_);
                    is_quiet_sorted_ = true;
                }
                if (quiet_index_ < quiet_.size()) {
                    move = quiet_[quiet_index_++];
                }
            }
        }
    }

    if (move) {
        tried_.add(*move);
    }
    return move;
}

int MoveOrdering::loud_score(const chess::Board& board, chess::Move move) {
    chess::PieceType victim = board.at(move.to()).type();
    if (move.typeOf() == chess::Move::ENPASSANT) {
        victim = chess::PieceType::PAWN;
    }

    const bool promotion = move.typeOf() == chess::Move::PROMOTION;
    const chess::PieceType attacker = board.at(move.from()).type();
    const int promoted = promotion ? piece_value(move.promotionType()) - 1 : 0;
    return 10 * (piece_value(victim) + promoted) - piece_value(attacker);
}

void MoveOrdering::update(chess::Color side, chess::Move move, int bonus) {
    bonus = std::clamp(bonus, -history_max, history_max);
    int& entry = history_[side_index(side)][move.from().index()][move.to().index()];
    entry += bonus - entry * std::abs(bonus) / history_max;
    entry = std::clamp(entry, -history_max, history_max);
}

void MoveOrdering::store_killer(int ply, chess::Move cutoff) {
    if (ply < 0 || ply >= max_killer_ply) {
        return;
    }
    if (killers_[ply][0] == cutoff) {
        return;
    }
    killers_[ply][1] = killers_[ply][0];
    killers_[ply][0] = cutoff;
}

bool MoveOrdering::is_killer(int ply, chess::Move move) const {
    if (ply < 0 || ply >= max_killer_ply || move == chess::Move::NO_MOVE) {
        return false;
    }
    return killers_[ply][0] == move || killers_[ply][1] == move;
}

void MoveOrdering::record_cutoff(const chess::Board& board, const Picker& picker, int depth, int ply) {
    const int cutoff_index = picker.tried_.size() - 1;
    const chess::Move cutoff = picker.tried_[cutoff_index];
    if (!is_quiet(board, cutoff)) {
        return;
    }

    store_killer(ply, cutoff);

    const int bonus = depth * depth;
    update(board.sideToMove(), cutoff, bonus);
    for (int i = 0; i < cutoff_index; ++i) {
        if (is_quiet(board, picker.tried_[i])) {
            update(board.sideToMove(), picker.tried_[i], -bonus);
        }
    }
}

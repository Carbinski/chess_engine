#pragma once

#include "evaluate.hpp"
#include "tablebase.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>

inline constexpr int minimum_checkmate_score = checkmate_score - 100'000;
inline constexpr int time_overhead_ms = 20;
inline constexpr int max_search_depth = 128;
inline constexpr int minimum_tablebase_score = tablebase_win_score / 2;

inline bool is_mate_score(int eval) {
    return eval > minimum_checkmate_score || eval < -minimum_checkmate_score;
}

inline bool is_tablebase_score(int eval) {
    return eval >= minimum_tablebase_score || eval <= -minimum_tablebase_score;
}

inline int with_mate_distance(int eval) {
    if (eval > minimum_checkmate_score) {
        return eval - 1;
    }
    if (eval < -minimum_checkmate_score) {
        return eval + 1;
    }
    return eval;
}

inline bool mate_in_one(bool white_to_move, int eval) {
    return white_to_move ? eval >= checkmate_score - 1 : eval <= -(checkmate_score - 1);
}

inline int worst_eval(bool white_to_move) {
    return white_to_move ? -checkmate_score : checkmate_score;
}

inline bool eval_is_better(bool white_to_move, int eval, int best_eval) {
    if (white_to_move) {
        return eval > best_eval;
    }
    return eval < best_eval;
}

struct TimeBudget {
    int soft_ms = 0;
    int hard_ms = 0;
};

inline TimeBudget time_budget(
    std::optional<int> time_remaining_ms,
    std::optional<int> time_increment_ms,
    std::optional<int> movetime_ms,
    int overhead_ms = time_overhead_ms) {
    if (movetime_ms) {
        const int usable = std::max(0, *movetime_ms - overhead_ms);
        return TimeBudget{usable, usable};
    }

    const int remaining_ms = time_remaining_ms.value_or(0);
    const int increment_ms = time_increment_ms.value_or(0) - overhead_ms;
    int soft_ms = (remaining_ms / 20) + ((increment_ms * 3) / 4);
    const int hard_ms = std::min(remaining_ms / 2, soft_ms * 3) + overhead_ms;
    if (hard_ms < soft_ms) {
        soft_ms = hard_ms;
    }
    return TimeBudget{soft_ms, hard_ms};
}

inline bool should_start_next_depth(
    int depth,
    std::int64_t elapsed_ms,
    std::int64_t iteration_ms,
    int soft_ms,
    int hard_ms,
    bool movetime) {
    if (depth <= 1) {
        return true;
    }
    if (soft_ms < hard_ms) {
        return elapsed_ms * 2 < soft_ms;
    }
    if (movetime) {
        return elapsed_ms + iteration_ms <= hard_ms;
    }
    return elapsed_ms < soft_ms;
}

struct Ply {
    bool white_to_move = false;
    int alpha = 0;
    int beta = 0;
    int best_eval = 0;
    chess::Move best_move = chess::Move::NO_MOVE;

    enum class Result {
        Continue,
        Cutoff,
        Mate
    };

    static Ply start(bool white_to_move, int alpha, int beta, chess::Move best = chess::Move::NO_MOVE) {
        return Ply{white_to_move, alpha, beta, worst_eval(white_to_move), best};
    }

    void apply_eval(int eval, chess::Move move) {
        if (eval_is_better(white_to_move, eval, best_eval)) {
            best_eval = eval;
            best_move = move;
            int& bound = white_to_move ? alpha : beta;
            if (eval_is_better(white_to_move, eval, bound)) {
                bound = eval;
            }
        }
    }

    Result result() const {
        if (beta <= alpha) {
            return Result::Cutoff;
        }
        if (mate_in_one(white_to_move, best_eval)) {
            return Result::Mate;
        }
        return Result::Continue;
    }
};

class PlayedMove {
public:
    PlayedMove(Evaluator& evaluator, chess::Board& board, chess::Move move)
        : evaluator_(evaluator), board_(board), move_(move) {
        evaluator_.make_move(board_, move_);
        board_.makeMove(move_);
    }

    ~PlayedMove() {
        board_.unmakeMove(move_);
        evaluator_.unmake_move(board_, move_);
    }

    PlayedMove(const PlayedMove&) = delete;
    PlayedMove& operator=(const PlayedMove&) = delete;

private:
    Evaluator& evaluator_;
    chess::Board& board_;
    chess::Move move_;
};

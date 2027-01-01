#pragma once

#include "chess.hpp"
#include "evaluate.hpp"
#include "move_ordering.hpp"
#include "opening_book.hpp"
#include "search_util.hpp"
#include "tablebase.hpp"
#include "transposition.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

struct SearchCounters {
    std::uint64_t nodes = 0;
    std::uint64_t tt_probes = 0;
    std::uint64_t tt_hits = 0;
    std::uint64_t tt_cutoffs = 0;
    std::uint64_t null_cutoffs = 0;
    std::uint64_t first_cutoffs = 0;
    std::uint64_t lmr_searches = 0;
    std::uint64_t lmr_researches = 0;
};

class Search {
public:
    virtual ~Search() = default;

    virtual chess::Move select_move(const chess::Board& board, std::optional<int> time_remaining_ms, std::optional<int> time_increment_ms, std::optional<int> movetime_ms = std::nullopt) = 0;
    virtual void new_game() = 0;
    virtual std::string_view name() const = 0;
};

class Nike : public Search {
public:
    Nike();

    chess::Move select_move(
        const chess::Board& board,
        std::optional<int> time_remaining_ms,
        std::optional<int> time_increment_ms,
        std::optional<int> movetime_ms = std::nullopt) override;
    void new_game() override;
    std::string_view name() const override;
    void set_option(std::string_view name, std::string_view value);
    void print_options() const;

private:
    struct TtHit {
        chess::Move hash_move = chess::Move::NO_MOVE;
        std::optional<int> cutoff;
    };

    int search(
        chess::Board& board,
        int depth,
        int alpha,
        int beta,
        int ply,
        bool is_principal_variation,
        bool allow_null);
    Ply search_root(
        chess::Board& position,
        chess::Movelist& moves,
        chess::Move previous_best,
        int depth,
        int alpha,
        int beta);
    int search_child(
        chess::Board& board,
        chess::Move move,
        int depth,
        int alpha,
        int beta,
        int ply,
        int move_index,
        bool parent_is_pv,
        bool parent_in_check,
        bool allow_reductions);
    std::optional<int> null_cutoff(
        chess::Board& board,
        int depth,
        int alpha,
        int beta,
        int ply);
    int quiescence(chess::Board& board, int alpha, int beta, int ply);
    bool check_time_expired();
    TtHit probe_tt(std::uint64_t hash, int depth, int& alpha, int& beta);
    void store_tt(
        std::uint64_t hash,
        int depth,
        int score,
        int alpha,
        int beta,
        chess::Move best);
    chess::Move finish_root(
        const chess::Board& board,
        int depth_completed,
        bool full_budget,
        std::optional<int> committed_eval,
        chess::Move move);
    void load_book();
    void load_tablebase();

    std::chrono::steady_clock::time_point start_{};
    int budget_ms_ = 0;
    int soft_budget_ms_ = 0;
    int time_overhead_ = time_overhead_ms;
    bool full_budget_ = false;
    int aspiration_margin_ = 25;
    SearchCounters counters_;
    Transposition transposition_table_;
    MoveOrdering move_ordering_;
    Evaluator evaluator_;
    OpeningBook book_;
    Tablebase tablebase_;
    bool own_book_ = true;
    std::string book_file_ = "books/Performance.bin";
    std::string syzygy_path_ = "tablebases/syzygy";
};

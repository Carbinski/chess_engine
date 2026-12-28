#include "search.hpp"
#include "evaluate.hpp"
#include "logging.hpp"
#include "move_ordering.hpp"
#include "search_util.hpp"

#include <algorithm>
#include <cctype>
#include <exception>
#include <iostream>
#include <optional>
#include <string>

using namespace chess;

namespace {

void log_completed_search(std::string_view engine_name,
                          const Board& board,
                          int depth_completed,
                          const SearchCounters& counters,
                          int budget_ms,
                          bool full_budget,
                          std::optional<int> committed_eval,
                          const Move& move,
                          std::chrono::steady_clock::time_point search_start) {
    logging::SearchStats stats;
    stats.engine = std::string(engine_name);
    stats.side = board.sideToMove() == Color::WHITE ? "w" : "b";
    stats.depth = depth_completed;
    stats.nodes = counters.nodes;
    stats.tt_probes = counters.tt_probes;
    stats.tt_hits = counters.tt_hits;
    stats.tt_cutoffs = counters.tt_cutoffs;
    stats.null_cutoffs = counters.null_cutoffs;
    stats.first_cutoffs = counters.first_cutoffs;
    stats.budget_ms = budget_ms;
    stats.full_budget = full_budget;
    stats.score = committed_eval;
    stats.elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - search_start)
                        .count();
    if (move != Move::NO_MOVE) {
        stats.move = uci::moveToUci(move);
    }
    if (logging::should_include_fen()) {
        stats.fen = board.getFen();
    }
    logging::log_search(std::move(stats));
}

bool parse_bool(std::string_view value, bool fallback) {
    std::string lowered(value);
    std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (lowered == "true" || lowered == "1" || lowered == "on") {
        return true;
    }
    if (lowered == "false" || lowered == "0" || lowered == "off") {
        return false;
    }
    return fallback;
}

}  // namespace

Minerva::Minerva() {
    load_book();
    load_tablebase();
}

void Minerva::load_book() {
    book_.clear();
    if (own_book_) {
        book_.load(book_file_);
    }
}

void Minerva::load_tablebase() {
    tablebase_.init(syzygy_path_);
}

chess::Move Minerva::select_move(const chess::Board& board, std::optional<int> time_remaining_ms, std::optional<int> time_increment_ms, std::optional<int> movetime_ms) {
    start_ = std::chrono::steady_clock::now();
    if (movetime_ms) {
        const int usable = std::max(0, *movetime_ms - time_overhead_);
        soft_budget_ms_ = usable;
        budget_ms_ = usable;
    } else {
        time_increment_ms = time_increment_ms.value_or(0) - time_overhead_;
        soft_budget_ms_ = (time_remaining_ms.value_or(0) / 20) + ((time_increment_ms.value_or(0) * 3) / 4);
        budget_ms_ = std::min(time_remaining_ms.value_or(0) / 2, soft_budget_ms_ * 3) + time_overhead_;
        if (budget_ms_ < soft_budget_ms_) {
            soft_budget_ms_ = budget_ms_;
        }
    }
    out_of_time_ = false;
    counters_ = {};
    counters_.nodes = 1;  // root; search() and quiescence() count every position below it
    move_ordering_.age();

    Board position = board;
    evaluator_.set(position);

    Movelist moves;
    movegen::legalmoves(moves, position);
    if (moves.empty()) {
        log_completed_search(name(), board, 0, counters_, budget_ms_, out_of_time_, std::nullopt,
                             Move::NO_MOVE, start_);
        return Move::NO_MOVE;
    }

    if (own_book_) {
        if (const std::optional<Move> book_move = book_.probe(position)) {
            log_completed_search(name(), board, 0, counters_, budget_ms_, false, std::nullopt,
                                 *book_move, start_);
            return *book_move;
        }
    }

    if (const std::optional<Move> tb_move = tablebase_.probe_root(position)) {
        const std::optional<int> tb_score = tablebase_.probe_wdl(position, 0);
        log_completed_search(name(), board, 0, counters_, budget_ms_, false, tb_score,
                             *tb_move, start_);
        return *tb_move;
    }

    if (moves.size() == 1) {
        log_completed_search(name(), board, 0, counters_, budget_ms_, false, std::nullopt,
                             moves[0], start_);
        return moves[0];
    }

    Move best_move = moves[0];
    std::optional<int> committed_eval;
    int depth_completed = 0;
    std::int64_t previous_elapsed_ms = 0;
    const bool white_to_move = position.sideToMove() == Color::WHITE;
    for (int depth = 1; ; ++depth) {
        MoveOrdering::Picker picker = move_ordering_.pick(moves, best_move, position);
        Ply ply = Ply::start(white_to_move, -checkmate_score, checkmate_score, best_move);

        for (int move_index = 0;; ++move_index) {
            const std::optional<Move> picked = picker.next();
            if (!picked) {
                break;
            }
            const Move move = *picked;
            if (check_time_expired()) {
                break;
            }

            evaluator_.make_move(position, move);
            position.makeMove(move);
            const int eval = with_mate_distance(
                search(position, depth - 1, ply.alpha, ply.beta, 1, move_index == 0, true));
            position.unmakeMove(move);
            evaluator_.unmake_move(position, move);
            if (out_of_time_) {
                break;
            }
            ply.apply_eval(eval, move);
            const Ply::Result result = ply.result();
            if (result == Ply::Result::Cutoff) {
                if (move_index == 0) {
                    ++counters_.first_cutoffs;
                }
                move_ordering_.record_cutoff(position, picker, depth);
                break;
            }
            if (result == Ply::Result::Mate) {
                break;
            }
        }

        if (out_of_time_) {
            break;
        }
        best_move = ply.best_move;
        committed_eval = ply.best_eval;
        depth_completed = depth;

        if (is_mate_score(ply.best_eval)) {
            break;
        }

        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start_).count();
        const auto iteration_ms = elapsed - previous_elapsed_ms;
        previous_elapsed_ms = elapsed;
        if (elapsed >= budget_ms_) {
            out_of_time_ = true;
            break;
        }
        if (depth > 1) {
            if (soft_budget_ms_ < budget_ms_) {
                if (elapsed * 2 >= soft_budget_ms_) {
                    break;
                }
            } else if (movetime_ms) {
                if (elapsed + iteration_ms > budget_ms_) {
                    break;
                }
            } else if (elapsed >= soft_budget_ms_) {
                break;
            }
        }
    }

    const bool full_budget = out_of_time_;
    log_completed_search(name(), board, depth_completed, counters_, budget_ms_, full_budget, committed_eval,
                         best_move, start_);
    return best_move;
}

std::optional<int> Minerva::probe_tablebase(const chess::Board& board, int ply) {
    return tablebase_.probe_wdl(board, ply);
}

int Minerva::search(chess::Board& board, int depth, int alpha, int beta, int ply_from_root,
                   bool is_principal_variation, bool allow_null) {
    if (depth <= 0) {
        return quiescence(board, alpha, beta, ply_from_root);
    }

    ++counters_.nodes;
    if (check_time_expired()) return 0;
    if (is_insufficient_material(board)) return 0;

    const bool path_draw = is_path_draw(board);
    const bool tablebase_position = tablebase_.can_probe(board);
    if ((path_draw || tablebase_position) && !movegen::anylegalmoves(board)) {
        return mate_or_stalemate(board);
    }
    if (path_draw) return 0;

    const std::uint64_t hash = board.hash();
    if (tablebase_position) {
        if (const std::optional<int> tb_score = probe_tablebase(board, ply_from_root)) {
            store_tt(hash, depth, *tb_score, alpha, beta, Move::NO_MOVE);
            return *tb_score;
        }
    }

    const TtHit hit = probe_tt(hash, depth, alpha, beta);
    if (hit.cutoff) return *hit.cutoff;

    Movelist moves;
    movegen::legalmoves(moves, board);
    if (moves.empty()) return mate_or_stalemate(board);

    if (allow_null && !is_principal_variation) {
        if (const std::optional<int> cutoff = null_cutoff(board, depth, alpha, beta, ply_from_root)) {
            ++counters_.null_cutoffs;
            store_tt(hash, depth, *cutoff, alpha, beta, hit.hash_move);
            return *cutoff;
        }
        if (out_of_time_) return 0;
    }

    Ply ply = Ply::start(board.sideToMove() == Color::WHITE, alpha, beta);
    MoveOrdering::Picker picker = move_ordering_.pick(moves, hit.hash_move, board);
    for (int move_index = 0;; ++move_index) {
        const std::optional<Move> picked = picker.next();
        if (!picked) {
            break;
        }
        const Move move = *picked;
        evaluator_.make_move(board, move);
        board.makeMove(move);
        const int eval = with_mate_distance(
            search(board, depth - 1, ply.alpha, ply.beta, ply_from_root + 1,
                   is_principal_variation && move_index == 0, true));
        board.unmakeMove(move);
        evaluator_.unmake_move(board, move);
        if (out_of_time_) {
            return 0;
        }
        ply.apply_eval(eval, move);
        const Ply::Result result = ply.result();
        if (result == Ply::Result::Cutoff) {
            if (move_index == 0) {
                ++counters_.first_cutoffs;
            }
            move_ordering_.record_cutoff(board, picker, depth);
            break;
        }
        if (result == Ply::Result::Mate) {
            break;
        }
    }

    store_tt(hash, depth, ply.best_eval, alpha, beta, ply.best_move);
    return ply.best_eval;
}

std::optional<int> Minerva::null_cutoff(chess::Board& board, int depth, int alpha, int beta, int ply_from_root) {
    // Depth under 3 leaves no reduced search, a pass in check is illegal, and pawn endings can be zugzwang.
    if (depth < 3 || board.inCheck() || !board.hasNonPawnMaterial(board.sideToMove())) {
        return std::nullopt;
    }
    const bool white = board.sideToMove() == Color::WHITE;
    const int bound = white ? beta : alpha;
    if (is_mate_score(bound)) {
        return std::nullopt;
    }

    const int reduction = depth > 6 ? 3 : 2;
    const int null_alpha = white ? beta - 1 : alpha;
    const int null_beta = white ? beta : alpha + 1;
    board.makeNullMove();
    const int score = search(board, depth - 1 - reduction, null_alpha, null_beta, ply_from_root + 1, false, false);
    board.unmakeNullMove();
    if (out_of_time_) {
        return std::nullopt;
    }
    if (white ? score >= beta : score <= alpha) {
        return bound;
    }
    return std::nullopt;
}

int Minerva::quiescence(Board& board, int alpha, int beta, int ply_from_root) {
    ++counters_.nodes;
    if (check_time_expired()) return 0;
    if (is_insufficient_material(board)) return 0;

    const bool white_to_move = board.sideToMove() == Color::WHITE;
    const bool in_check = board.inCheck();
    const bool path_draw = is_path_draw(board);
    const bool tablebase_position = tablebase_.can_probe(board);
    if (in_check && (path_draw || tablebase_position) && !movegen::anylegalmoves(board)) {
        return mate_or_stalemate(board);
    }
    if (path_draw) return 0;

    if (const std::optional<int> tb_score = probe_tablebase(board, ply_from_root)) {
        return *tb_score;
    }

    Movelist moves;
    Ply ply = Ply::start(white_to_move, alpha, beta);
    if (in_check) {
        movegen::legalmoves(moves, board);
        if (moves.empty()) return mate_or_stalemate(board);
    } else {
        ply.apply_eval(evaluator_.evaluate(board), Move::NO_MOVE);
        if (ply.result() == Ply::Result::Cutoff) {
            return ply.best_eval;
        }
        movegen::legalmoves<movegen::MoveGenType::CAPTURE>(moves, board);
    }

    MoveOrdering::Picker picker = move_ordering_.pick(moves, Move::NO_MOVE, board);
    while (const std::optional<Move> picked = picker.next()) {
        const Move move = *picked;
        evaluator_.make_move(board, move);
        board.makeMove(move);
        const int eval = with_mate_distance(quiescence(board, ply.alpha, ply.beta, ply_from_root + 1));
        board.unmakeMove(move);
        evaluator_.unmake_move(board, move);
        if (out_of_time_) {
            return 0;
        }

        ply.apply_eval(eval, move);
        const Ply::Result result = ply.result();
        if (result == Ply::Result::Cutoff || result == Ply::Result::Mate) {
            break;
        }
    }
    return ply.best_eval;
}

bool Minerva::check_time_expired() {
    if (out_of_time_) return true;
    if (counters_.nodes % 2048 != 0) return false;

    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start_).count();
    if (elapsed >= budget_ms_) {
        out_of_time_ = true;
    }
    return out_of_time_;
}

Minerva::TtHit Minerva::probe_tt(std::uint64_t hash, int depth, int& alpha, int& beta) {
    TtHit hit;
    ++counters_.tt_probes;
    if (const std::optional<Entry> entry = transposition_table_.get_position(hash)) {
        ++counters_.tt_hits;
        hit.hash_move = entry->best;
        if (entry->depth >= depth) {
            if (entry->flag == Bound::Exact) {
                ++counters_.tt_cutoffs;
                hit.cutoff = entry->score;
                return hit;
            }
            if (entry->flag == Bound::Lower) alpha = std::max(entry->score, alpha);
            else if (entry->flag == Bound::Upper) beta = std::min(entry->score, beta);
            if (alpha >= beta) {
                ++counters_.tt_cutoffs;
                hit.cutoff = entry->score;
                return hit;
            }
        }
    }
    return hit;
}

void Minerva::store_tt(std::uint64_t hash, int depth, int score, int alpha, int beta, chess::Move best) {
    transposition_table_.store_position(Entry{hash, depth, score, bound_of(score, alpha, beta), best});
}

void Minerva::new_game() {
    move_ordering_.clear();
}

std::string_view Minerva::name() const {
    return "Minerva";
}

void Minerva::set_option(std::string_view name, std::string_view value) {
    if (name == "OwnBook") {
        own_book_ = parse_bool(value, own_book_);
        load_book();
        return;
    }
    if (name == "BookFile") {
        book_file_ = std::string(value);
        load_book();
        return;
    }
    if (name == "SyzygyPath") {
        syzygy_path_ = std::string(value);
        load_tablebase();
        return;
    }
    if (name == "SyzygyProbeLimit") {
        try {
            tablebase_.set_probe_limit(std::stoi(std::string(value)));
        } catch (const std::exception&) {
        }
    }
}

void Minerva::print_options() const {
    std::cout << "option name OwnBook type check default " << (own_book_ ? "true" : "false") << '\n';
    std::cout << "option name BookFile type string default " << book_file_ << '\n';
    std::cout << "option name SyzygyPath type string default " << syzygy_path_ << '\n';
    std::cout << "option name SyzygyProbeLimit type spin default " << tablebase_.probe_limit()
              << " min 0 max 5\n";
}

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

namespace {

void apply_counters(logging::SearchStats& stats, const SearchCounters& counters) {
    stats.nodes = counters.nodes;
    stats.tt_probes = counters.tt_probes;
    stats.tt_hits = counters.tt_hits;
    stats.tt_cutoffs = counters.tt_cutoffs;
    stats.null_cutoffs = counters.null_cutoffs;
    stats.first_cutoffs = counters.first_cutoffs;
    stats.lmr_searches = counters.lmr_searches;
    stats.lmr_researches = counters.lmr_researches;
}

void log_completed_search(std::string_view engine_name,
                          const chess::Board& board,
                          int depth_completed,
                          const SearchCounters& counters,
                          int budget_ms,
                          bool full_budget,
                          std::optional<int> committed_eval,
                          const chess::Move& move,
                          std::chrono::steady_clock::time_point search_start) {
    logging::SearchStats stats;
    stats.engine = std::string(engine_name);
    stats.side = board.sideToMove() == chess::Color::WHITE ? "w" : "b";
    stats.depth = depth_completed;
    apply_counters(stats, counters);
    stats.budget_ms = budget_ms;
    stats.full_budget = full_budget;
    stats.score = committed_eval;
    stats.elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - search_start)
                        .count();
    if (move != chess::Move::NO_MOVE) {
        stats.move = chess::uci::moveToUci(move);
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

// Last ply that still has a killer row. A check at this ply is not extended.
constexpr int max_check_extension_ply = 127;

}  // namespace

Nike::Nike() {
    load_book();
    load_tablebase();
}

void Nike::load_book() {
    book_.clear();
    if (own_book_) {
        book_.load(book_file_);
    }
}

void Nike::load_tablebase() {
    tablebase_.init(syzygy_path_);
}

chess::Move Nike::select_move(
    const chess::Board& board,
    std::optional<int> time_remaining_ms,
    std::optional<int> time_increment_ms,
    std::optional<int> movetime_ms) {
    start_ = std::chrono::steady_clock::now();
    const TimeBudget budget = time_budget(
        time_remaining_ms, time_increment_ms, movetime_ms, time_overhead_);
    soft_budget_ms_ = budget.soft_ms;
    budget_ms_ = budget.hard_ms;
    full_budget_ = false;
    counters_ = {};
    counters_.nodes = 1;  // root; search() and quiescence() count every position below it
    move_ordering_.age();
    move_ordering_.clear_killers();

    chess::Board position = board;
    evaluator_.set(position);

    chess::Movelist moves;
    chess::movegen::legalmoves(moves, position);
    if (moves.empty()) {
        return finish_root(board, 0, full_budget_, std::nullopt, chess::Move::NO_MOVE);
    }

    if (own_book_) {
        if (const std::optional<chess::Move> book_move = book_.probe(position)) {
            return finish_root(board, 0, false, std::nullopt, *book_move);
        }
    }

    if (const std::optional<chess::Move> tb_move = tablebase_.probe_root(position)) {
        const std::optional<int> tb_score = tablebase_.probe_wdl(position, 0);
        return finish_root(board, 0, false, tb_score, *tb_move);
    }

    if (moves.size() == 1) {
        return finish_root(board, 0, false, std::nullopt, moves[0]);
    }

    chess::Move best_move = moves[0];
    std::optional<int> committed_eval;
    int depth_completed = 0;
    std::int64_t previous_elapsed_ms = 0;
    for (int depth = 1; depth <= max_search_depth; ++depth) {
        int delta = aspiration_margin_;
        int alpha = -checkmate_score;
        int beta = checkmate_score;
        const bool decisive = committed_eval.has_value() &&
            (is_mate_score(*committed_eval) || is_tablebase_score(*committed_eval));
        const bool aspire = depth > 3 && committed_eval.has_value() && !decisive;
        if (aspire) {
            alpha = std::max(*committed_eval - delta, -checkmate_score);
            beta = std::min(*committed_eval + delta, checkmate_score);
        }

        Ply ply;
        int fails = 0;
        while (true) {
            ply = search_root(position, moves, best_move, depth, alpha, beta);
            if (full_budget_) {
                break;
            }

            const bool fail_low = ply.best_eval <= alpha;
            const bool fail_high = ply.best_eval >= beta;
            if (!fail_low && !fail_high) {
                break;
            }

            // Score fell outside the aspiration window, so search retries with a wider window.
            ++fails;
            const bool full_window = alpha <= -checkmate_score && beta >= checkmate_score;
            if (!aspire || fails >= 2 || full_window) {
                if (full_window) {
                    break;
                }
                alpha = -checkmate_score;
                beta = checkmate_score;
                continue;
            }

            delta *= 2;
            alpha = std::max(*committed_eval - delta, -checkmate_score);
            beta = std::min(*committed_eval + delta, checkmate_score);
        }

        if (full_budget_) {
            break;
        }
        best_move = ply.best_move;
        committed_eval = ply.best_eval;
        depth_completed = depth;

        if (is_mate_score(ply.best_eval) || is_tablebase_score(ply.best_eval)) {
            break;
        }

        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start_).count();
        const auto iteration_ms = elapsed - previous_elapsed_ms;
        previous_elapsed_ms = elapsed;
        if (elapsed >= budget_ms_) {
            full_budget_ = true;
            break;
        }
        if (!should_start_next_depth(
                depth, elapsed, iteration_ms, soft_budget_ms_, budget_ms_, movetime_ms.has_value())) {
            break;
        }
    }

    return finish_root(board, depth_completed, full_budget_, committed_eval, best_move);
}

chess::Move Nike::finish_root(
    const chess::Board& board,
    int depth_completed,
    bool full_budget,
    std::optional<int> committed_eval,
    chess::Move move) {
    log_completed_search(name(), board, depth_completed, counters_, budget_ms_, full_budget,
                         committed_eval, move, start_);
    return move;
}

Ply Nike::search_root(
    chess::Board& position,
    chess::Movelist& moves,
    chess::Move previous_best,
    int depth,
    int alpha,
    int beta) {
    const bool white_to_move = position.sideToMove() == chess::Color::WHITE;
    const bool parent_in_check = position.inCheck();
    MoveOrdering::Picker picker = move_ordering_.pick(moves, previous_best, position, 0);
    Ply ply = Ply::start(white_to_move, alpha, beta, previous_best);

    for (int move_index = 0;; ++move_index) {
        const std::optional<chess::Move> picked = picker.next();
        if (!picked) {
            break;
        }
        const chess::Move move = *picked;
        if (check_time_expired()) {
            break;
        }

        const int eval = search_child(position, move, depth, ply.alpha, ply.beta, 0, move_index, true,
                                      parent_in_check, false);
        if (full_budget_) {
            break;
        }
        ply.apply_eval(eval, move);
        const Ply::Result result = ply.result();
        if (result == Ply::Result::Cutoff) {
            if (move_index == 0) {
                ++counters_.first_cutoffs;
            }
            move_ordering_.record_cutoff(position, picker, depth, 0);
            break;
        }
        if (result == Ply::Result::Mate) {
            break;
        }
    }
    return ply;
}

int Nike::search_child(
    chess::Board& board,
    chess::Move move,
    int depth,
    int alpha,
    int beta,
    int ply_from_root,
    int move_index,
    bool parent_is_pv,
    bool parent_in_check,
    bool allow_reductions) {
    const bool white_to_move = board.sideToMove() == chess::Color::WHITE;
    int child_depth = depth - 1;
    if (parent_in_check && ply_from_root < max_check_extension_ply) {
        child_depth = depth;
    }

    int reduction = 0;
    const int reduce_from = parent_is_pv ? 3 : 2;
    const bool late_quiet = allow_reductions && depth >= 3 && !parent_in_check &&
        move_index >= reduce_from && MoveOrdering::is_quiet(board, move) &&
        !move_ordering_.is_killer(ply_from_root, move) &&
        board.givesCheck(move) == chess::CheckType::NO_CHECK;
    if (late_quiet) {
        reduction = 1;
        if (depth >= 6 && move_index >= 6) {
            reduction = 2;
        }
    }

    const bool first_move = move_index == 0;
    const bool child_is_pv = parent_is_pv && first_move;
    int search_alpha = alpha;
    int search_beta = beta;
    if (!first_move) {
        if (white_to_move) {
            search_beta = alpha + 1;
        } else {
            search_alpha = beta - 1;
        }
    }

    PlayedMove played(evaluator_, board, move);
    if (reduction > 0) {
        ++counters_.lmr_searches;
    }
    int score = with_mate_distance(search(board, child_depth - reduction, search_alpha, search_beta,
                                          ply_from_root + 1, child_is_pv, true));
    if (full_budget_) {
        return 0;
    }

    const int bound = white_to_move ? alpha : beta;
    if (reduction > 0 && eval_is_better(white_to_move, score, bound)) {
        ++counters_.lmr_researches;
        score = with_mate_distance(
            search(board, child_depth, search_alpha, search_beta, ply_from_root + 1, false, true));
        if (full_budget_) {
            return 0;
        }
    }

    if (!first_move && beta - alpha > 1 && bound_of(score, alpha, beta) == Bound::Exact) {
        score = with_mate_distance(
            search(board, child_depth, alpha, beta, ply_from_root + 1, parent_is_pv, true));
    }
    return score;
}

int Nike::search(
    chess::Board& board,
    int depth,
    int alpha,
    int beta,
    int ply_from_root,
    bool is_principal_variation,
    bool allow_null) {
    if (depth <= 0) {
        return quiescence(board, alpha, beta, ply_from_root);
    }

    ++counters_.nodes;
    if (check_time_expired()) return 0;
    if (is_insufficient_material(board)) return 0;

    const bool path_draw = is_path_draw(board);
    const bool tablebase_position = tablebase_.can_probe(board);
    if ((path_draw || tablebase_position) && !chess::movegen::anylegalmoves(board)) {
        return mate_or_stalemate(board);
    }
    if (path_draw) return 0;

    const std::uint64_t hash = board.hash();
    if (tablebase_position) {
        if (const std::optional<int> tb_score = tablebase_.probe_wdl(board, ply_from_root)) {
            store_tt(hash, depth, *tb_score, alpha, beta, chess::Move::NO_MOVE);
            return *tb_score;
        }
    }

    const TtHit hit = probe_tt(hash, depth, alpha, beta);
    if (hit.cutoff) return *hit.cutoff;

    chess::Movelist moves;
    chess::movegen::legalmoves(moves, board);
    if (moves.empty()) return mate_or_stalemate(board);

    if (allow_null && !is_principal_variation) {
        if (const std::optional<int> cutoff = null_cutoff(board, depth, alpha, beta, ply_from_root)) {
            ++counters_.null_cutoffs;
            store_tt(hash, depth, *cutoff, alpha, beta, hit.hash_move);
            return *cutoff;
        }
        if (full_budget_) return 0;
    }

    const bool parent_in_check = board.inCheck();
    Ply ply = Ply::start(board.sideToMove() == chess::Color::WHITE, alpha, beta);
    MoveOrdering::Picker picker = move_ordering_.pick(moves, hit.hash_move, board, ply_from_root);
    for (int move_index = 0;; ++move_index) {
        const std::optional<chess::Move> picked = picker.next();
        if (!picked) {
            break;
        }
        const chess::Move move = *picked;
        const int eval = search_child(board, move, depth, ply.alpha, ply.beta, ply_from_root, move_index,
                                      is_principal_variation, parent_in_check, true);
        if (full_budget_) {
            return 0;
        }
        ply.apply_eval(eval, move);
        const Ply::Result result = ply.result();
        if (result == Ply::Result::Cutoff) {
            if (move_index == 0) {
                ++counters_.first_cutoffs;
            }
            move_ordering_.record_cutoff(board, picker, depth, ply_from_root);
            break;
        }
        if (result == Ply::Result::Mate) {
            break;
        }
    }

    store_tt(hash, depth, ply.best_eval, alpha, beta, ply.best_move);
    return ply.best_eval;
}

std::optional<int> Nike::null_cutoff(
    chess::Board& board,
    int depth,
    int alpha,
    int beta,
    int ply_from_root) {
    // Depth under 3 leaves no reduced search, a pass in check is illegal, and pawn endings can be zugzwang.
    if (depth < 3 || board.inCheck() || !board.hasNonPawnMaterial(board.sideToMove())) {
        return std::nullopt;
    }
    const bool white = board.sideToMove() == chess::Color::WHITE;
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
    if (full_budget_) {
        return std::nullopt;
    }
    if (white ? score >= beta : score <= alpha) {
        return bound;
    }
    return std::nullopt;
}

int Nike::quiescence(chess::Board& board, int alpha, int beta, int ply_from_root) {
    ++counters_.nodes;
    if (check_time_expired()) return 0;
    if (is_insufficient_material(board)) return 0;

    const bool white_to_move = board.sideToMove() == chess::Color::WHITE;
    const bool in_check = board.inCheck();
    const bool path_draw = is_path_draw(board);
    const bool tablebase_position = tablebase_.can_probe(board);
    if (in_check && (path_draw || tablebase_position) && !chess::movegen::anylegalmoves(board)) {
        return mate_or_stalemate(board);
    }
    if (path_draw) return 0;

    if (tablebase_position) {
        if (const std::optional<int> tb_score = tablebase_.probe_wdl(board, ply_from_root)) {
            return *tb_score;
        }
    }

    chess::Movelist moves;
    Ply ply = Ply::start(white_to_move, alpha, beta);
    if (in_check) {
        chess::movegen::legalmoves(moves, board);
        if (moves.empty()) return mate_or_stalemate(board);
    } else {
        ply.apply_eval(evaluator_.evaluate(board), chess::Move::NO_MOVE);
        if (ply.result() == Ply::Result::Cutoff) {
            return ply.best_eval;
        }
        chess::movegen::legalmoves<chess::movegen::MoveGenType::CAPTURE>(moves, board);
        const chess::Rank promo_rank = white_to_move ? chess::Rank::RANK_7 : chess::Rank::RANK_2;
        if (board.pieces(chess::PieceType::PAWN, board.sideToMove()) & chess::Bitboard(promo_rank)) {
            chess::Movelist pawn_quiets;
            chess::movegen::legalmoves<chess::movegen::MoveGenType::QUIET>(
                pawn_quiets, board, chess::PieceGenType::PAWN);
            for (int i = 0; i < pawn_quiets.size(); ++i) {
                const chess::Move move = pawn_quiets[i];
                if (move.typeOf() == chess::Move::PROMOTION &&
                    move.promotionType() == chess::PieceType::QUEEN) {
                    moves.add(move);
                }
            }
        }
    }

    MoveOrdering::Picker picker = move_ordering_.pick(moves, chess::Move::NO_MOVE, board, ply_from_root);
    while (const std::optional<chess::Move> picked = picker.next()) {
        const chess::Move move = *picked;
        int eval = 0;
        {
            PlayedMove played(evaluator_, board, move);
            eval = with_mate_distance(quiescence(board, ply.alpha, ply.beta, ply_from_root + 1));
        }
        if (full_budget_) {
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

bool Nike::check_time_expired() {
    if (full_budget_) return true;
    if (counters_.nodes % 2048 != 0) return false;

    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start_).count();
    if (elapsed >= budget_ms_) {
        full_budget_ = true;
    }
    return full_budget_;
}

Nike::TtHit Nike::probe_tt(std::uint64_t hash, int depth, int& alpha, int& beta) {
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

void Nike::store_tt(
    std::uint64_t hash,
    int depth,
    int score,
    int alpha,
    int beta,
    chess::Move best) {
    transposition_table_.store_position(Entry{hash, depth, score, bound_of(score, alpha, beta), best});
}

void Nike::new_game() {
    move_ordering_.clear();
}

std::string_view Nike::name() const {
    return "Nike";
}

void Nike::set_option(std::string_view name, std::string_view value) {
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

void Nike::print_options() const {
    std::cout << "option name OwnBook type check default " << (own_book_ ? "true" : "false") << '\n';
    std::cout << "option name BookFile type string default " << book_file_ << '\n';
    std::cout << "option name SyzygyPath type string default " << syzygy_path_ << '\n';
    std::cout << "option name SyzygyProbeLimit type spin default " << tablebase_.probe_limit()
              << " min 0 max 5\n";
}

#include "engine.hpp"

using namespace chess;

SearchEngine::SearchEngine() = default;

Move SearchEngine::select_move(const Board& board, std::optional<int> time_remaining_ms, std::optional<int> time_increment_ms, std::optional<int> movetime_ms) {
    return search_.select_move(board, time_remaining_ms, time_increment_ms, movetime_ms);
}

void SearchEngine::new_game() {
    search_.new_game();
}

std::string_view SearchEngine::name() const {
    return "Search";
}

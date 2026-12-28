#pragma once

#include "chess.hpp"

#include <optional>
#include <string>

inline constexpr int tablebase_win_score = 20'000;

class Tablebase {
public:
    ~Tablebase();
    bool init(const std::string& path);
    void free();

    void set_probe_limit(int limit);
    int probe_limit() const { return probe_limit_; }

    bool can_probe(const chess::Board& board) const;

    // White-positive score, or nullopt if the probe fails.
    std::optional<int> probe_wdl(const chess::Board& board, int ply) const;

    std::optional<chess::Move> probe_root(const chess::Board& board) const;

private:
    unsigned ep_square(const chess::Board& board) const;
    std::optional<chess::Move> move_from_pyrrhic(
        const chess::Board& board,
        std::uint16_t packed) const;
    std::optional<chess::Move> move_from_tb_result(
        const chess::Board& board,
        unsigned result) const;

    int max_pieces_ = 0;
    int probe_limit_ = 5;
    bool initialized_ = false;
    std::string path_;
};

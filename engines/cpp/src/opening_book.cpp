#include "opening_book.hpp"

#include <algorithm>
#include <fstream>

namespace {

constexpr chess::PieceType promotion_piece[5] = {
    chess::PieceType::NONE,
    chess::PieceType::KNIGHT,
    chess::PieceType::BISHOP,
    chess::PieceType::ROOK,
    chess::PieceType::QUEEN,
};

std::uint16_t read_be16(const unsigned char* bytes) {
    return static_cast<std::uint16_t>((bytes[0] << 8) | bytes[1]);
}

std::uint64_t read_be64(const unsigned char* bytes) {
    std::uint64_t value = 0;
    for (int i = 0; i < 8; ++i) {
        value = (value << 8) | bytes[i];
    }
    return value;
}

}  // namespace

bool OpeningBook::load(const std::string& path) {
    clear();
    if (path.empty()) {
        return false;
    }

    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }

    in.seekg(0, std::ios::end);
    const std::streamoff size = in.tellg();
    if (size <= 0 || size % 16 != 0) {
        return false;
    }
    in.seekg(0, std::ios::beg);

    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    if (!in.read(reinterpret_cast<char*>(bytes.data()), size)) {
        return false;
    }

    entries_.reserve(bytes.size() / 16);
    for (std::size_t offset = 0; offset < bytes.size(); offset += 16) {
        Entry entry;
        entry.key = read_be64(bytes.data() + offset);
        entry.move = read_be16(bytes.data() + offset + 8);
        entry.weight = read_be16(bytes.data() + offset + 10);
        entries_.push_back(entry);
    }
    std::stable_sort(entries_.begin(), entries_.end(),
                     [](const Entry& a, const Entry& b) { return a.key < b.key; });
    return !entries_.empty();
}

void OpeningBook::clear() {
    entries_.clear();
}

std::uint64_t OpeningBook::polyglot_key(const chess::Board& board) {
    // setFen hashes en passant only when a capture is legal, matching Polyglot.
    chess::Board keyed;
    keyed.setFen(board.getFen());
    return keyed.hash();
}

std::optional<chess::Move> OpeningBook::decode_move(const chess::Board& board, std::uint16_t packed) const {
    const int to_file = packed & 7;
    const int to_row = (packed >> 3) & 7;
    const int from_file = (packed >> 6) & 7;
    const int from_row = (packed >> 9) & 7;
    const int promo = (packed >> 12) & 7;

    const chess::Square from(from_row * 8 + from_file);
    chess::Square to(to_row * 8 + to_file);

    chess::Movelist legal;
    chess::movegen::legalmoves(legal, board);
    for (const chess::Move& move : legal) {
        if (move.from() != from) {
            continue;
        }
        if (move.typeOf() == chess::Move::CASTLING) {
            const chess::Square king_to(
                move.to() > move.from() ? chess::File::FILE_G : chess::File::FILE_C,
                move.from().rank());
            if (move.to() == to || king_to == to) {
                return move;
            }
            continue;
        }
        if (move.to() != to) {
            continue;
        }
        if (promo == 0) {
            if (move.typeOf() != chess::Move::PROMOTION) {
                return move;
            }
            continue;
        }
        if (move.typeOf() != chess::Move::PROMOTION) {
            continue;
        }
        if (promo < 1 || promo > 4) {
            continue;
        }
        if (move.promotionType() == promotion_piece[promo]) {
            return move;
        }
    }
    return std::nullopt;
}

std::optional<chess::Move> OpeningBook::probe(const chess::Board& board) {
    if (entries_.empty()) {
        return std::nullopt;
    }

    const std::uint64_t key = polyglot_key(board);
    const auto begin = std::lower_bound(
        entries_.begin(), entries_.end(), key,
        [](const Entry& entry, std::uint64_t value) { return entry.key < value; });

    struct Candidate {
        chess::Move move;
        int weight = 0;
    };
    std::vector<Candidate> candidates;
    int total_weight = 0;
    for (auto it = begin; it != entries_.end() && it->key == key; ++it) {
        if (it->weight == 0) {
            continue;
        }
        const std::optional<chess::Move> move = decode_move(board, it->move);
        if (!move) {
            continue;
        }
        candidates.push_back(Candidate{*move, it->weight});
        total_weight += it->weight;
    }
    if (candidates.empty() || total_weight <= 0) {
        return std::nullopt;
    }

    std::uniform_int_distribution<int> dist(1, total_weight);
    int ticket = dist(rng_);
    for (const Candidate& candidate : candidates) {
        ticket -= candidate.weight;
        if (ticket <= 0) {
            return candidate.move;
        }
    }
    return candidates.back().move;
}

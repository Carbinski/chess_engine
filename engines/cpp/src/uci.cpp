#include "engine.hpp"
#include "logging.hpp"

#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

// Speaks UCI with the tournament runner. Move choice is delegated to Engine.
class UciSession {
public:
    explicit UciSession(Engine& engine) : engine_(engine) {}

    void run();

private:
    void send(std::string_view line) const;
    void set_option(const std::string& line);
    void set_position(const std::string& line);
    void go(const std::string& line);

    Engine& engine_;
    chess::Board board_;
};

void UciSession::send(std::string_view line) const {
    std::cout << line << std::endl;
}

void UciSession::set_option(const std::string& line) {
    std::istringstream in(line);
    std::string token;
    in >> token;  // setoption
    if (!(in >> token) || token != "name") {
        return;
    }

    std::string name;
    while (in >> token && token != "value") {
        if (!name.empty()) {
            name.push_back(' ');
        }
        name += token;
    }
    if (name.empty()) {
        return;
    }

    std::string value;
    std::getline(in, value);
    if (!value.empty() && value.front() == ' ') {
        value.erase(value.begin());
    }
    engine_.set_option(name, value);
}

void UciSession::set_position(const std::string& line) {
    std::istringstream in(line);
    std::string token;
    in >> token;

    if (!(in >> token)) {
        return;
    }

    const std::string previous_fen = board_.getFen();

    if (token == "startpos") {
        if (!board_.setFen(chess::constants::STARTPOS)) {
            board_.setFen(previous_fen);
            return;
        }
        in >> token;
    } else if (token == "fen") {
        std::string fen;
        while (in >> token && token != "moves") {
            if (!fen.empty()) {
                fen.push_back(' ');
            }
            fen += token;
        }
        if (!board_.setFen(fen)) {
            board_.setFen(previous_fen);
            return;
        }
    }

    if (token != "moves") {
        return;
    }

    while (in >> token) {
        const chess::Move move = chess::uci::uciToMove(board_, token);
        if (move == chess::Move::NO_MOVE) {
            break;
        }
        board_.makeMove(move);
    }
}

void UciSession::go(const std::string& line) {
    std::istringstream in(line);
    std::string token;
    in >> token;

    std::optional<int> wtime;
    std::optional<int> btime;
    std::optional<int> winc;
    std::optional<int> binc;
    std::optional<int> movetime;
    while (in >> token) {
        int value = 0;
        if (token == "wtime" && (in >> value)) {
            wtime = value;
        } else if (token == "btime" && (in >> value)) {
            btime = value;
        } else if (token == "winc" && (in >> value)) {
            winc = value;
        } else if (token == "binc" && (in >> value)) {
            binc = value;
        } else if (token == "movetime" && (in >> value)) {
            movetime = value;
        } else if (token == "movestogo" || token == "depth" || token == "nodes" || token == "mate") {
            in >> value;
        }
    }

    const std::optional<int> time_remaining =
        movetime ? movetime : (board_.sideToMove() == chess::Color::WHITE ? wtime : btime);
    const std::optional<int> time_increment =
        movetime ? std::optional<int>(0) : (board_.sideToMove() == chess::Color::WHITE ? winc : binc);
    const chess::Move move = engine_.select_move(board_, time_remaining, time_increment, movetime);
    if (move == chess::Move::NO_MOVE) {
        send("bestmove 0000");
        return;
    }
    send("bestmove " + chess::uci::moveToUci(move));
}

void UciSession::run() {
    std::string line;

    while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        std::istringstream in(line);
        std::string command;
        if (!(in >> command)) {
            continue;
        }

        if (command == "uci") {
            send(std::string("id name ") + std::string(engine_.name()));
            send("id author chess_engine");
            engine_.print_options();
            send("uciok");
        } else if (command == "isready") {
            send("readyok");
        } else if (command == "ucinewgame") {
            board_.setFen(chess::constants::STARTPOS);
            engine_.new_game();
            logging::begin_game();
        } else if (command == "setoption") {
            set_option(line);
        } else if (command == "position") {
            set_position(line);
        } else if (command == "go") {
            go(line);
        } else if (command == "quit") {
            logging::flush();
            break;
        }
    }
}

int main() {
    SearchEngine engine;
    UciSession session(engine);
    session.run();
}

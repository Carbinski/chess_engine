from collections import Counter
import chess
import random
import json
from pathlib import Path
from typing import Tuple

class MachineLearningEngine:
    def __init__(self):
        with open(Path(__file__).parent / "config.json", "r") as f:
            self.config = json.load(f)
        
        self.evaluator = self.config.get("evaluator")

    def evaluate(self, board: chess.Board) -> Tuple[int, int]:
        switch (self.evaluator):
            case "mlp":
                return self.evaluate_mlp(board)
            case "cnn":
                return self.evaluate_cnn(board)
            case "imitation":
                return self.evaluate_imitation(board)
            case "transformer":
                return self.evaluate_transformer(board)
            case "nnue":
                return self.evaluate_nnue(board)
            case _:
                raise ValueError(f"Invalid evaluator: {self.evaluator}")
        
        return evaluation

    def select_move(self, board: chess.Board) -> chess.Move:
        move_list = list(board.legal_moves)
        fen_data = board.fen().split(" ")
        current_move = fen_data[1]
        
        best_score = -1_000_000
        best_moves = []

        for move in move_list:
            board.push(move)

            if board.is_checkmate():
                board.pop()
                return move
            
            white_eval, black_eval = self.evaluate(board)
            board.pop()

            eval_diff = white_eval - black_eval
            current_score = eval_diff if current_move == "w" else -eval_diff
            
            if current_score > best_score:
                best_score = current_score
                best_moves = [move]
            elif current_score == best_score:
                best_moves.append(move)

        if best_moves:
            return random.choice(best_moves)
        else:
            return random.choice(move_list)

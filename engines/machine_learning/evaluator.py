from abc import abstractmethod
import chess

class Evaluator:
    def __init__(self):
        pass

    @abstractmethod
    def evaluate(self, board: chess.Board) -> int:
        pass
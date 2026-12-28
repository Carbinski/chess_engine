import chess
import numpy as np
import torch

PIECE_TO_PLANE = {
    chess.Piece(chess.PAWN, chess.WHITE): 0,
    chess.Piece(chess.KNIGHT, chess.WHITE): 1,
    chess.Piece(chess.BISHOP, chess.WHITE): 2,
    chess.Piece(chess.ROOK, chess.WHITE): 3,
    chess.Piece(chess.QUEEN, chess.WHITE): 4,
    chess.Piece(chess.KING, chess.WHITE): 5,
    chess.Piece(chess.PAWN, chess.BLACK): 6,
    chess.Piece(chess.KNIGHT, chess.BLACK): 7,
    chess.Piece(chess.BISHOP, chess.BLACK): 8,
    chess.Piece(chess.ROOK, chess.BLACK): 9,
    chess.Piece(chess.QUEEN, chess.BLACK): 10,
    chess.Piece(chess.KING, chess.BLACK): 11,
}

PIECE_TO_PLANE_STRING = {
    "P": 0, "N": 1, "B": 2, "R": 3, "Q": 4, "K": 5,
    "p": 6, "n": 7, "b": 8, "r": 9, "q": 10, "k": 11,
}


def encode_batch(batch):
    n = len(batch["fen"])
    X = np.zeros((n, 768), dtype=np.float32)
    y = np.zeros((n, 1), dtype=np.float32)

    for i, fen in enumerate(batch["fen"]):
        rank = 7
        file = 0
        for ch in fen.split(" ", 1)[0]:
            if ch == "/":
                rank -= 1
                file = 0
            elif ch.isdigit():
                file += int(ch)
            else:
                square = rank * 8 + file
                plane = PIECE_TO_PLANE_STRING[ch]
                X[i, plane * 64 + square] = 1.0
                file += 1
        y[i, 0] = clip_cp(batch["cp"][i])
    return {"x": X, "y": y}


def fen_to_tensor(fen: str) -> torch.Tensor:
    # This dataset stores 4-field FENs, so add dummy clocks.
    board = chess.Board(fen + " 0 1")
    x = torch.zeros(768, dtype=torch.float32)
    for square, piece in board.piece_map().items():
        plane = PIECE_TO_PLANE[piece]
        x[plane * 64 + square] = 1.0
    return x


def clip_cp(cp: int) -> float:
    return float(max(-2000, min(2000, cp)))

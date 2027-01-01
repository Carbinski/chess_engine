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


def side_to_move(board: chess.Board) -> chess.Board:
    return board if board.turn == chess.WHITE else board.mirror()


def encode_board(board: chess.Board) -> np.ndarray:
    board = side_to_move(board)
    x = np.zeros(768, dtype=np.float32)
    for square, piece in board.piece_map().items():
        x[PIECE_TO_PLANE[piece] * 64 + square] = 1.0
    return x


def stm_cp(board: chess.Board, cp: int) -> int:
    return cp if board.turn == chess.WHITE else -cp


def encode_batch(batch):
    n = len(batch["fen"])
    X = np.zeros((n, 768), dtype=np.float32)
    y = np.zeros((n, 1), dtype=np.float32)

    for i, fen in enumerate(batch["fen"]):
        board = chess.Board(fen)
        X[i] = encode_board(board)
        cp = clip_cp(stm_cp(board, batch["cp"][i]))
        y[i, 0] = np.tanh(cp / 400.0)
    return {"x": np.packbits(X), "y": y}


def fen_to_tensor(fen: str) -> torch.Tensor:
    return torch.from_numpy(encode_board(chess.Board(fen)))


def clip_cp(cp: int) -> float:
    return float(max(-2000, min(2000, cp)))

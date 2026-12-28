import sys
from pathlib import Path

import torch
from datasets import load_dataset

ROOT = Path(__file__).resolve().parents[3]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from engines.machine_learning.util.convert_fen import encode_batch

ds = load_dataset(
    "mateuszgrzyb/lichess-stockfish-normalized",
    split="train[:100000]",
)

ds = ds.filter(lambda row: row["mate"] is None and row["cp"] is not None)
ds = ds.filter(lambda row: row["depth"] >= 20)

ds = ds.map(
    encode_batch,
    batched=True,
    batch_size=2048,
    remove_columns=ds.column_names,
    num_proc=4,
)

ds = ds.with_format("torch")
X = ds["x"]
y = ds["y"]

n_val = len(X) // 10
X_test, y_test = X[:n_val], y[:n_val]
X_train, y_train = X[n_val:], y[n_val:]

torch.save(
    {
        "X_test": X_test,
        "y_test": y_test,
        "X_train": X_train,
        "y_train": y_train,
    },
    Path(__file__).resolve().parent / "train_100k.pt",
)
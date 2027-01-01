import sys
from pathlib import Path

import torch
from datasets import load_from_disk

ROOT = Path(__file__).resolve().parents[3]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from engines.machine_learning.util.convert_fen import encode_batch


DATA = Path(__file__).resolve().parent / "data" / "lichess-stockfish-normalized"
ds = load_from_disk(DATA)["train"]

# Select extra positions so that it is roughly 4M after filtering
ds = ds.shuffle(seed=42).select(range(4_880_000))
ds = ds.filter(lambda row: row["mate"] is None and row["cp"] is not None and row["depth"] >= 20)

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

split = ds.train_test_split(test_size=0.1, seed=42)
train, test = split["train"], split["test"]

X_train, y_train = train[:]["x"], train[:]["y"]
X_test, y_test = test[:]["x"], test[:]["y"]

torch.save(
    {
        "X_test": X_test,
        "y_test": y_test,
        "X_train": X_train,
        "y_train": y_train,
    },
    Path(__file__).resolve().parent / "train_shuffled_4m.pt",
)
import sys
from pathlib import Path

import torch
import torch.nn as nn
from torch.utils.data import TensorDataset, DataLoader

ROOT = Path(__file__).resolve().parents[3]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from engines.machine_learning.util.eval import mean_loss, predict
from engines.machine_learning.util.graph_results import plot_residuals, plot_results

HERE = Path(__file__).resolve().parent


class BasicMLP(nn.Module):
    def __init__(self, input_size: int, hidden_size: int, hidden_size_2: int, output_size: int):
        super().__init__()
        self.network = nn.Sequential(
            nn.Linear(input_size, hidden_size),
            nn.ReLU(),
            nn.Linear(hidden_size, hidden_size_2),
            nn.ReLU(),
            nn.Linear(hidden_size_2, output_size),
            nn.Tanh(),
        )

    def forward(self, x):
        return self.network(x)


data = torch.load(HERE / "train_shuffled_4m.pt")
X_train, y_train = data["X_train"], data["y_train"]
X_test, y_test = data["X_test"], data["y_test"]

dataset = TensorDataset(X_train, y_train)
loader = DataLoader(dataset, batch_size=4096, shuffle=True)

model = BasicMLP(input_size=768, hidden_size=256, hidden_size_2=128, output_size=1)
criterion = nn.MSELoss()
optimizer = torch.optim.Adam(model.parameters(), lr=0.001)

train_losses = []
test_losses = []

for epoch in range(50):
    total_loss = 0.0
    for xb, yb in loader:
        optimizer.zero_grad()
        pred = model(xb)
        loss = criterion(pred, yb)
        loss.backward()
        optimizer.step()
        total_loss += loss.item()
    train_loss = total_loss / len(loader)
    test_loss = mean_loss(model, X_test, y_test, criterion)
    train_losses.append(train_loss)
    test_losses.append(test_loss)
    print(f"Epoch {epoch+1}, Train Loss: {train_loss}, Test Loss: {test_loss}")

torch.save(model.state_dict(), HERE / "model.pth")
plot_results(
    {"train": train_losses, "test": test_losses},
    HERE / "loss.png",
    title="MLP loss",
    ylabel="MSE",
)
print(f"Saved {HERE / 'loss.png'}")

pred = predict(model, X_test).view(-1).clamp(-0.999, 0.999)
target = y_test.view(-1).clamp(-0.999, 0.999)
residuals_cp = (400 * torch.atanh(pred) - 400 * torch.atanh(target)).cpu().numpy()
plot_residuals(
    residuals_cp,
    HERE / "residuals.png",
    title="Test residuals",
    xlabel="Predicted cp - Stockfish cp",
)
print(f"Saved {HERE / 'residuals.png'}")

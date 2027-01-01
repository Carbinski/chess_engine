import torch


def mean_loss(model, X, y, criterion, batch_size=1024):
    model.eval()
    total = 0.0
    count = 0
    with torch.no_grad():
        for start in range(0, len(X), batch_size):
            xb = X[start:start + batch_size]
            yb = y[start:start + batch_size]
            loss = criterion(model(xb), yb)
            total += loss.item() * len(xb)
            count += len(xb)
    model.train()
    return total / count


def predict(model, X, batch_size=1024):
    model.eval()
    outputs = []
    with torch.no_grad():
        for start in range(0, len(X), batch_size):
            outputs.append(model(X[start:start + batch_size]))
    model.train()
    return torch.cat(outputs)

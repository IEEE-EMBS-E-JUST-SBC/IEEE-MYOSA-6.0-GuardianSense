"""
train_fall_cnn.py
-------------------
Trains the 1D-CNN fall detector on the SisFall + MobiAct public datasets.

Architecture: 3x Conv1D + GlobalAveragePooling1D + Dense(1, sigmoid)
Input:  (WINDOW_LEN, 1)  -- resultant acceleration magnitude sequence
Output: scalar fall probability

Usage:
    python train_fall_cnn.py --data ./datasets/sisfall_mobiact --epochs 40
"""
import argparse
import os
import numpy as np
import tensorflow as tf
from tensorflow.keras import layers, models, callbacks

from data_utils import WINDOW_LEN, sliding_windows, extract_fall_window_features


def load_dataset(data_dir: str):
    """
    Expects pre-processed .npz shards under `data_dir`, each containing:
      X: (N, WINDOW_LEN, 6)  raw [ax,ay,az,gx,gy,gz] windows
      y: (N,)                 binary fall labels (1=fall, 0=ADL)
    This mirrors the public SisFall/MobiAct preprocessing pipeline; adapt
    `load_dataset` to your own raw-file layout if needed.
    """
    X_list, y_list = [], []
    for fname in sorted(os.listdir(data_dir)):
        if not fname.endswith(".npz"):
            continue
        shard = np.load(os.path.join(data_dir, fname))
        X_list.append(shard["X"])
        y_list.append(shard["y"])
    X = np.concatenate(X_list, axis=0)
    y = np.concatenate(y_list, axis=0)
    return X, y


def build_model(window_len: int = WINDOW_LEN) -> tf.keras.Model:
    inputs = layers.Input(shape=(window_len, 1), name="accel_magnitude")

    x = layers.Conv1D(16, kernel_size=7, strides=2, activation="relu", padding="same")(inputs)
    x = layers.BatchNormalization()(x)
    x = layers.Conv1D(32, kernel_size=5, strides=2, activation="relu", padding="same")(x)
    x = layers.BatchNormalization()(x)
    x = layers.Conv1D(32, kernel_size=3, strides=2, activation="relu", padding="same")(x)
    x = layers.BatchNormalization()(x)
    x = layers.GlobalAveragePooling1D()(x)
    x = layers.Dense(16, activation="relu")(x)
    outputs = layers.Dense(1, activation="sigmoid", name="fall_probability")(x)

    model = models.Model(inputs, outputs, name="fall_detector_1dcnn")
    model.compile(
        optimizer=tf.keras.optimizers.Adam(learning_rate=1e-3),
        loss="binary_crossentropy",
        metrics=["accuracy", tf.keras.metrics.AUC(name="auc")],
    )
    return model


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", required=True, help="Directory of preprocessed .npz shards")
    parser.add_argument("--epochs", type=int, default=40)
    parser.add_argument("--batch_size", type=int, default=64)
    parser.add_argument("--out", default="../models/fall_cnn.h5")
    args = parser.parse_args()

    print(f"[train_fall_cnn] Loading dataset from {args.data} ...")
    X_raw, y = load_dataset(args.data)  # X_raw: (N, WINDOW_LEN, 6)

    # Compute the resultant magnitude channel the on-device model consumes.
    X = np.array([extract_fall_window_features(w) for w in X_raw])
    X = X[..., np.newaxis]  # (N, WINDOW_LEN, 1)

    # Per-channel normalization stats (store these for firmware quantization sanity checks)
    mean, std = X.mean(), X.std()
    X = (X - mean) / (std + 1e-8)
    print(f"[train_fall_cnn] Normalization: mean={mean:.4f} std={std:.4f}")

    n = len(X)
    idx = np.random.permutation(n)
    split = int(0.8 * n)
    train_idx, val_idx = idx[:split], idx[split:]

    model = build_model()
    model.summary()

    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    ckpt = callbacks.ModelCheckpoint(args.out, save_best_only=True, monitor="val_auc", mode="max")
    early = callbacks.EarlyStopping(patience=8, restore_best_weights=True, monitor="val_auc", mode="max")

    model.fit(
        X[train_idx], y[train_idx],
        validation_data=(X[val_idx], y[val_idx]),
        epochs=args.epochs,
        batch_size=args.batch_size,
        callbacks=[ckpt, early],
    )

    model.save(args.out)
    print(f"[train_fall_cnn] Saved trained model to {args.out}")


if __name__ == "__main__":
    main()

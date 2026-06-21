"""
train_tremor_mlp.py
---------------------
Trains the shallow MLP tremor-severity classifier on 8 FFT-derived
spectral features per window.

Architecture: Dense(16, relu) -> Dense(8, relu) -> Dense(4, softmax)
Classes: 0=None, 1=Mild, 2=Moderate, 3=Severe

Usage:
    python train_tremor_mlp.py --data ./datasets/tremor_synthetic --epochs 60
"""
import argparse
import os
import numpy as np
import tensorflow as tf
from tensorflow.keras import layers, models, callbacks

from data_utils import extract_tremor_spectral_features, SAMPLE_RATE_HZ

SEVERITY_LABELS = ["None", "Mild", "Moderate", "Severe"]


def synthesize_tremor_dataset(n_per_class: int = 2000, window_seconds: float = 2.5):
    """
    Generates a synthetic dataset of gyroscope-Z windows with controlled
    tremor amplitude/frequency/noise, labeled by severity. Use this as a
    bootstrap/augmentation source alongside any clinically collected data.
    """
    n_samples = int(SAMPLE_RATE_HZ * window_seconds)
    t = np.arange(n_samples) / SAMPLE_RATE_HZ

    X, y = [], []
    severity_amplitude = {0: (0.0, 0.5), 1: (0.5, 2.0), 2: (2.0, 5.0), 3: (5.0, 10.0)}

    rng = np.random.default_rng(42)
    for label, (amp_lo, amp_hi) in severity_amplitude.items():
        for _ in range(n_per_class):
            freq = rng.uniform(3.0, 12.0) if label > 0 else rng.uniform(0.1, 2.0)
            amp = rng.uniform(amp_lo, amp_hi)
            phase = rng.uniform(0, 2 * np.pi)
            noise = rng.normal(0, 0.3, size=n_samples)
            harmonic_amp = amp * rng.uniform(0.0, 0.3)

            signal = amp * np.sin(2 * np.pi * freq * t + phase)
            signal += harmonic_amp * np.sin(2 * np.pi * 2 * freq * t)
            signal += noise

            X.append(extract_tremor_spectral_features(signal))
            y.append(label)

    return np.array(X, dtype=np.float32), np.array(y, dtype=np.int32)


def build_model(n_features: int = 8) -> tf.keras.Model:
    inputs = layers.Input(shape=(n_features,), name="spectral_features")
    x = layers.Dense(16, activation="relu")(inputs)
    x = layers.Dense(8, activation="relu")(x)
    outputs = layers.Dense(4, activation="softmax", name="severity")(x)

    model = models.Model(inputs, outputs, name="tremor_severity_mlp")
    model.compile(
        optimizer=tf.keras.optimizers.Adam(learning_rate=1e-3),
        loss="sparse_categorical_crossentropy",
        metrics=["accuracy"],
    )
    return model


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", default=None,
                         help="Directory of real labeled tremor recordings (.npz); "
                              "if omitted, trains on synthetic data only.")
    parser.add_argument("--epochs", type=int, default=60)
    parser.add_argument("--batch_size", type=int, default=32)
    parser.add_argument("--out", default="../models/tremor_mlp.h5")
    args = parser.parse_args()

    print("[train_tremor_mlp] Generating synthetic tremor dataset ...")
    X, y = synthesize_tremor_dataset()

    if args.data and os.path.isdir(args.data):
        print(f"[train_tremor_mlp] Augmenting with real data from {args.data} ...")
        for fname in sorted(os.listdir(args.data)):
            if fname.endswith(".npz"):
                shard = np.load(os.path.join(args.data, fname))
                X = np.concatenate([X, shard["X"]], axis=0)
                y = np.concatenate([y, shard["y"]], axis=0)

    # Normalize features
    mean, std = X.mean(axis=0), X.std(axis=0)
    X = (X - mean) / (std + 1e-8)
    np.savez("../models/tremor_feature_norm.npz", mean=mean, std=std)

    n = len(X)
    idx = np.random.permutation(n)
    split = int(0.85 * n)
    train_idx, val_idx = idx[:split], idx[split:]

    model = build_model()
    model.summary()

    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    ckpt = callbacks.ModelCheckpoint(args.out, save_best_only=True, monitor="val_accuracy", mode="max")
    early = callbacks.EarlyStopping(patience=10, restore_best_weights=True, monitor="val_accuracy", mode="max")

    model.fit(
        X[train_idx], y[train_idx],
        validation_data=(X[val_idx], y[val_idx]),
        epochs=args.epochs,
        batch_size=args.batch_size,
        callbacks=[ckpt, early],
    )

    model.save(args.out)
    print(f"[train_tremor_mlp] Saved trained model to {args.out}")
    print(f"[train_tremor_mlp] Severity label order: {SEVERITY_LABELS}")


if __name__ == "__main__":
    main()

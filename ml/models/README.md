# ml/models/

This directory holds generated training artifacts and is **gitignored** for
the large binary files:

- `fall_cnn.h5` / `fall_cnn.tflite` — trained 1D-CNN fall detector
- `tremor_mlp.h5` / `tremor_mlp.tflite` — trained spectral MLP tremor classifier
- `tremor_feature_norm.npz` — feature normalization stats (mean/std) for the tremor MLP

Regenerate them with:

```bash
cd ml/training
python train_fall_cnn.py --data ./datasets/sisfall_mobiact
python train_tremor_mlp.py --data ./datasets/tremor_synthetic
python convert_tflite.py --model ../models/fall_cnn.h5 \
    --out ../../firmware/GuardianSense/model_data_fall.h --array_name g_fall_model_data
python convert_tflite.py --model ../models/tremor_mlp.h5 \
    --out ../../firmware/GuardianSense/model_data_tremor.h --array_name g_tremor_model_data
```

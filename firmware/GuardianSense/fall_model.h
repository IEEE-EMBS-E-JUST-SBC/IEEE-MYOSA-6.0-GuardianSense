/*
 * fall_model.h
 * ------------
 * TensorFlow Lite Micro inference wrapper for the quantized 1D-CNN
 * fall detector.
 */
#ifndef FALL_MODEL_H
#define FALL_MODEL_H

void  fallModel_init();
float fallModel_infer(const float *features, int len); // returns sigmoid probability [0,1]

#endif // FALL_MODEL_H

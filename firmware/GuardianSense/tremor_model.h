/*
 * tremor_model.h
 * --------------
 * TensorFlow Lite Micro inference wrapper for the spectral MLP
 * tremor-severity classifier.
 */
#ifndef TREMOR_MODEL_H
#define TREMOR_MODEL_H

void tremorModel_init();
int  tremorModel_infer(const float *features, int len); // returns 0=None,1=Mild,2=Moderate,3=Severe

#endif // TREMOR_MODEL_H

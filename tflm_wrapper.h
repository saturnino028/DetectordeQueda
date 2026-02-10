#ifndef TFLM_WRAPPER_H_
#define TFLM_WRAPPER_H_

#ifdef __cplusplus
extern "C" {
#endif

// Inicializa o modelo (aloca tensores e carrega o array do modelo)
int tflm_init_model(void);

// Executa a inferência para 3 eixos (X, Y, Z) e retorna 2 probabilidades
int tflm_infer(const float in_features[3], float out_scores[2]);

#ifdef __cplusplus
}
#endif

#endif
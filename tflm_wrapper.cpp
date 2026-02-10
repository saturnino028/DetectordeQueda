#include <cstdio>
#include "pico/stdlib.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"
#include "tensorflow/lite/schema/schema_generated.h"
#include "model_data.h" 
#include "tflm_wrapper.h"

namespace {
    // Alocação de memória para os tensores do modelo no RP2040
    constexpr int kTensorArenaSize = 10 * 1024; 
    alignas(16) static uint8_t tensor_arena[kTensorArenaSize];

    static const tflite::Model* model = nullptr;
    static tflite::MicroInterpreter* interpreter = nullptr;
    static TfLiteTensor* input_tensor = nullptr;
    static TfLiteTensor* output_tensor = nullptr;

    // Operações necessárias para o modelo densa/MLP
    static tflite::MicroMutableOpResolver<5> resolver; 
}

int tflm_init_model(void) {
    model = tflite::GetModel(fall_model_tflite);
    if (model->version() != TFLITE_SCHEMA_VERSION) return -1;

    resolver.AddFullyConnected();
    resolver.AddRelu();
    resolver.AddSoftmax();
    resolver.AddReshape();

    static tflite::MicroInterpreter static_interpreter(
        model, resolver, tensor_arena, kTensorArenaSize, nullptr, nullptr);
    interpreter = &static_interpreter;

    if (interpreter->AllocateTensors() != kTfLiteOk) return -2;

    input_tensor = interpreter->input(0);
    output_tensor = interpreter->output(0);
    
    return 0;
}

int tflm_infer(const float in_features[3], float out_scores[2]) {
    if (!interpreter) return -1;

    // Entrada: 3 características do acelerômetro
    for (int i = 0; i < 3; i++) {
        input_tensor->data.f[i] = in_features[i];
    }

    if (interpreter->Invoke() != kTfLiteOk) return -2;

    // Saída: 2 classes (Normal vs Queda) 
    for (int i = 0; i < 2; i++) {
        out_scores[i] = output_tensor->data.f[i];
    }

    return 0;
}

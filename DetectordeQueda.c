#include <stdio.h>
#include <math.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "tflm_wrapper.h"
#include "pico/bootrom.h"

// --- Definição dos LEDs RGB da BitDogLab ---
#define LED_RED   13 
#define LED_BLUE  12
#define LED_GREEN 11

//Botão Joystick para o bootloader
#define bot_joy     22 

// --- Configurações do MPU6050  ---
#define I2C_PORT i2c0
#define I2C_SDA 0
#define I2C_SCL 1
static int MPU_ADDR = 0x68;

// --- Parâmetros de Normalização ---
const float MEAN[] = { 0.2721f, -0.0179f, -0.1079f }; 
const float STD[]  = { 0.0881f, 0.0543f, 0.0700f }; 

//Usada para implementar o debouncing
volatile uint32_t passado = 0; 

// Funções do MPU6050
static void mpu6050_reset() {
    uint8_t buf[] = {0x6B, 0x80};
    i2c_write_blocking(I2C_PORT, MPU_ADDR, buf, 2, false);
    sleep_ms(100);
    buf[1] = 0x00;
    i2c_write_blocking(I2C_PORT, MPU_ADDR, buf, 2, false);
}

static void mpu6050_read_accel(int16_t accel[3]) {
    uint8_t buffer[6];
    uint8_t val = 0x3B;
    i2c_write_blocking(I2C_PORT, MPU_ADDR, &val, 1, true);
    i2c_read_blocking(I2C_PORT, MPU_ADDR, buffer, 6, false);
    for (int i = 0; i < 3; i++)
        accel[i] = (buffer[i * 2] << 8) | buffer[(i * 2) + 1];
}

/**
 * Coloca o Pico no modo gravação
 */
void modo_gravacao()
{    
    printf("Entrando no modo de gravacao...\n");
    reset_usb_boot(0, 0); 
}

/**
 * @brief trata a interrupção gerada pelos botões A e B da BitDog
 * @param gpio recebe o pino que gerou a interrupção
 * @param events recebe o evento que causou a interrupção
 */
void botoes_callback(uint gpio, uint32_t events)
{
    printf("Interrupcao");
    // Obtém o tempo atual em microssegundos
    uint32_t agora = to_us_since_boot(get_absolute_time());
    // Verifica se passou tempo suficiente desde o último evento
    if (agora - passado > 500000) // 500 ms de debouncing
    {
        passado  = agora;
            modo_gravacao();
    }
}

int main() {
    stdio_init_all();
    
    // 1. Inicializa os 3 pinos do LED RGB como saída
    gpio_init(LED_RED);   
    gpio_set_dir(LED_RED, GPIO_OUT);
    gpio_init(LED_BLUE);  
    gpio_set_dir(LED_BLUE, GPIO_OUT);
    gpio_init(LED_GREEN); 
    gpio_set_dir(LED_GREEN, GPIO_OUT);

    // Estado inicial: Azul (Sistema iniciando)
    gpio_put(LED_RED, 0); gpio_put(LED_GREEN, 0); gpio_put(LED_BLUE, 1);

    //Ativa o botão do joystick para o bootloader
    gpio_init(bot_joy);
    gpio_set_dir(bot_joy, GPIO_IN);
    gpio_set_irq_enabled_with_callback(bot_joy, GPIO_IRQ_EDGE_FALL, true, &botoes_callback);

    // Inicializa I2C
    i2c_init(I2C_PORT, 400 * 1000);
    gpio_set_function(I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA); gpio_pull_up(I2C_SCL);
    mpu6050_reset();

    // Inicializa o Modelo TFLM
    if (tflm_init_model() != 0) {
        printf("Falha no modelo!\n");
        gpio_put(LED_BLUE, 0); gpio_put(LED_RED, 1); // Erro: LED Vermelho fixo
        return -1;
    }

    printf("Monitoramento de Queda Iniciado...\n");

    int16_t raw_accel[3];
    float features[3];
    float scores[2];

    while (true) {
        mpu6050_read_accel(raw_accel);

        // Pré-processamento: Conversão para 'g' e Normalização
        for (int i = 0; i < 3; i++) {
            float acc_g = raw_accel[i] / 16384.0f; 
            features[i] = (acc_g - MEAN[i]) / STD[i];
        }

        // Inferência Local
        tflm_infer(features, scores);

        // --- Lógica de Decisão pelos LEDs ---
        if (scores[1] > 0.8f) { // Probabilidade de QUEDA (Classe 1)
            printf(">>> ALERTA: QUEDA! (%.2f)\n", scores[1]);
            gpio_put(LED_RED, 1);   // LIGADO
            gpio_put(LED_GREEN, 0); // DESLIGADO
            gpio_put(LED_BLUE, 0);  // DESLIGADO
        } else {
            // Estado NORMAL
            gpio_put(LED_RED, 0);
            gpio_put(LED_GREEN, 1); // LIGADO (Status Seguro)
            gpio_put(LED_BLUE, 0);
        }

        sleep_ms(100); 
    }
}
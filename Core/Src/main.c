#include "main.h"
#include "ai_platform.h"
#include "deep.h"
#include "deep_data.h"
#include <stdio.h>

/* -------------------------------------------------------------------------- */
/* External Data & Model Constants                                            */
/* -------------------------------------------------------------------------- */
extern const uint8_t test_image_data[];

#define AI_DEEP_DATA_INPUT_SIZE         (96 * 96 * 3)
#define AI_DEEP_DATA_OUTPUT_SIZE        1

/* Register-level LCD Definitions */
#define LCD_ADDR 0x4E
#define BL       0x08
#define EN       0x04
#define RS       0x01

/* -------------------------------------------------------------------------- */
/* Memory Alignment & Buffers                                                 */
/* -------------------------------------------------------------------------- */
AI_ALIGNED(4)
static uint8_t output_data[AI_DEEP_DATA_OUTPUT_SIZE];

AI_ALIGNED(4)
static ai_u8 activations[AI_DEEP_DATA_ACTIVATIONS_SIZE];

static ai_handle deep_model = AI_HANDLE_NULL;
static ai_buffer *ai_input;
static ai_buffer *ai_output;

/* -------------------------------------------------------------------------- */
/* I2C & LCD Driver Logic (Register Level)                                    */
/* -------------------------------------------------------------------------- */

void delay_ms(int ms) {
    for (int i = 0; i < ms * 4000; i++);
}

void I2C1_Init(void) {
    RCC->AHB1ENR |= (1 << 1);  // Enable GPIOB Clock
    RCC->APB1ENR |= (1 << 21); // Enable I2C1 Clock

    // Configure PB8 (SCL) and PB9 (SDA) as Alternate Function
    GPIOB->MODER &= ~((3<<16) | (3<<18));
    GPIOB->MODER |=  (2<<16) | (2<<18);

    // Set AF4 for I2C1
    GPIOB->AFR[1] |= (4<<0) | (4<<4);

    // Output open-drain, pull-up
    GPIOB->OTYPER |= (1<<8) | (1<<9);
    GPIOB->PUPDR  |= (1<<16) | (1<<18);

    // Reset I2C1
    I2C1->CR1 |= (1<<15);
    I2C1->CR1 &= ~(1<<15);

    I2C1->CR2 = 16;   // 16 MHz
    I2C1->CCR = 80;   // Standard Mode
    I2C1->TRISE = 17;
    I2C1->CR1 |= 1;   // Enable Peripheral
}

void I2C1_Write(uint8_t addr, uint8_t data) {
    I2C1->CR1 |= (1<<8);              // Start
    while (!(I2C1->SR1 & 1));

    I2C1->DR = addr;                  // Send Address
    while (!(I2C1->SR1 & (1<<1)));
    (void)I2C1->SR2;                  // Clear ADDR flag

    I2C1->DR = data;                  // Send Data
    while (!(I2C1->SR1 & (1<<7)));

    I2C1->CR1 |= (1<<9);              // Stop
}

void lcd_send_nibble(uint8_t data) {
    I2C1_Write(LCD_ADDR, data | EN | BL);
    delay_ms(2);
    I2C1_Write(LCD_ADDR, (data & ~EN) | BL);
    delay_ms(2);
}

void lcd_send_cmd(uint8_t cmd) {
    lcd_send_nibble(cmd & 0xF0);
    lcd_send_nibble((cmd << 4) & 0xF0);
}

void lcd_send_data(uint8_t data) {
    lcd_send_nibble((data & 0xF0) | RS);
    lcd_send_nibble(((data << 4) & 0xF0) | RS);
}

void lcd_init(void) {
    delay_ms(50);
    lcd_send_nibble(0x30); delay_ms(5);
    lcd_send_nibble(0x30); delay_ms(5);
    lcd_send_nibble(0x30); delay_ms(5);
    lcd_send_nibble(0x20); delay_ms(5);

    lcd_send_cmd(0x28); // 4-bit mode
    lcd_send_cmd(0x0C); // Display ON
    lcd_send_cmd(0x01); // Clear Display
    delay_ms(5);
}

void lcd_print(char *str) {
    while (*str) lcd_send_data(*str++);
}

/* -------------------------------------------------------------------------- */
/* System Initializers                                                        */
/* -------------------------------------------------------------------------- */

static void MX_GPIO_Init(void) {
    __HAL_RCC_GPIOG_CLK_ENABLE();
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin   = GPIO_PIN_13 | GPIO_PIN_14;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOG, &GPIO_InitStruct);
}

/* -------------------------------------------------------------------------- */
/* Main Application                                                           */
/* -------------------------------------------------------------------------- */

int main(void) {
    HAL_Init();
    // SystemClock_Config(); // Use your CubeMX generated clock if needed
    MX_GPIO_Init();
    I2C1_Init();
    lcd_init();

    lcd_print("System Ready...");
    delay_ms(1000);
    lcd_send_cmd(0x01);
    lcd_print("AI Processing...");

    /* ----------------- AI MODEL CREATION ----------------- */
    ai_error err = ai_deep_create(&deep_model, AI_DEEP_DATA_CONFIG);
    if (err.type != AI_ERROR_NONE) {
        Error_Handler();
    }

    const ai_network_params params = {
        .activations = {
            .format = AI_BUFFER_FORMAT_U8,
            .size = AI_DEEP_DATA_ACTIVATIONS_SIZE,
            .data = activations
        },
        .params = AI_DEEP_DATA_WEIGHTS(ai_deep_data_weights_get())
    };

    /* ----------------- AI INITIALIZATION ----------------- */
    if (!ai_deep_init(deep_model, &params)) {
        Error_Handler();
    }

    ai_input = ai_deep_inputs_get(deep_model, NULL);
    ai_output = ai_deep_outputs_get(deep_model, NULL);

    ai_input[0].data = (ai_handle)test_image_data;
    ai_output[0].data = output_data;

    /* ----------------- AI INFERENCE ----------------- */
    if (ai_deep_run(deep_model, ai_input, ai_output) != 1) {
        Error_Handler();
    }

    // Dequantize the output (assuming UINT8 quantization)
    float prediction = ((float)output_data[0]) * 0.00390625f;

    /* ----------------- OUTPUT RESULTS ----------------- */
    lcd_send_cmd(0x01); // Clear
    delay_ms(5);

    if (prediction > 0.5f) {
        // Real Face Detected
        HAL_GPIO_WritePin(GPIOG, GPIO_PIN_13, GPIO_PIN_SET);   // Green LED
        HAL_GPIO_WritePin(GPIOG, GPIO_PIN_14, GPIO_PIN_RESET);
        lcd_print("STATUS: REAL");
    } else {
        // Deepfake Detected
        HAL_GPIO_WritePin(GPIOG, GPIO_PIN_14, GPIO_PIN_SET);   // Red LED
        HAL_GPIO_WritePin(GPIOG, GPIO_PIN_13, GPIO_PIN_RESET);
        lcd_print("STATUS: FAKE");
    }


    while (1) {
        HAL_Delay(100);
    }
}

/* ----------------- Error Handler ----------------- */
void Error_Handler(void) {
    while (1) {
        HAL_GPIO_TogglePin(GPIOG, GPIO_PIN_13 | GPIO_PIN_14);
        HAL_Delay(200);
    }
}

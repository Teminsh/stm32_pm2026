#ifndef STM32F10X_MD
#define STM32F10X_MD
#endif
#include <stdint.h>
#include <stm32f10x.h>

volatile uint8_t current_digit = 0;

// задержка для сброса дисплея
void delay_us(uint32_t us) {
    __asm volatile (
        "push {r0}\r\n"
        "mov R0, %0\r\n"
        "_loop:\r\n"
        "cmp R0, #0\r\n"
        "beq _exit\r\n"
        "sub R0, R0, #1\r\n"
        "nop\r\n"
        "b _loop\r\n"
        "_exit:\r\n"
        "pop {r0}\r\n"
        :: "r" (9 * us)
        : "cc"
    );
}

// инициализация SPI1 и пинов для SSD1306
void SPI1_Init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN | RCC_APB2ENR_IOPAEN | RCC_APB2ENR_SPI1EN;

    GPIOA->CRL &= ~(GPIO_CRL_CNF1 | GPIO_CRL_MODE1);
    GPIOA->CRL |= GPIO_CRL_MODE1_0;

    GPIOA->CRL &= ~(GPIO_CRL_CNF2 | GPIO_CRL_MODE2);
    GPIOA->CRL |= GPIO_CRL_MODE2_0;

    GPIOA->CRL &= ~(GPIO_CRL_CNF4 | GPIO_CRL_MODE4);
    GPIOA->CRL |= GPIO_CRL_MODE4_0;

    GPIOA->CRL &= ~(GPIO_CRL_CNF5 | GPIO_CRL_MODE5);
    GPIOA->CRL |= GPIO_CRL_CNF5_1 | GPIO_CRL_MODE5;

    GPIOA->CRL &= ~(GPIO_CRL_CNF7 | GPIO_CRL_MODE7);
    GPIOA->CRL |= GPIO_CRL_CNF7_1 | GPIO_CRL_MODE7;

    GPIOA->ODR |= GPIO_ODR_ODR4 | GPIO_ODR_ODR2;

    SPI1->CR1 = SPI_CR1_CPOL | SPI_CR1_CPHA |
                SPI_CR1_MSTR | SPI_CR1_BR |
                SPI_CR1_SSM | SPI_CR1_SSI | SPI_CR1_SPE;
}

void SPI1_Write(uint8_t data) {
    while (!(SPI1->SR & SPI_SR_TXE));
    SPI1->DR = data;
    while (SPI1->SR & SPI_SR_BSY);
}

void display_cmd(uint8_t cmd) {
    GPIOA->ODR &= ~GPIO_ODR_ODR4;
    GPIOA->ODR &= ~GPIO_ODR_ODR1;
    SPI1_Write(cmd);
    GPIOA->ODR |= GPIO_ODR_ODR4;
}

void display_data(uint8_t data) {
    GPIOA->ODR &= ~GPIO_ODR_ODR4;
    GPIOA->ODR |= GPIO_ODR_ODR1;
    SPI1_Write(data);
    GPIOA->ODR |= GPIO_ODR_ODR4;
}

void SSD1306_Init(void) {
    GPIOA->ODR &= ~GPIO_ODR_ODR2;
    delay_us(10000);
    GPIOA->ODR |= GPIO_ODR_ODR2;
    delay_us(10000);

    display_cmd(0xAE);
    display_cmd(0x20);
    display_cmd(0x02);
    display_cmd(0x8D);
    display_cmd(0x14);
    display_cmd(0xAF);
}

void SSD1306_Clear(void) {
    for (uint8_t p = 0; p < 8; p++) {
        display_cmd(0xB0 | p);
        display_cmd(0x10);
        display_cmd(0x00);
        for (uint8_t col = 0; col < 128; col++) {
            display_data(0x00);
        }
    }
}

const uint8_t digits_font[10][5] = {
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, // 0
    {0x00, 0x42, 0x7F, 0x40, 0x00}, // 1
    {0x42, 0x61, 0x51, 0x49, 0x46}, // 2
    {0x21, 0x41, 0x45, 0x4B, 0x31}, // 3
    {0x18, 0x14, 0x12, 0x7F, 0x10}, // 4
    {0x27, 0x45, 0x45, 0x45, 0x39}, // 5
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 6
    {0x01, 0x71, 0x09, 0x05, 0x03}, // 7
    {0x36, 0x49, 0x49, 0x49, 0x36}, // 8
    {0x06, 0x49, 0x49, 0x29, 0x1E}  // 9
};

void DrawDigit(uint8_t num) {
    if (num > 9) num = 0;

    for (uint8_t page_offset = 0; page_offset < 4; page_offset++) {
        display_cmd(0xB0 | (2 + page_offset));
        display_cmd(0x10 | 0x03);
        display_cmd(0x00 | 0x06);

        for (uint8_t col = 0; col < 5; col++) {
            uint8_t src_byte = digits_font[num][col];
            uint8_t out_byte = 0;

            uint8_t bit0 = (src_byte >> (page_offset * 2)) & 0x01;
            uint8_t bit1 = (src_byte >> (page_offset * 2 + 1)) & 0x01;

            if (bit0) out_byte |= 0x0F;
            if (bit1) out_byte |= 0xF0;

            for (uint8_t rep = 0; rep < 4; rep++) {
                display_data(out_byte);
            }
        }
    }
}

// таймер TIM2 на период 1 секунда
void TIM2_Init(void) {
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    RCC->APB1RSTR |= RCC_APB1RSTR_TIM2RST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_TIM2RST;

    TIM2->PSC = 7199;
    TIM2->ARR = 9999;  // период переполнения ~1 секунда в симуляторе

    TIM2->DIER |= TIM_DIER_UIE;
    NVIC_ClearPendingIRQ(TIM2_IRQn);
    NVIC_EnableIRQ(TIM2_IRQn);

    TIM2->CR1 |= TIM_CR1_CEN;
}

void TIM2_IRQHandler(void) {
    if (TIM2->SR & TIM_SR_UIF) {
        TIM2->SR &= ~TIM_SR_UIF;

        current_digit = (current_digit + 1) % 10;
        DrawDigit(current_digit);
    }
}

int __attribute__((noreturn)) main(void) {
    SPI1_Init();
    SSD1306_Init();
    SSD1306_Clear();

    current_digit = 0;
    DrawDigit(current_digit);
    TIM2_Init();

    while (1) {
        __asm volatile ("nop");
    }
}
#include <stdint.h>
#include <stm32f10x.h>

// простая задержка в мкс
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

    // PA1 (DC), PA2 (RES), PA4 (CS) -> выход push-pull 10 МГц
    GPIOA->CRL &= ~(GPIO_CRL_CNF1 | GPIO_CRL_MODE1);
    GPIOA->CRL |= GPIO_CRL_MODE1_0;

    GPIOA->CRL &= ~(GPIO_CRL_CNF2 | GPIO_CRL_MODE2);
    GPIOA->CRL |= GPIO_CRL_MODE2_0;

    GPIOA->CRL &= ~(GPIO_CRL_CNF4 | GPIO_CRL_MODE4);
    GPIOA->CRL |= GPIO_CRL_MODE4_0;

    // PA5 (SCK) и PA7 (MOSI) -> альтернативная функция push-pull 50 МГц
    GPIOA->CRL &= ~(GPIO_CRL_CNF5 | GPIO_CRL_MODE5);
    GPIOA->CRL |= GPIO_CRL_CNF5_1 | GPIO_CRL_MODE5;

    GPIOA->CRL &= ~(GPIO_CRL_CNF7 | GPIO_CRL_MODE7);
    GPIOA->CRL |= GPIO_CRL_CNF7_1 | GPIO_CRL_MODE7;

    // CS=1, RES=1 по умолчанию
    GPIOA->ODR |= GPIO_ODR_ODR4 | GPIO_ODR_ODR2;

    // настройка SPI1: мастер, CPOL=1, CPHA=1, f/256, программный CS (SSM+SSI)
    SPI1->CR1 = SPI_CR1_CPOL | SPI_CR1_CPHA |
                SPI_CR1_MSTR | SPI_CR1_BR |
                SPI_CR1_SSM | SPI_CR1_SSI | SPI_CR1_SPE;
}

// отправка байта по SPI1
void SPI1_Write(uint8_t data) {
    while (!(SPI1->SR & SPI_SR_TXE));
    SPI1->DR = data;
    while (SPI1->SR & SPI_SR_BSY);
}

// чтение байта по SPI1
uint8_t SPI1_Read(void) {
    SPI1->DR = 0;
    while (!(SPI1->SR & SPI_SR_RXNE));
    return SPI1->DR;
}

// отправка команды в дисплей (DC = 0)
void display_cmd(uint8_t cmd) {
    GPIOA->ODR &= ~GPIO_ODR_ODR4; // CS = 0
    GPIOA->ODR &= ~GPIO_ODR_ODR1; // DC = 0
    SPI1_Write(cmd);
    GPIOA->ODR |= GPIO_ODR_ODR4;  // CS = 1
}

// отправка байта данных (пикселей) в дисплей (DC = 1)
void display_data(uint8_t data) {
    GPIOA->ODR &= ~GPIO_ODR_ODR4; // CS = 0
    GPIOA->ODR |= GPIO_ODR_ODR1;  // DC = 1
    SPI1_Write(data);
    GPIOA->ODR |= GPIO_ODR_ODR4;  // CS = 1
}

// сброс и запуск дисплея SSD1306
void SSD1306_Init(void) {
    // аппаратный сброс через PA2
    GPIOA->ODR &= ~GPIO_ODR_ODR2;
    delay_us(10000);
    GPIOA->ODR |= GPIO_ODR_ODR2;
    delay_us(10000);

    display_cmd(0xAE); // выключить дисплей на время настройки
    display_cmd(0x20); // режим адресации памяти
    display_cmd(0x00); // горизонтальный режим (Horizontal Addressing Mode)
    display_cmd(0x8D); // управление DC-DC преобразователем (Charge Pump)
    display_cmd(0x14); // включить Charge Pump (обязательно для свечения)
    display_cmd(0xAF); // включить дисплей
}

// отрисовка шахматной доски (клетки 8x8 пикселей)
void draw_chessboard(void) {
    // задаём область вывода на весь экран: столбцы 0..127, страницы 0..7
    display_cmd(0x21);
    display_cmd(0);
    display_cmd(127);

    display_cmd(0x22);
    display_cmd(0);
    display_cmd(7);

    for (uint8_t page = 0; page < 8; page++) {
        for (uint8_t col = 0; col < 128; col++) {
            uint8_t cell_x = col / 8;
            // чередуем белые (0xFF) и чёрные (0x00) клетки 8x8
            if ((page + cell_x) % 2 == 0) {
                display_data(0xFF);
            } else {
                display_data(0x00);
            }
        }
    }
}

int __attribute__((noreturn)) main(void) {
    SPI1_Init();
    SSD1306_Init();
    draw_chessboard();

    while (1) {
    }
}
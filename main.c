#include <stdint.h>
#include <stm32f10x.h>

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
    );
}

int __attribute__((noreturn)) main(void) {
    // тактирование AFIO, порта A (кнопки) и порта C (диод)
    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN;
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    RCC->APB2ENR |= RCC_APB2ENR_IOPCEN;

    // PC13 на выход push-pull, 10 ћ√ц
    GPIOC->CRH &= ~GPIO_CRH_CNF13;
    GPIOC->CRH |= GPIO_CRH_MODE13_0;

    // PA0 (кнопка A) и PA1 (кнопка B) на вход с подт€жкой
    GPIOA->CRL &= ~(GPIO_CRL_CNF0 | GPIO_CRL_MODE0);
    GPIOA->CRL |= GPIO_CRL_CNF0_1;

    GPIOA->CRL &= ~(GPIO_CRL_CNF1 | GPIO_CRL_MODE1);
    GPIOA->CRL |= GPIO_CRL_CNF1_1;

    GPIOA->ODR |= (1U << 0) | (1U << 1);

    // старт с 1 √ц -> полупериод 500 000 мкс
    // пределы: 64 √ц (7812 мкс) и 1/64 √ц (32 000 000 мкс)
    uint32_t half_period_us = 500000;
    const uint32_t min_half_period = 7812;
    const uint32_t max_half_period = 32000000;

    uint32_t elapsed_us = 0;
    uint8_t led_state = 0;

    while (1) {
        // кнопка A на PA0 -> ускор€ем мигание в 2 раза
        if (!(GPIOA->IDR & (1U << 0))) {
            delay_us(20000);
            if (!(GPIOA->IDR & (1U << 0))) {
                if (half_period_us > min_half_period) {
                    half_period_us /= 2;
                    if (half_period_us < min_half_period) {
                        half_period_us = min_half_period;
                    }
                    elapsed_us = 0;
                }
                while (!(GPIOA->IDR & (1U << 0))); // ждЄм пока отпуст€т
                delay_us(20000);
            }
        }

        // кнопка B на PA1 -> замедл€ем мигание в 2 раза
        if (!(GPIOA->IDR & (1U << 1))) {
            delay_us(20000);
            if (!(GPIOA->IDR & (1U << 1))) {
                if (half_period_us < max_half_period) {
                    half_period_us *= 2;
                    if (half_period_us > max_half_period) {
                        half_period_us = max_half_period;
                    }
                    elapsed_us = 0;
                }
                while (!(GPIOA->IDR & (1U << 1))); // ждЄм пока отпуст€т
                delay_us(20000);
            }
        }

        delay_us(1000);
        elapsed_us += 1000;

        if (elapsed_us >= half_period_us) {
            elapsed_us = 0;
            led_state = !led_state;
            if (led_state) {
                GPIOC->ODR &= ~(1U << 13);
            } else {
                GPIOC->ODR |= (1U << 13);
            }
        }
    }
}
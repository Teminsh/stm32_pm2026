#include <stdbool.h>
#include <stdint.h>
#include <stm32f10x.h>

#define LINE_CAPACITY 64U

// инициализаци€ USART1 на 1200 бод (PA9 = TX, PA10 = RX)
void UART_Init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN | RCC_APB2ENR_IOPAEN | RCC_APB2ENR_AFIOEN;

    // PA9 (TX) -> Alt function push-pull, 10 ћ√ц
    GPIOA->CRH &= ~(GPIO_CRH_CNF9 | GPIO_CRH_MODE9);
    GPIOA->CRH |= GPIO_CRH_CNF9_1 | GPIO_CRH_MODE9_0;

    // PA10 (RX) -> Input pull-up
    GPIOA->CRH &= ~(GPIO_CRH_CNF10 | GPIO_CRH_MODE10);
    GPIOA->CRH |= GPIO_CRH_CNF10_1;
    GPIOA->ODR |= GPIO_ODR_ODR10;

    // 72 000 000 / (16 * 1200) = 3750.0 (без погрешности)
    USART1->BRR = (3750 << 4);

    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
}

void UART_Write(uint8_t data) {
    while ((USART1->SR & USART_SR_TXE) == 0);
    USART1->DR = data;
}

uint8_t UART_Read(void) {
    // ждЄм готовности данных или сброса переполнени€
    while ((USART1->SR & (USART_SR_RXNE | USART_SR_ORE)) == 0);
    return (uint8_t)USART1->DR;
}

static void write_text(const char *text) {
    while (*text != '\0') {
        UART_Write((uint8_t)*text++);
    }
}

static void write_int(int32_t value) {
    char digits[12];
    unsigned count = 0;
    uint32_t uval;

    if (value < 0) {
        UART_Write('-');
        // безопасный перевод INT32_MIN в беззнаковый тип
        uval = (uint32_t)(-(value + 1)) + 1U;
    } else {
        uval = (uint32_t)value;
    }

    do {
        digits[count++] = (char)('0' + (uval % 10U));
        uval /= 10U;
    } while (uval != 0U);

    while (count != 0U) {
        UART_Write((uint8_t)digits[--count]);
    }
}

static const char *skip_spaces(const char *text) {
    while (*text == ' ' || *text == '\t') {
        ++text;
    }
    return text;
}

static bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

static bool read_number(const char **cursor, int32_t *value) {
    const char *p = skip_spaces(*cursor);
    bool negative = (*p == '-');
    if (*p == '+' || *p == '-') {
        ++p;
    }

    if (!is_digit(*p)) {
        return false;
    }

    int32_t num = 0;
    while (is_digit(*p)) {
        num = num * 10 + (*p++ - '0');
    }

    *value = negative ? -num : num;
    *cursor = skip_spaces(p);
    return true;
}

static void calculate(const char *expression) {
    int32_t left = 0, right = 0;
    if (!read_number(&expression, &left) || *expression == '\0') {
        write_text("Error: expected A + B, A - B, A * B or A / B\r\n");
        return;
    }

    char operation = *expression++;
    if (!read_number(&expression, &right) || *expression != '\0') {
        write_text("Error: expected A + B, A - B, A * B or A / B\r\n");
        return;
    }

    int32_t result = 0;
    switch (operation) {
    case '+':
        result = left + right;
        break;
    case '-':
        result = left - right;
        break;
    case '*':
        result = left * right;
        break;
    case '/':
        if (right == 0) {
            write_text("Error: division by zero\r\n");
            return;
        }
        result = left / right;
        break;
    default:
        write_text("Error: use +, -, * or /\r\n");
        return;
    }

    write_text("= ");
    write_int(result);
    write_text("\r\n");
}

int __attribute__((noreturn)) main(void) {
    char line[LINE_CAPACITY];
    unsigned length = 0;
    bool too_long = false;
    bool previous_cr = false;

    UART_Init();

    // небольша€ пауза и очистка приЄмника от стартового мусора
    for (volatile uint32_t i = 0; i < 100000; i++) {
        if (USART1->SR & (USART_SR_RXNE | USART_SR_ORE)) {
            (void)USART1->DR;
        }
    }

    write_text("UART calculator ready\r\n> ");

    for (;;) {
        uint8_t data = UART_Read();

        // игнорируем \n сразу после \r (дл€ режима Both NL & CR)
        if (data == '\n' && previous_cr) {
            previous_cr = false;
            continue;
        }
        previous_cr = (data == '\r');

        if (data == '\r' || data == '\n') {
            line[length] = '\0';
            if (too_long) {
                write_text("\r\nError: line is too long\r\n");
            } else if (*skip_spaces(line) != '\0') {
                write_text(line);
                write_text("\r\n");
                calculate(line);
            } else {
                write_text("\r\n");
            }
            length = 0;
            too_long = false;
            write_text("> ");
        } else if (!too_long && (data == 8U || data == 127U)) {
            if (length != 0U) {
                --length;
            }
        } else if (!too_long && ((data >= ' ' && data <= '~') || data == '\t')) {
            if (length == sizeof(line) - 1U) {
                too_long = true;
            } else {
                line[length++] = (data == '\t') ? ' ' : (char)data;
            }
        }
    }
}
#include <stdint.h>
#include <stm32f10x.h>

void delay(uint32_t ticks) {
    for (volatile uint32_t i = 0; i < ticks; i++) {
        __NOP();
    }
}

#define CS_PIN   (1U << 4)   // PA4
#define DC_PIN   (1U << 1)   // PB1
#define RST_PIN  (1U << 0)   // PB0

void gpio_init(void) {
    // Такт портов A и B
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN;

    // PA4 — CS, обычный выход
    GPIOA->CRL &= ~(0xFU << 16);
    GPIOA->CRL |=  (0x2U << 16);

    // PA5 и PA7 — SPI1 SCK и MOSI, AF Push-Pull
    GPIOA->CRL &= ~((0xFU << 20) | (0xFU << 28));
    GPIOA->CRL |=  ((0xBU << 20) | (0xBU << 28));

    // PB0 — RES, PB1 — DC
    GPIOB->CRL &= ~((0xFU << 0) | (0xFU << 4));
    GPIOB->CRL |=  ((0x2U << 0) | (0x2U << 4));

    // Начальное состояние управляющих сигналов дисплея
    GPIOA->BSRR = CS_PIN;
    GPIOB->BSRR = RST_PIN | DC_PIN;
}

void spi_init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;
    SPI1->CR1 = 0;
    // Режим Master
    SPI1->CR1 |= SPI_CR1_MSTR;
    // Программное управление CS
    SPI1->CR1 |= SPI_CR1_SSM | SPI_CR1_SSI;
    // Частота SPI: PCLK2 / 8
    SPI1->CR1 |= SPI_CR1_BR_2;
    // Включаем SPI1
    SPI1->CR1 |= SPI_CR1_SPE;
}

void spi_transfer(uint8_t data) {
    while (!(SPI1->SR & SPI_SR_TXE));
    SPI1->DR = data;
    while (!(SPI1->SR & SPI_SR_RXNE));
    (void)SPI1->DR;
    while (SPI1->SR & SPI_SR_BSY);
}

void ssd1306_command(uint8_t command) {
    GPIOA->BRR = CS_PIN;
    GPIOB->BRR = DC_PIN;
    spi_transfer(command);
    GPIOA->BSRR = CS_PIN;
}

void ssd1306_reset(void) {
    GPIOB->BRR = RST_PIN;
    delay(100000);
    GPIOB->BSRR = RST_PIN;
    delay(100000);
}

void ssd1306_init(void) {
    ssd1306_reset();
    ssd1306_command(0xAE); // Display OFF
    ssd1306_command(0xD5); // Clock divide
    ssd1306_command(0x80);
    ssd1306_command(0xA8); // Multiplex ratio
    ssd1306_command(0x3F); // 64 строки
    ssd1306_command(0xD3); // Display offset
    ssd1306_command(0x00);
    ssd1306_command(0x40); // Start line
    ssd1306_command(0x8D); // Charge pump
    ssd1306_command(0x14);
    ssd1306_command(0x20); // Addressing mode
    ssd1306_command(0x00); // Horizontal addressing
    ssd1306_command(0xA1); // Segment remap
    ssd1306_command(0xC8); // COM scan direction
    ssd1306_command(0xDA); // COM pins configuration
    ssd1306_command(0x12);
    ssd1306_command(0x81); // Contrast
    ssd1306_command(0x7F);
    ssd1306_command(0xD9); // Pre-charge period
    ssd1306_command(0xF1);
    ssd1306_command(0xDB); // VCOMH
    ssd1306_command(0x40);
    ssd1306_command(0xA4); // Display follows RAM
    ssd1306_command(0xA6); // Normal display
    ssd1306_command(0xAF); // Display ON
}

void ssd1306_set_position(void) {
    // Диапазон столбцов: 0–127
    ssd1306_command(0x21);
    ssd1306_command(0x00);
    ssd1306_command(0x7F);
    // Диапазон страниц: 0–7
    ssd1306_command(0x22);
    ssd1306_command(0x00);
    ssd1306_command(0x07);
}

uint8_t test_pixel(int x, int y) {
    // Рамка
    if (x == 2 || x == 125 || y == 2 || y == 61)
        return 1;
    // Крест
    if (x >= 12 && x <= 52 && y >= 12 && y <= 52) {
        int d1 = (x - 12) - (y - 12);
        int d2 = (x - 12) + (y - 52);
        if (d1 >= -1 && d1 <= 1)
            return 1;
        if (d2 >= -1 && d2 <= 1)
            return 1;
    }
    // Окружность
    int dx = x - 92;
    int dy = y - 32;
    int dist = dx * dx + dy * dy;
    if (dist >= 190 && dist <= 260)
        return 1;
    // Вертикальная и горизонтальная линии
    if (x == 92 && y >= 22 && y <= 42)
        return 1;
    if (y == 32 && x >= 82 && x <= 102)
        return 1;
    return 0;
}

void ssd1306_draw_test_image(void) {
    ssd1306_set_position();
    GPIOA->BRR = CS_PIN;
    GPIOB->BSRR = DC_PIN;
    for (int page = 0; page < 8; page++) {
        for (int x = 0; x < 128; x++) {
            uint8_t value = 0;
            for (int bit = 0; bit < 8; bit++) {
                int y = page * 8 + bit;
                if (test_pixel(x, y)) {
                    value |= (1U << bit);
                }
            }
            spi_transfer(value);
        }
    }
    GPIOA->BSRR = CS_PIN;
}

int __attribute__((noreturn)) main(void) {
    gpio_init();
    spi_init();

    // Инициализация и вывод изображения на OLED
    delay(500000);
    ssd1306_init();
    ssd1306_draw_test_image();

    while (1) {
        
    }
}
#include <stdint.h>
#include <stm32f10x.h>

void delay_ms(volatile uint32_t ms) {
    volatile uint32_t count = ms * 8000;
    while (count--) {
        __NOP();
    }
}

// БИБЛИОТЕКА SPI1
void SPI1_Init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;

    GPIOA->CRL &= ~((0xF << (5 * 4)) | (0xF << (7 * 4)));
    GPIOA->CRL |= ((0xB << (5 * 4)) | (0xB << (7 * 4)));

    GPIOA->CRL &= ~((0xF << (0 * 4)) | (0xF << (1 * 4)) | (0xF << (4 * 4)));
    GPIOA->CRL |= ((0x3 << (0 * 4)) | (0x3 << (1 * 4)) | (0x3 << (4 * 4)));

    GPIOA->ODR |= (GPIO_ODR_ODR4 | GPIO_ODR_ODR1 | GPIO_ODR_ODR0);

    // Конфигурирование SPI1
    SPI1->CR1 = 0;
    SPI1->CR1 |= SPI_CR1_CPOL |
                 SPI_CR1_CPHA |
                 SPI_CR1_MSTR |
                 SPI_CR1_BR_0 | SPI_CR1_BR_1 | SPI_CR1_BR_2 |
                 SPI_CR1_SSM |
                 SPI_CR1_SSI |
                 SPI_CR1_SPE;
}

void SPI1_Write(uint8_t data) {
    while (!(SPI1->SR & SPI_SR_TXE));
    SPI1->DR = data;
}

uint8_t SPI1_Read(void) {
    SPI1->DR = 0x00;
    while (!(SPI1->SR & SPI_SR_RXNE));
    return SPI1->DR;
}

// УПРАВЛЕНИЕ ДИСПЛЕЕМ SSD1306
void SSD1306_WriteCommand(uint8_t cmd) {
    GPIOA->ODR &= ~GPIO_ODR_ODR4;
    GPIOA->ODR &= ~GPIO_ODR_ODR1;
    delay_ms(1);
    SPI1_Write(cmd);
    GPIOA->ODR |= GPIO_ODR_ODR4;
}

void SSD1306_WriteData(uint8_t data) {
    GPIOA->ODR &= ~GPIO_ODR_ODR4;
    GPIOA->ODR |= GPIO_ODR_ODR1;
    delay_ms(1);
    SPI1_Write(data);
    GPIOA->ODR |= GPIO_ODR_ODR4;
}

void SSD1306_Init(void) {
    // Аппаратный сброс
    GPIOA->ODR &= ~GPIO_ODR_ODR0;
    delay_ms(10);
    GPIOA->ODR |= GPIO_ODR_ODR0;
    delay_ms(50);

    // Последовательность инициализации SSD1306
    SSD1306_WriteCommand(0xAE); // Display OFF
    SSD1306_WriteCommand(0xD5); SSD1306_WriteCommand(0x80); // Set clock divide ratio
    SSD1306_WriteCommand(0xA8); SSD1306_WriteCommand(0x3F); // Set multiplex ratio (64)
    SSD1306_WriteCommand(0xD3); SSD1306_WriteCommand(0x00); // Set display offset
    SSD1306_WriteCommand(0x40); // Set display start line
    SSD1306_WriteCommand(0x8D); SSD1306_WriteCommand(0x14); // Enable charge pump
    SSD1306_WriteCommand(0x20); SSD1306_WriteCommand(0x00); // Horizontal addressing mode (ВАЖНО для шахматной доски!)
    SSD1306_WriteCommand(0xA1); // Segment remap (column 127 mapped to SEG0)
    SSD1306_WriteCommand(0xC8); // COM output scan direction (remapped)
    SSD1306_WriteCommand(0xDA); SSD1306_WriteCommand(0x12); // Set COM pins hardware configuration
    SSD1306_WriteCommand(0x81); SSD1306_WriteCommand(0xCF); // Set contrast control
    SSD1306_WriteCommand(0xD9); SSD1306_WriteCommand(0xF1); // Set pre-charge period
    SSD1306_WriteCommand(0xDB); SSD1306_WriteCommand(0x40); // Set VCOMH deselect level
    SSD1306_WriteCommand(0xA4); // Display all on resume
    SSD1306_WriteCommand(0xA6); // Normal display (not inverted)
    SSD1306_WriteCommand(0xAF); // Display ON
}

// ОТРИСОВКА ШАХМАТНОЙ ДОСКИ
void SSD1306_DrawChessboard(void) {
    SSD1306_WriteCommand(0x21); // Set Column Address
    SSD1306_WriteCommand(0x00); // Start: 0
    SSD1306_WriteCommand(0x7F); // End: 127

    SSD1306_WriteCommand(0x22); // Set Page Address
    SSD1306_WriteCommand(0x00); // Start: 0
    SSD1306_WriteCommand(0x07); // End: 7


    for (uint8_t page = 0; page < 8; page++) {
        for (uint8_t col = 0; col < 128; col++) {
            uint8_t block_x = col / 8;
            uint8_t block_y = page;

            if ((block_x + block_y) % 2 == 0) {
                SSD1306_WriteData(0xFF);
            } else {
                SSD1306_WriteData(0x00);
            }
        }
    }
}

int __attribute__((noreturn)) main(void) {
    SPI1_Init();
    SSD1306_Init();
    
    SSD1306_DrawChessboard();

    while (1) {
        __NOP();
    }
}

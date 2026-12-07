#include <stm32f10x.h>
#include <stdint.h>

/* ---------- Макросы пинов ---------- */
#define OLED_CS_PORT   GPIOA
#define OLED_DC_PORT   GPIOB
#define OLED_RST_PORT  GPIOB

#define OLED_CS_BIT    4   // PA4
#define OLED_DC_BIT    1   // PB1
#define OLED_RST_BIT   0   // PB0

/* ---------- Простая задержка ---------- */
static void wait_cycles(uint32_t n) {
    while (n-- > 0) {
        __NOP();
    }
}

/* ---------- Управление линиями OLED ---------- */
static inline void cs_low(void)  { OLED_CS_PORT->BRR  = (1U << OLED_CS_BIT);  }
static inline void cs_high(void) { OLED_CS_PORT->BSRR = (1U << OLED_CS_BIT);  }
static inline void dc_cmd(void)  { OLED_DC_PORT->BRR  = (1U << OLED_DC_BIT);  }
static inline void dc_data(void) { OLED_DC_PORT->BSRR = (1U << OLED_DC_BIT);  }
static inline void rst_low(void) { OLED_RST_PORT->BRR  = (1U << OLED_RST_BIT); }
static inline void rst_high(void){ OLED_RST_PORT->BSRR = (1U << OLED_RST_BIT); }

/* ---------- Инициализация GPIO ---------- */
static void hw_gpio_setup(void) {
    /* Тактирование портов A и B */
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN;

    /* PA4 (CS)  — обычный push-pull выход, 2 МГц */
    GPIOA->CRL &= ~(GPIO_CRL_CNF4 | GPIO_CRL_MODE4);
    GPIOA->CRL |=  GPIO_CRL_MODE4_1;

    /* PA5 (SCK), PA7 (MOSI) — альтернативная функция, push-pull, 2 МГц */
    GPIOA->CRL &= ~(GPIO_CRL_CNF5 | GPIO_CRL_MODE5 |
                    GPIO_CRL_CNF7 | GPIO_CRL_MODE7);
    GPIOA->CRL |=  (GPIO_CRL_CNF5_1 | GPIO_CRL_MODE5_0 |
                    GPIO_CRL_CNF7_1 | GPIO_CRL_MODE7_0);

    /* PB0 (RST), PB1 (DC) — обычные push-pull выходы, 2 МГц */
    GPIOB->CRL &= ~(GPIO_CRL_CNF0 | GPIO_CRL_MODE0 |
                    GPIO_CRL_CNF1 | GPIO_CRL_MODE1);
    GPIOB->CRL |=  (GPIO_CRL_MODE0_1 | GPIO_CRL_MODE1_1);

    /* Исходные уровни: CS=1, RST=1, DC=1 */
    cs_high();
    rst_high();
    dc_data();
}

/* ---------- Инициализация SPI1 ---------- */
static void hw_spi_setup(void) {
    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;

    SPI1->CR1 = 0;
    SPI1->CR1 |= SPI_CR1_MSTR;          /* мастер */
    SPI1->CR1 |= SPI_CR1_SSM | SPI_CR1_SSI; /* софт CS */
    SPI1->CR1 |= SPI_CR1_BR_2;                 /* fPCLK/8 */
    SPI1->CR1 |= SPI_CR1_SPE;           /* включить SPI */
}

/* ---------- Обмен по SPI ---------- */
static void spi_send_byte(uint8_t byte) {
    while ((SPI1->SR & SPI_SR_TXE) == 0) { /* ждём места в TX */ }
    SPI1->DR = byte;
    while ((SPI1->SR & SPI_SR_RXNE) == 0) { /* ждём приёма */ }
    (void)SPI1->DR;                       /* очищаем RX */
    while (SPI1->SR & SPI_SR_BSY)   { /* ждём окончания */ }
}

/* ---------- Команды и данные для SSD1306 ---------- */
static void oled_send_cmd(uint8_t cmd) {
    cs_low();
    dc_cmd();
    spi_send_byte(cmd);
    cs_high();
}

static void oled_send_data_byte(uint8_t data) {
    cs_low();
    dc_data();
    spi_send_byte(data);
    cs_high();
}

static void oled_hw_reset(void) {
    rst_low();
    wait_cycles(100000);
    rst_high();
    wait_cycles(100000);
}

static void oled_init_controller(void) {
    oled_hw_reset();

    oled_send_cmd(0xAE); /* выключить дисплей */
    oled_send_cmd(0xD5); oled_send_cmd(0x80); /* частота генератора */
    oled_send_cmd(0xA8); oled_send_cmd(0x3F); /* мультиплекс 1/64 */
    oled_send_cmd(0xD3); oled_send_cmd(0x00); /* сдвиг дисплея */
    oled_send_cmd(0x40);                       /* стартовая строка */
    oled_send_cmd(0x8D); oled_send_cmd(0x14); /* charge pump вкл. */
    oled_send_cmd(0x20); oled_send_cmd(0x00); /* горизонтальная адресация */
    oled_send_cmd(0xA1);                       /* сегмент RE MAP */
    oled_send_cmd(0xC8);                       /* COM scan direction */
    oled_send_cmd(0xDA); oled_send_cmd(0x12); /* COM пины */
    oled_send_cmd(0x81); oled_send_cmd(0x7F); /* контраст */
    oled_send_cmd(0xD9); oled_send_cmd(0xF1); /* pre-charge */
    oled_send_cmd(0xDB); oled_send_cmd(0x40); /* VCOMH */
    oled_send_cmd(0xA4);                       /* вывод из RAM */
    oled_send_cmd(0xA6);                       /* нормальная инверсия */
    oled_send_cmd(0xAF);                       /* включить дисплей */
}

/* ---------- Установка окна вывода на весь экран ---------- */
static void oled_set_full_window(void) {
    oled_send_cmd(0x21); /* установка колонок */
    oled_send_cmd(0x00);
    oled_send_cmd(0x7F);
    oled_send_cmd(0x22); /* установка страниц */
    oled_send_cmd(0x00);
    oled_send_cmd(0x07);
}

/* ---------- Логика тестового изображения ---------- */

/* Возвращает 1, если пиксель (x,y) нужно зажечь */
static uint8_t picture_pixel(int x, int y) {
    /* Рамка по периметру */
    if (x == 2 || x == 125 || y == 2 || y == 61)
        return 1;

    /* Левая часть: две диагонали в квадрате 12..52 */
    if (x >= 12 && x <= 52 && y >= 12 && y <= 52) {
        int dx = x - 12;
        int dy = y - 12;
        /* диагональ \ */
        if (dx - dy >= -1 && dx - dy <= 1)
            return 1;
        /* диагональ / */
        if (dx + (52 - 12 - dy) >= -1 && dx + (52 - 12 - dy) <= 1)
            return 1;
    }

    /* Правая часть: кольцо вокруг точки (92, 32) */
    int rx = x - 92;
    int ry = y - 32;
    int r2 = rx * rx + ry * ry;
    if (r2 >= 190 && r2 <= 260)
        return 1;

    /* Крест внутри кольца */
    if (x == 92 && y >= 22 && y <= 42)
        return 1;
    if (y == 32 && x >= 82 && x <= 102)
        return 1;

    return 0;
}

/* ---------- Вывод тестового изображения ---------- */
static void oled_draw_test_picture(void) {
    oled_set_full_window();

    cs_low();
    dc_data();

    for (int page = 0; page < 8; ++page) {
        for (int col = 0; col < 128; ++col) {
            uint8_t column_byte = 0;
            for (int bit = 0; bit < 8; ++bit) {
                int row = page * 8 + bit;
                if (picture_pixel(col, row)) {
                    column_byte |= (uint8_t)(1U << bit);
                }
            }
            spi_send_byte(column_byte);
        }
    }

    cs_high();
}

/* ---------- Точка входа ---------- */
int __attribute__((noreturn)) main(void) {
    hw_gpio_setup();
    hw_spi_setup();

    wait_cycles(500000);
    oled_init_controller();
    oled_draw_test_picture();

    while (1) {
        /* Дисплей статически показывает тестовую картинку */
    }
}
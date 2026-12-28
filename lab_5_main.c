#include "hardw.h"
#include "LCD/text.h"

/* Set to 1 to run the Dec word check from steps 11 and 12. */
#ifndef LAB2_SEND_WORDS
#define LAB2_SEND_WORDS 0
#endif

#define SYSTICK_MASK 0x00FFFFFFUL
#define KEY_DEBOUNCE_TICKS (F_CLK / 50U)
#define DATE_TIME_LENGTH (sizeof("00:00, 00.00.0000") - 1U)

/* Keil Watch 1 reads this buffer while the program is running. */
volatile char rx_data[DATE_TIME_LENGTH + 1U];

#if LAB2_SEND_WORDS
#define WORD_COUNT 65536UL
static uint32_t next_word = WORD_COUNT;
#else
static const char students_latin[] =
    "Tsybochkin V.V., Evelina F.A., PR-251\r\n";

/* The hexadecimal bytes preserve Windows-1251 in any source encoding. */
static const char students_cyrillic[] =
    "\xD6\xFB\xE1\xEE\xF7\xEA\xE8\xED \xC2.\xC2., "
    "\xD4\xF0\xEE\xEB\xEE\xE2\xE0 \xDD.\xC0., "
    "\xCF\xD0-251\r\n";
#endif

typedef struct {
    uint32_t changed_at;
    uint8_t raw_pressed;
    uint8_t stable_pressed;
} ButtonState;

static uint8_t button_pressed(ButtonState *button, uint32_t now, uint8_t pressed)
{
    if (pressed != button->raw_pressed) {
        button->raw_pressed = pressed;
        button->changed_at = now;
    }

    if (button->raw_pressed != button->stable_pressed &&
        ((button->changed_at - now) & SYSTICK_MASK) >= KEY_DEBOUNCE_TICKS) {
        button->stable_pressed = button->raw_pressed;
        return button->stable_pressed;
    }

    return 0;
}

static void receive_uart(uint8_t echo)
{
    static uint32_t length;
    int32_t value;

    while ((value = uart_read()) >= 0) {
        char byte = (char)value;

        if (byte == '\r' || byte == '\n') {
            length = 0;
        } else {
            /* PORTII-CDD String Mode can send a full date without CR/LF. */
            if (length == DATE_TIME_LENGTH) {
                length = 0;
            }
            rx_data[length++] = byte;
            rx_data[length] = '\0';
        }

        if (echo) {
            uart_senddata(&byte, 1);
        }
    }
}

int main(void)
{
    ButtonState key1 = {0};
    ButtonState select = {0};
    static const char select_data[] = {1, 2, 3, 4, 5};

    hardw_init();
    LCD_CLS();
    LCD_PUTS(0, LineMessage1, (uint8_t *)"        UART");
    for (uint32_t pin = LED1_PIN; pin <= LED8_PIN; pin <<= 1) {
        LED_PORT->SETTX = pin;
        PAUSE_SYSTICK(F_CLK / 20U);
    }
    for (uint32_t pin = LED1_PIN; pin <= LED8_PIN; pin <<= 1) {
        LED_PORT->CLRTX = pin;
        PAUSE_SYSTICK(F_CLK / 20U);
    }

    for (;;) {
        uint32_t now = SysTick->VAL;
        uint8_t select_down = PORT_ReadInputDataBit(KEYS_PORT, SEL_PIN) == RESET;
        uint8_t send_select = button_pressed(&select, now, select_down);
        uint8_t key1_down = PORT_ReadInputDataBit(KEYS_PORT, KEY1_PIN) == RESET;
        uint8_t send_key1 = button_pressed(&key1, now, key1_down);
        uint32_t leds = 0;

        if (select_down) {
            leds |= LED1_PIN;
        }
        if (PORT_ReadInputDataBit(KEYS_PORT, KEY2_PIN) == RESET) {
            leds |= LED2_PIN;
        }
        if (PORT_ReadInputDataBit(KEYS_PORT, KEY3_PIN) == RESET) {
            leds |= LED3_PIN;
        }
        if (PORT_ReadInputDataBit(KEYS_PORT, KEY4_PIN) == RESET) {
            leds |= LED4_PIN;
        }
        LED_PORT->SETTX = leds;
        LED_PORT->CLRTX = (LED1_PIN | LED2_PIN | LED3_PIN | LED4_PIN) & ~leds;

#if LAB2_SEND_WORDS
        if (send_key1 && next_word == WORD_COUNT) {
            next_word = 0;
        }

        if (next_word < WORD_COUNT) {
            char word[] = {
                (char)(next_word & 0xFFU),
                (char)(next_word >> 8)
            };
            /* Keep the binary stream aligned while still receiving bytes. */
            receive_uart(0);
            uart_senddata(word, sizeof(word));
            ++next_word;
            continue;
        }
#else
        if (send_key1) {
            uart_sendtext(students_latin);
            uart_sendtext(students_cyrillic);
        }
#endif

        receive_uart(1);
        if (send_select) {
            uart_senddata(select_data, sizeof(select_data));
        }
    }
}

void TIMER1_IRQHandler(void)
{
    TIMER_ClearFlag(MDR_TIMER1, TIMER_STATUS_CNT_ZERO);
}

/*
 * Bare-Metal Mini-OS Mobile Phone Simulator
 * ATmega328P + SSD1306 I2C OLED + 4x4 Matrix Keypad
 * Single File Implementation
 */

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <avr/interrupt.h>
#include <avr/sleep.h>
#include <util/delay.h>
#include <string.h>
#include <stdlib.h>

// ============================================
// HARDWARE DEFINITIONS
// ============================================

// I2C Definitions
#define SCL_PORT PORTC
#define SCL_DDR DDRC
#define SCL_PIN PC5
#define SDA_PORT PORTC
#define SDA_DDR DDRC
#define SDA_PIN PC4

// Keypad Definitions
#define KEYPAD_PORT PORTD
#define KEYPAD_DDR DDRD
#define KEYPAD_PIN PIND
#define ROW1 PD0
#define ROW2 PD1
#define ROW3 PD2
#define ROW4 PD3
#define COL1 PD4
#define COL2 PD5
#define COL3 PD6
#define COL4 PD7

// OLED Definitions
#define OLED_ADDR 0x3C
#define OLED_WIDTH 128
#define OLED_HEIGHT 64
#define OLED_PAGES 8
#define FRAMEBUFFER_SIZE 1024

// ============================================
// APPLICATION STATE MACHINE
// ============================================

typedef enum {
    STATE_HOME,
    STATE_DIAL,
    STATE_SMS_NUMBER,
    STATE_SMS_COMPOSE,
    STATE_SMS_SENDING,
    STATE_SMS_SENT,
    STATE_FILE_MANAGER
} AppState;

// ============================================
// GLOBAL VARIABLES
// ============================================

// Framebuffer
static uint8_t framebuffer[FRAMEBUFFER_SIZE];

// Application state
static AppState current_state = STATE_HOME;

// Dial app
static char dial_number[16] = "";
static uint8_t dial_index = 0;

// SMS app
static char sms_number[16] = "";
static uint8_t sms_number_index = 0;
static char sms_message[64] = "";
static uint8_t sms_message_index = 0;

// Animation
static uint8_t envelope_x = 0;
static uint8_t animation_counter = 0;
static uint16_t system_tick = 0;

// System
static uint8_t battery_level = 85;
static uint8_t hours = 12;
static uint8_t minutes = 30;

// ============================================
// FONT AND BITMAP DATA (PROGMEM)
// ============================================

// 5x7 Font (ASCII 32-127)
const uint8_t font_5x7[][5] PROGMEM = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, // 32 space
    {0x00, 0x00, 0x5F, 0x00, 0x00}, // 33 !
    {0x00, 0x07, 0x00, 0x07, 0x00}, // 34 "
    {0x14, 0x7F, 0x14, 0x7F, 0x14}, // 35 #
    {0x24, 0x2A, 0x7F, 0x2A, 0x12}, // 36 $
    {0x23, 0x13, 0x08, 0x64, 0x62}, // 37 %
    {0x36, 0x49, 0x55, 0x22, 0x50}, // 38 &
    {0x00, 0x05, 0x03, 0x00, 0x00}, // 39 '
    {0x00, 0x1C, 0x22, 0x41, 0x00}, // 40 (
    {0x00, 0x41, 0x22, 0x1C, 0x00}, // 41 )
    {0x14, 0x08, 0x3E, 0x08, 0x14}, // 42 *
    {0x08, 0x08, 0x3E, 0x08, 0x08}, // 43 +
    {0x00, 0x50, 0x30, 0x00, 0x00}, // 44 ,
    {0x08, 0x08, 0x08, 0x08, 0x08}, // 45 -
    {0x00, 0x60, 0x60, 0x00, 0x00}, // 46 .
    {0x20, 0x10, 0x08, 0x04, 0x02}, // 47 /
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, // 48 0
    {0x00, 0x42, 0x7F, 0x40, 0x00}, // 49 1
    {0x42, 0x61, 0x51, 0x49, 0x46}, // 50 2
    {0x21, 0x41, 0x45, 0x4B, 0x31}, // 51 3
    {0x18, 0x14, 0x12, 0x7F, 0x10}, // 52 4
    {0x27, 0x45, 0x45, 0x45, 0x39}, // 53 5
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 54 6
    {0x01, 0x71, 0x09, 0x05, 0x03}, // 55 7
    {0x36, 0x49, 0x49, 0x49, 0x36}, // 56 8
    {0x06, 0x49, 0x49, 0x29, 0x1E}, // 57 9
    {0x00, 0x36, 0x36, 0x00, 0x00}, // 58 :
    {0x00, 0x56, 0x36, 0x00, 0x00}, // 59 ;
    {0x08, 0x14, 0x22, 0x41, 0x00}, // 60 <
    {0x14, 0x14, 0x14, 0x14, 0x14}, // 61 =
    {0x00, 0x41, 0x22, 0x14, 0x08}, // 62 >
    {0x02, 0x01, 0x51, 0x09, 0x06}, // 63 ?
    {0x32, 0x49, 0x79, 0x41, 0x3E}, // 64 @
    {0x7E, 0x11, 0x11, 0x11, 0x7E}, // 65 A
    {0x7F, 0x49, 0x49, 0x49, 0x36}, // 66 B
    {0x3E, 0x41, 0x41, 0x41, 0x22}, // 67 C
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, // 68 D
    {0x7F, 0x49, 0x49, 0x49, 0x41}, // 69 E
    {0x7F, 0x09, 0x09, 0x09, 0x01}, // 70 F
    {0x3E, 0x41, 0x49, 0x49, 0x7A}, // 71 G
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, // 72 H
    {0x00, 0x41, 0x7F, 0x41, 0x00}, // 73 I
    {0x20, 0x40, 0x41, 0x3F, 0x01}, // 74 J
    {0x7F, 0x08, 0x14, 0x22, 0x41}, // 75 K
    {0x7F, 0x40, 0x40, 0x40, 0x40}, // 76 L
    {0x7F, 0x02, 0x0C, 0x02, 0x7F}, // 77 M
    {0x7F, 0x04, 0x08, 0x10, 0x7F}, // 78 N
    {0x3E, 0x41, 0x41, 0x41, 0x3E}, // 79 O
    {0x7F, 0x09, 0x09, 0x09, 0x06}, // 80 P
    {0x3E, 0x41, 0x51, 0x21, 0x5E}, // 81 Q
    {0x7F, 0x09, 0x19, 0x29, 0x46}, // 82 R
    {0x46, 0x49, 0x49, 0x49, 0x31}, // 83 S
    {0x01, 0x01, 0x7F, 0x01, 0x01}, // 84 T
    {0x3F, 0x40, 0x40, 0x40, 0x3F}, // 85 U
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, // 86 V
    {0x3F, 0x40, 0x38, 0x40, 0x3F}, // 87 W
    {0x63, 0x14, 0x08, 0x14, 0x63}, // 88 X
    {0x07, 0x08, 0x70, 0x08, 0x07}, // 89 Y
    {0x61, 0x51, 0x49, 0x45, 0x43}, // 90 Z
    {0x00, 0x7F, 0x41, 0x41, 0x00}, // 91 [
    {0x02, 0x04, 0x08, 0x10, 0x20}, // 92 backslash
    {0x00, 0x41, 0x41, 0x7F, 0x00}, // 93 ]
    {0x04, 0x02, 0x01, 0x02, 0x04}, // 94 ^
    {0x40, 0x40, 0x40, 0x40, 0x40}, // 95 _
    {0x00, 0x01, 0x02, 0x04, 0x00}, // 96 `
    {0x20, 0x54, 0x54, 0x54, 0x78}, // 97 a
    {0x7F, 0x48, 0x44, 0x44, 0x38}, // 98 b
    {0x38, 0x44, 0x44, 0x44, 0x20}, // 99 c
    {0x38, 0x44, 0x44, 0x48, 0x7F}, // 100 d
    {0x38, 0x54, 0x54, 0x54, 0x18}, // 101 e
    {0x08, 0x7E, 0x09, 0x01, 0x02}, // 102 f
    {0x0C, 0x52, 0x52, 0x52, 0x3E}, // 103 g
    {0x7F, 0x08, 0x04, 0x04, 0x78}, // 104 h
    {0x00, 0x44, 0x7D, 0x40, 0x00}, // 105 i
    {0x20, 0x40, 0x44, 0x3D, 0x00}, // 106 j
    {0x7F, 0x10, 0x28, 0x44, 0x00}, // 107 k
    {0x00, 0x41, 0x7F, 0x40, 0x00}, // 108 l
    {0x7C, 0x04, 0x18, 0x04, 0x78}, // 109 m
    {0x7C, 0x08, 0x04, 0x04, 0x78}, // 110 n
    {0x38, 0x44, 0x44, 0x44, 0x38}, // 111 o
    {0x7C, 0x14, 0x14, 0x14, 0x08}, // 112 p
    {0x08, 0x14, 0x14, 0x18, 0x7C}, // 113 q
    {0x7C, 0x08, 0x04, 0x04, 0x08}, // 114 r
    {0x48, 0x54, 0x54, 0x54, 0x20}, // 115 s
    {0x04, 0x3F, 0x44, 0x40, 0x20}, // 116 t
    {0x3C, 0x40, 0x40, 0x20, 0x7C}, // 117 u
    {0x1C, 0x20, 0x40, 0x20, 0x1C}, // 118 v
    {0x3C, 0x40, 0x30, 0x40, 0x3C}, // 119 w
    {0x44, 0x28, 0x10, 0x28, 0x44}, // 120 x
    {0x0C, 0x50, 0x50, 0x50, 0x3C}, // 121 y
    {0x44, 0x64, 0x54, 0x4C, 0x44}, // 122 z
    {0x00, 0x08, 0x36, 0x41, 0x00}, // 123 {
    {0x00, 0x00, 0x7F, 0x00, 0x00}, // 124 |
    {0x00, 0x41, 0x36, 0x08, 0x00}, // 125 }
    {0x10, 0x08, 0x08, 0x10, 0x08}, // 126 ~
    {0x00, 0x00, 0x00, 0x00, 0x00}  // 127 DEL
};

// Bitmaps stored in PROGMEM
const uint8_t battery_icon[] PROGMEM = {
    0x7E, 0x42, 0x42, 0x42, 0x42, 0x42, 0x42, 0x7E
};

const uint8_t envelope_icon[] PROGMEM = {
    0xFF, 0x81, 0xBD, 0xA5, 0xBD, 0x81, 0xFF, 0x00
};

const uint8_t tower_icon[] PROGMEM = {
    0x08, 0x1C, 0x3E, 0x7F, 0x08, 0x08, 0x08, 0x3E
};

// Pre-defined SMS messages
const char* const preset_messages[] PROGMEM = {
    "HELLO",
    "OK",
    "ON MY WAY",
    "CALL ME",
    "THANK YOU",
    "GOODBYE"
};

// ============================================
// FUNCTION PROTOTYPES
// ============================================

// Hardware drivers
void hardware_init(void);
void i2c_init(void);
void i2c_start(void);
void i2c_stop(void);
void i2c_write_byte(uint8_t data);
void oled_init(void);
void oled_send_command(uint8_t cmd);
void oled_send_data(uint8_t data);
void oled_clear(void);
void oled_update(void);
void oled_draw_pixel(uint8_t x, uint8_t y, uint8_t color);
void oled_draw_char(uint8_t x, uint8_t page, char c);
void oled_draw_string(uint8_t x, uint8_t page, const char *str);
void oled_draw_bitmap(uint8_t x, uint8_t y, const uint8_t *bitmap, uint8_t width, uint8_t height);
char keypad_scan(void);
char keypad_get_key(void);

// Timer
void timer_init(void);

// Rendering functions
void render_home(void);
void render_dial(void);
void render_sms_number(void);
void render_sms_compose(void);
void render_sms_sending(void);
void render_sms_sent(void);
void render_file_manager(void);
void render_status_bar(void);

// Key handlers
void handle_keypad(void);
void handle_home_key(char key);
void handle_dial_key(char key);
void handle_sms_number_key(char key);
void handle_sms_compose_key(char key);

// Animation
void update_animation(void);

// Utility
void draw_line(int x0, int y0, int x1, int y1, uint8_t color);
void draw_rect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, uint8_t color);

// ============================================
// HARDWARE DRIVER IMPLEMENTATION
// ============================================

void hardware_init(void) {
    // Initialize I2C
    i2c_init();
    
    // Initialize OLED
    oled_init();
    oled_clear();
    oled_update();
    
    // Initialize Keypad - Rows as outputs, Columns as inputs with pull-ups
    KEYPAD_DDR = 0x0F;  // Set lower 4 bits as outputs (rows)
    KEYPAD_PORT = 0xF0; // Set upper 4 bits as inputs with pull-ups (columns)
}

// ============================================
// I2C IMPLEMENTATION
// ============================================

void i2c_init(void) {
    // Set SCL and SDA as outputs initially
    SDA_DDR |= (1 << SDA_PIN);
    SCL_DDR |= (1 << SCL_PIN);
    
    // Set SCL and SDA high (idle state)
    SDA_PORT |= (1 << SDA_PIN);
    SCL_PORT |= (1 << SCL_PIN);
}

void i2c_start(void) {
    // Send START condition: SDA goes low while SCL is high
    SDA_PORT |= (1 << SDA_PIN);
    SCL_PORT |= (1 << SCL_PIN);
    _delay_us(4);
    SDA_PORT &= ~(1 << SDA_PIN);
    _delay_us(4);
    SCL_PORT &= ~(1 << SCL_PIN);
}

void i2c_stop(void) {
    // Send STOP condition: SDA goes high while SCL is high
    SDA_PORT &= ~(1 << SDA_PIN);
    SCL_PORT |= (1 << SCL_PIN);
    _delay_us(4);
    SDA_PORT |= (1 << SDA_PIN);
    _delay_us(4);
}

void i2c_write_byte(uint8_t data) {
    for (uint8_t i = 0; i < 8; i++) {
        if (data & 0x80) {
            SDA_PORT |= (1 << SDA_PIN);
        } else {
            SDA_PORT &= ~(1 << SDA_PIN);
        }
        data <<= 1;
        SCL_PORT |= (1 << SCL_PIN);
        _delay_us(2);
        SCL_PORT &= ~(1 << SCL_PIN);
        _delay_us(2);
    }
    
    // Release SDA for ACK
    SDA_DDR &= ~(1 << SDA_PIN);
    SCL_PORT |= (1 << SCL_PIN);
    _delay_us(2);
    SCL_PORT &= ~(1 << SCL_PIN);
    SDA_DDR |= (1 << SDA_PIN);
}

// ============================================
// OLED IMPLEMENTATION
// ============================================

void oled_send_command(uint8_t cmd) {
    i2c_start();
    i2c_write_byte(OLED_ADDR << 1);
    i2c_write_byte(0x00); // Control byte: command
    i2c_write_byte(cmd);
    i2c_stop();
}

void oled_send_data(uint8_t data) {
    i2c_start();
    i2c_write_byte(OLED_ADDR << 1);
    i2c_write_byte(0x40); // Control byte: data
    i2c_write_byte(data);
    i2c_stop();
}

void oled_init(void) {
    _delay_ms(100); // Wait for OLED power-up
    
    // Initialize display
    oled_send_command(0xAE); // Display OFF
    oled_send_command(0xD5); // Set display clock divide
    oled_send_command(0x80);
    oled_send_command(0xA8); // Set multiplex ratio
    oled_send_command(0x3F);
    oled_send_command(0xD3); // Set display offset
    oled_send_command(0x00);
    oled_send_command(0x40); // Set start line
    oled_send_command(0x8D); // Charge pump
    oled_send_command(0x14); // Enable charge pump
    oled_send_command(0x20); // Memory addressing mode
    oled_send_command(0x00); // Horizontal addressing
    oled_send_command(0xA1); // Segment remap
    oled_send_command(0xC8); // COM output scan direction
    oled_send_command(0xDA); // COM pins hardware config
    oled_send_command(0x12);
    oled_send_command(0x81); // Contrast
    oled_send_command(0xCF);
    oled_send_command(0xD9); // Pre-charge period
    oled_send_command(0xF1);
    oled_send_command(0xDB); // VCOM detect
    oled_send_command(0x40);
    oled_send_command(0xA4); // Display all on resume
    oled_send_command(0xA6); // Normal display
    oled_send_command(0xAF); // Display ON
}

void oled_clear(void) {
    for (uint16_t i = 0; i < FRAMEBUFFER_SIZE; i++) {
        framebuffer[i] = 0x00;
    }
}

void oled_update(void) {
    for (uint8_t page = 0; page < 8; page++) {
        oled_send_command(0xB0 + page); // Set page address
        oled_send_command(0x00); // Lower column
        oled_send_command(0x10); // Higher column
        
        // Send entire page
        i2c_start();
        i2c_write_byte(OLED_ADDR << 1);
        i2c_write_byte(0x40); // Data mode
        for (uint16_t col = 0; col < 128; col++) {
            i2c_write_byte(framebuffer[page * 128 + col]);
        }
        i2c_stop();
    }
}

void oled_draw_pixel(uint8_t x, uint8_t y, uint8_t color) {
    if (x >= OLED_WIDTH || y >= OLED_HEIGHT) return;
    
    uint8_t page = y / 8;
    uint8_t bit = y % 8;
    
    if (color) {
        framebuffer[page * 128 + x] |= (1 << bit);
    } else {
        framebuffer[page * 128 + x] &= ~(1 << bit);
    }
}

void oled_draw_char(uint8_t x, uint8_t page, char c) {
    if (c < 32 || c > 127) return;
    if (x + 5 > 128 || page >= 8) return;
    
    const uint8_t *char_data = &font_5x7[c - 32][0];
    
    for (uint8_t col = 0; col < 5; col++) {
        uint8_t bits = pgm_read_byte(&char_data[col]);
        for (uint8_t row = 0; row < 7; row++) {
            if (bits & (1 << row)) {
                oled_draw_pixel(x + col, page * 8 + row, 1);
            }
        }
    }
}

void oled_draw_string(uint8_t x, uint8_t page, const char *str) {
    uint8_t current_x = x;
    uint8_t current_page = page;
    
    while (*str) {
        if (*str == '\n') {
            current_page++;
            current_x = x;
            str++;
            continue;
        }
        
        oled_draw_char(current_x, current_page, *str);
        current_x += 6; // 5 pixels + 1 space
        str++;
        
        if (current_x >= 128) {
            current_page++;
            current_x = x;
        }
    }
}

void oled_draw_bitmap(uint8_t x, uint8_t y, const uint8_t *bitmap, uint8_t width, uint8_t height) {
    for (uint8_t row = 0; row < height; row++) {
        for (uint8_t col = 0; col < width; col++) {
            uint8_t bit = pgm_read_byte(&bitmap[row * ((width + 7) / 8) + (col / 8)]);
            if (bit & (1 << (7 - (col % 8)))) {
                oled_draw_pixel(x + col, y + row, 1);
            }
        }
    }
}

// ============================================
// KEYPAD IMPLEMENTATION
// ============================================

char keypad_scan(void) {
    char keymap[4][4] = {
        {'1', '2', '3', 'A'},
        {'4', '5', '6', 'B'},
        {'7', '8', '9', 'C'},
        {'*', '0', '#', 'D'}
    };
    
    // Scan rows
    for (uint8_t row = 0; row < 4; row++) {
        // Set all rows high, then current row low
        KEYPAD_PORT |= 0x0F; // All rows high
        KEYPAD_PORT &= ~(1 << row); // Current row low
        
        _delay_us(50); // Allow signals to stabilize
        
        // Check columns
        for (uint8_t col = 0; col < 4; col++) {
            if (!(KEYPAD_PIN & (1 << (4 + col)))) {
                // Key pressed - debounce
                _delay_ms(10);
                if (!(KEYPAD_PIN & (1 << (4 + col)))) {
                    // Wait for release
                    while (!(KEYPAD_PIN & (1 << (4 + col))));
                    return keymap[row][col];
                }
            }
        }
    }
    
    return 0; // No key pressed
}

char keypad_get_key(void) {
    char key;
    do {
        key = keypad_scan();
    } while (key == 0);
    return key;
}

// ============================================
// TIMER IMPLEMENTATION
// ============================================

void timer_init(void) {
    // Configure Timer0 for 1ms interrupts
    TCCR0A = 0;
    TCCR0B = (1 << CS01); // Prescaler 8
    OCR0A = 124; // 1ms at 16MHz
    TIMSK0 = (1 << OCIE0A);
    sei();
}

ISR(TIMER0_COMPA_vect) {
    system_tick++;
    
    // Update time every second
    if (system_tick % 1000 == 0) {
        minutes++;
        if (minutes >= 60) {
            minutes = 0;
            hours++;
            if (hours >= 24) hours = 0;
        }
    }
    
    // Update animation frame every 50ms
    if (current_state == STATE_SMS_SENDING && system_tick % 50 == 0) {
        update_animation();
    }
}

// ============================================
// DRAWING UTILITY FUNCTIONS
// ============================================

void draw_line(int x0, int y0, int x1, int y1, uint8_t color) {
    int dx = abs(x1 - x0);
    int dy = abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;
    
    while (1) {
        oled_draw_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void draw_rect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, uint8_t color) {
    for (uint8_t i = 0; i < width; i++) {
        oled_draw_pixel(x + i, y, color);
        oled_draw_pixel(x + i, y + height - 1, color);
    }
    for (uint8_t i = 0; i < height; i++) {
        oled_draw_pixel(x, y + i, color);
        oled_draw_pixel(x + width - 1, y + i, color);
    }
}

// ============================================
// STATUS BAR RENDER
// ============================================

void render_status_bar(void) {
    // Draw time
    char time_str[6];
    sprintf(time_str, "%02d:%02d", hours, minutes);
    oled_draw_string(0, 0, time_str);
    
    // Draw battery icon
    oled_draw_bitmap(120, 0, battery_icon, 8, 8);
    
    // Draw separator line
    draw_line(0, 8, 127, 8, 1);
}

// ============================================
// APPLICATION RENDER FUNCTIONS
// ============================================

void render_home(void) {
    oled_clear();
    
    // Status bar
    render_status_bar();
    
    // Title
    oled_draw_string(35, 2, "PHONE");
    oled_draw_string(40, 3, "MENU");
    
    // Draw decorative line
    draw_line(20, 35, 107, 35, 1);
    
    // Options
    oled_draw_string(10, 5, "[1] DIAL");
    oled_draw_string(10, 6, "[2] SMS");
    oled_draw_string(10, 7, "[3] FILES");
    
    oled_update();
}


void render_dial(void) {
    oled_clear();
    
    // Status bar
    render_status_bar();
    
    // Title
    oled_draw_string(0, 1, "Dial:");
    
    // Number display
    oled_draw_string(0, 3, dial_number);
    
    // Instructions
    oled_draw_string(0, 5, "D/#: Call");
    oled_draw_string(0, 6, "*: Backspace");
    oled_draw_string(0, 7, "C: Back");
    
    oled_update();
}

void render_sms_number(void) {
    oled_clear();
    
    // Status bar
    render_status_bar();
    
    // Title
    oled_draw_string(0, 1, "SMS To:");
    
    // Number display
    oled_draw_string(0, 3, sms_number);
    
    // Instructions
    oled_draw_string(0, 5, "D: Next");
    oled_draw_string(0, 6, "*: Backspace");
    oled_draw_string(0, 7, "C: Back");
    
    oled_update();
}

void render_sms_compose(void) {
    oled_clear();
    
    // Status bar
    render_status_bar();
    
    // Title
    oled_draw_string(0, 1, "Message:");
    
    // Message display (wrap if too long)
    oled_draw_string(0, 3, sms_message);
    
    // Instructions
    oled_draw_string(0, 5, "1-6: Preset Msg");
    oled_draw_string(0, 6, "D: Send");
    oled_draw_string(0, 7, "*: Backspace");
    
    oled_update();
}

void render_sms_sending(void) {
    oled_clear();
    
    // Status bar
    render_status_bar();
    
    // Draw envelope at current position
    oled_draw_bitmap(envelope_x, 25, envelope_icon, 7, 7);
    
    // Draw tower on the right
    oled_draw_bitmap(115, 20, tower_icon, 8, 8);
    
    // Draw signal waves
    if (envelope_x > 30) {
        draw_line(100, 30, 110, 30, 1);
    }
    if (envelope_x > 50) {
        draw_line(95, 25, 115, 25, 1);
    }
    if (envelope_x > 70) {
        draw_line(90, 20, 120, 20, 1);
    }
    
    // Progress indicator
    uint8_t progress = (envelope_x * 100) / 115;
    char progress_str[20];
    sprintf(progress_str, "Sending... %d%%", progress);
    oled_draw_string(20, 7, progress_str);
    
    oled_update();
}

void render_sms_sent(void) {
    oled_clear();
    
    // Status bar
    render_status_bar();
    
    // Big SENT! text
    oled_draw_string(30, 3, "SENT!");
    
    // Draw a checkmark
    oled_draw_pixel(70, 40, 1);
    oled_draw_pixel(71, 41, 1);
    oled_draw_pixel(72, 42, 1);
    oled_draw_pixel(73, 43, 1);
    oled_draw_pixel(74, 42, 1);
    oled_draw_pixel(75, 41, 1);
    oled_draw_pixel(76, 40, 1);
    
    oled_update();
}

void render_file_manager(void) {
    oled_clear();
    
    // Status bar
    render_status_bar();
    
    // Title
    oled_draw_string(0, 1, "File Manager");
    
    // File list
    oled_draw_string(0, 3, "1: Contacts");
    oled_draw_string(0, 4, "2: Settings");
    oled_draw_string(0, 5, "3: Gallery");
    oled_draw_string(0, 6, "4: Music");
    oled_draw_string(0, 7, "C: Back");
    
    oled_update();
}

// ============================================
// ANIMATION UPDATE
// ============================================

void update_animation(void) {
    envelope_x += 2; // Move faster
    
    if (envelope_x >= 115) {
        // Animation complete
        current_state = STATE_SMS_SENT;
        envelope_x = 0;
        render_sms_sent();
        
        // Wait 1.5 seconds then return to home
        _delay_ms(1500);
        current_state = STATE_HOME;
        render_home();
    } else {
        render_sms_sending();
    }
}

// ============================================
// KEY HANDLERS
// ============================================

void handle_home_key(char key) {
    switch(key) {
        case '1':
            current_state = STATE_DIAL;
            dial_index = 0;
            dial_number[0] = '\0';
            render_dial();
            break;
        case '2':
            current_state = STATE_SMS_NUMBER;
            sms_number_index = 0;
            sms_number[0] = '\0';
            render_sms_number();
            break;
        case '3':
            current_state = STATE_FILE_MANAGER;
            render_file_manager();
            break;
        default:
            break;
    }
}

void handle_dial_key(char key) {
    switch(key) {
        case '0':
        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
        case '9':
            if (dial_index < 15) {
                dial_number[dial_index++] = key;
                dial_number[dial_index] = '\0';
                render_dial();
            }
            break;
        case '*':
            if (dial_index > 0) {
                dial_number[--dial_index] = '\0';
                render_dial();
            }
            break;
        case 'D':
        case '#':
            // Make call
            oled_clear();
            render_status_bar();
            oled_draw_string(30, 3, "Calling...");
            oled_draw_string(20, 5, "Number:");
            oled_draw_string(20, 6, dial_number);
            oled_update();
            _delay_ms(2000);
            
            // Show "Call Ended"
            oled_clear();
            render_status_bar();
            oled_draw_string(25, 3, "Call Ended");
            oled_update();
            _delay_ms(1000);
            
            current_state = STATE_HOME;
            render_home();
            break;
        case 'C':
            current_state = STATE_HOME;
            render_home();
            break;
        default:
            break;
    }
}

void handle_sms_number_key(char key) {
    switch(key) {
        case '0':
        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
        case '9':
            if (sms_number_index < 15) {
                sms_number[sms_number_index++] = key;
                sms_number[sms_number_index] = '\0';
                render_sms_number();
            }
            break;
        case '*':
            if (sms_number_index > 0) {
                sms_number[--sms_number_index] = '\0';
                render_sms_number();
            }
            break;
        case 'D':
            if (sms_number_index > 0) {
                current_state = STATE_SMS_COMPOSE;
                sms_message_index = 0;
                sms_message[0] = '\0';
                render_sms_compose();
            }
            break;
        case 'C':
            current_state = STATE_HOME;
            render_home();
            break;
        default:
            break;
    }
}

void handle_sms_compose_key(char key) {
    switch(key) {
        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
            // Insert preset message
            strcpy_P(sms_message, (char*)pgm_read_word(&preset_messages[key - '1']));
            sms_message_index = strlen(sms_message);
            render_sms_compose();
            break;
        case '*':
            if (sms_message_index > 0) {
                sms_message[--sms_message_index] = '\0';
                render_sms_compose();
            }
            break;
        case 'D':
            if (sms_message_index > 0) {
                // Start sending animation
                current_state = STATE_SMS_SENDING;
                envelope_x = 0;
                render_sms_sending();
            }
            break;
        case 'C':
            current_state = STATE_HOME;
            render_home();
            break;
        default:
            break;
    }
}

// ============================================
// MAIN KEYPAD PROCESSING
// ============================================

void handle_keypad(void) {
    char key = keypad_get_key();
    if (key == 0) return;
    
    switch(current_state) {
        case STATE_HOME:
            handle_home_key(key);
            break;
        case STATE_DIAL:
            handle_dial_key(key);
            break;
        case STATE_SMS_NUMBER:
            handle_sms_number_key(key);
            break;
        case STATE_SMS_COMPOSE:
            handle_sms_compose_key(key);
            break;
        case STATE_SMS_SENDING:
            // Ignore key during animation
            break;
        case STATE_SMS_SENT:
            current_state = STATE_HOME;
            render_home();
            break;
        case STATE_FILE_MANAGER:
            if (key == 'C') {
                current_state = STATE_HOME;
                render_home();
            }
            break;
        default:
            break;
    }
}

// ============================================
// MAIN PROGRAM
// ============================================

int main(void) {
    // Initialize hardware
    hardware_init();
    timer_init();
    
    // Show startup screen
    oled_clear();
    oled_draw_string(20, 2, "MINI-OS");
    oled_draw_string(10, 3, "PHONE");
    oled_draw_string(25, 5, "v1.0");
    
    // Draw a decorative border
    draw_rect(5, 5, 118, 54, 1);
    
    oled_update();
    _delay_ms(2000);
    
    // Show home screen
    current_state = STATE_HOME;
    render_home();
    
    // Main loop
    while(1) {
        // Handle keypad input
        handle_keypad();
        
        // Enter idle mode to save power
        set_sleep_mode(SLEEP_MODE_IDLE);
        sleep_mode();
    }
    
    return 0;
}
#define F_CPU 16000000UL 
#include <avr/io.h>
#include <avr/interrupt.h>

// --- Lookup Table inverted for Common Anode (CA) Display variants ---
const uint8_t segment_map[] = {
    (uint8_t)(~0x3F & 0xFF), // 0
    (uint8_t)(~0x06 & 0xFF), // 1
    (uint8_t)(~0x5B & 0xFF), // 2
    (uint8_t)(~0x4F & 0xFF), // 3
    (uint8_t)(~0x66 & 0xFF), // 4
    (uint8_t)(~0x6D & 0xFF), // 5
    (uint8_t)(~0x7D & 0xFF), // 6
    (uint8_t)(~0x07 & 0xFF), // 7
    (uint8_t)(~0x7F & 0xFF), // 8
    (uint8_t)(~0x6F & 0xFF)  // 9
};

volatile uint8_t hours = 12;
volatile uint8_t minutes = 0;
volatile uint8_t seconds = 0;
volatile uint8_t display_buffer[4] = {0};

void Update_Display_Buffer(void) {
    display_buffer[0] = segment_map[hours / 10];
    display_buffer[1] = segment_map[hours % 10];
    display_buffer[2] = segment_map[minutes / 10];
    display_buffer[3] = segment_map[minutes % 10];
    
    if (seconds % 2 == 0) {
        display_buffer[1] &= ~0x80; // Turn on decimal point colon for CA
    }
}

// --- TIMER0 OVF: Common Anode Multiplexer Driver ---
ISR(TIMER0_OVF_vect) {
    static uint8_t current_digit = 0;
    
    PORTC &= ~0x0F; // Pull Common Anode selector control lines Low to turn off
    PORTB = display_buffer[current_digit]; // Output inverted data
    PORTC |= (1 << current_digit); // Set selection line High to fire up digit slot
    
    current_digit = (current_digit + 1) % 4;
}

ISR(TIMER1_COMPA_vect) {
    seconds++;
    if (seconds >= 60) {
        seconds = 0;
        minutes++;
        if (minutes >= 60) {
            minutes = 0;
            hours++;
            if (hours >= 24) {
                hours = 0;
            }
        }
    }
    Update_Display_Buffer();
}

int main(void) {
    DDRB = 0xFF;
    DDRC |= 0x0F; 
    
    Update_Display_Buffer();
    
    TCCR0B |= (1 << CS01) | (1 << CS00); 
    TIMSK0 |= (1 << TOIE0);              
    
    TCCR1B |= (1 << WGM12);             
    TCCR1B |= (1 << CS12) | (1 << CS00); 
    OCR1A = 7812;                        
    TIMSK1 |= (1 << OCIE1A);             
    
    sei(); 
    
    while (1) {
        // Handled via interrupts
    }
}

/*******************************************************
This program was created by the CodeWizardAVR V4.06a
Automatic Program Generator
© Copyright 1998-2025 Pavel Haiduc, HP InfoTech S.R.L.
http://www.hpinfotech.ro

Project :
Version :
Date    :  5/12/2026
Author  :
Company :
Comments:


Chip type               : ATmega164
Program type            : Application
AVR Core Clock frequency: 10.000000 MHz
Memory model            : Small
External RAM size       : 0
Data Stack size         : 256
*******************************************************/

#include <mega164.h>
#include <stdint.h>
#include <string.h>

char     tx_stack[128];
char*    tx_ptr = tx_stack;
uint8_t  tx_mode = 0;

char     rx_queue[128];
char*    rx_write_ptr = rx_queue;
char     temp_morse[6];
char*    temp_morse_ptr = temp_morse;

uint8_t  SOS_ALARM    = 0;
uint8_t  sos_blink_cnt = 0;

enum morse_state {
    INITIAL,
    DOT,
    LINE,
    S_BREAK,
    L_BREAK,
    W_BREAK
};


flash char* morse_alphabet[] = {
    "._",    /* A */  "_...",  /* B */  "_._.", /* C */
    "_..",   /* D */  ".",     /* E */  ".._.", /* F */
    "__.",   /* G */  "....",  /* H */  "..",   /* I */
    ".___",  /* J */  "_._",   /* K */  "._..", /* L */
    "__",    /* M */  "_.",    /* N */  "___",  /* O */
    ".__.",  /* P */  "__._",  /* Q */  "._.",  /* R */
    "...",   /* S */  "_",     /* T */  ".._",  /* U */
    "..._",  /* V */  ".__",   /* W */  "_.._", /* X */
    "_.__",  /* Y */  "__.."   /* Z */
};


void get_morse(char c, flash char** out);
char decode_morse(void);
void check_sos(void);


void get_morse(char c, flash char** out)
{
    if      (c >= 'a' && c <= 'z') *out = morse_alphabet[c - 'a'];
    else if (c >= 'A' && c <= 'Z') *out = morse_alphabet[c - 'A'];
    else                            *out = "";
}


char decode_morse(void)
{
    uint8_t i;
    for (i = 0; i < 26; i++)
    {
        if (strcmpf(temp_morse, morse_alphabet[i]) == 0)
            return 'A' + i;
    }
    return '?';
}

void check_sos(void)
{
    uint8_t pos = (uint8_t)(rx_write_ptr - rx_queue);
    uint8_t i0, i1, i2;

    /* necesar cel putin 3 caractere scrise */
    if (pos < 3) return;

    i0 = (pos - 3 + 128) % 128;
    i1 = (pos - 2 + 128) % 128;
    i2 = (pos - 1 + 128) % 128;

    if (rx_queue[i0] == 'S' &&
        rx_queue[i1] == 'O' &&
        rx_queue[i2] == 'S')
    {
        SOS_ALARM = 1;
    }
}

interrupt [TIM0_OVF] void timer0_ovf_isr(void)
{
    static uint8_t active_cnt   = 0;
    static uint8_t inactive_cnt = 0;
    static uint8_t was_active   = 0;

    uint8_t line_sig, dot_sig, now_active;

    TCNT0 = 0x3C;

    line_sig   = (PINC & (1<<0)) ? 0 : 1;
    dot_sig    = (PINC & (1<<1)) ? 0 : 1;
    now_active = line_sig || dot_sig;

    if (now_active)
    {
        inactive_cnt = 0;
        if (active_cnt < 255) active_cnt++;
        was_active = 1;
    }
    else
    {
        if (was_active)
        {
            if (temp_morse_ptr < temp_morse + 5)
            {
                *temp_morse_ptr++ = (active_cnt >= 10) ? '_' : '.';
            }
            active_cnt = 0;
            was_active = 0;
        }

        if (inactive_cnt < 255) inactive_cnt++;


        if (inactive_cnt == 15)
        {
            if (temp_morse_ptr != temp_morse)
            {
                *temp_morse_ptr = '\0';
                *rx_write_ptr   = decode_morse();
                rx_write_ptr    = rx_queue + ((rx_write_ptr - rx_queue + 1) % 128);
                memset(temp_morse, 0, 6);
                temp_morse_ptr = temp_morse;
                check_sos();
            }
        }

        if (inactive_cnt == 35)
        {
            *rx_write_ptr = '|';
            rx_write_ptr  = rx_queue + ((rx_write_ptr - rx_queue + 1) % 128);
            inactive_cnt  = 36;
        }
    }
}


interrupt [TIM1_OVF] void timer1_ovf_isr(void)
{
    static uint8_t           t_cnt            = 0;
    static enum morse_state  state            = INITIAL;
    static char*             current_msg_ptr  = tx_stack;
    static flash char*       current_morse_seq = 0;

    TCNT1H = 0xFC;
    TCNT1L = 0x2F;

    if (SOS_ALARM)
    {
        t_cnt++;
        if (t_cnt == 5)
        {
            t_cnt = 0;
            PORTB ^= (1 << 2);
            sos_blink_cnt++;

            if (sos_blink_cnt >= 20)
            {
                SOS_ALARM     = 0;
                sos_blink_cnt = 0;
                PORTB        &= ~(1 << 2);
            }
        }
        return;
    }

    if (!tx_mode)
    {
        state            = INITIAL;
        current_msg_ptr  = tx_stack;
        current_morse_seq = 0;
        t_cnt            = 0;
        return;
    }

    switch (state)
    {

        case INITIAL:
            if (*current_msg_ptr == '\0')
            {
                state = W_BREAK;
                t_cnt = 0;
                return;
            }
            get_morse(*current_msg_ptr, &current_morse_seq);
            if (*current_morse_seq == '.')
                state = DOT;
            else
                state = LINE;
            t_cnt = 0;
            return;


        case DOT:
            PORTB |= (1 << 0);
            if (t_cnt == 1)
            {
                PORTB &= ~(1 << 0);
                t_cnt = 0;
                current_morse_seq++;

                if (*current_morse_seq == '\0')
                {

                    current_msg_ptr++;
                    state = (*current_msg_ptr == '\0') ? W_BREAK : L_BREAK;
                }
                else
                {
                    state = S_BREAK;
                }
                return;
            }
            break;

        case LINE:
            PORTB |= (1 << 1);
            if (t_cnt == 3)
            {
                PORTB &= ~(1 << 1);
                t_cnt = 0;
                current_morse_seq++;

                if (*current_morse_seq == '\0')
                {
                    current_msg_ptr++;
                    state = (*current_msg_ptr == '\0') ? W_BREAK : L_BREAK;
                }
                else
                {
                    state = S_BREAK;
                }
                return;
            }
            break;


        case S_BREAK:
            if (t_cnt == 1)
            {
                t_cnt = 0;
                state = (*current_morse_seq == '.') ? DOT : LINE;
                return;
            }
            break;


        case L_BREAK:
            if (t_cnt == 3)
            {
                t_cnt = 0;
                state = INITIAL;
                return;
            }
            break;


        case W_BREAK:
            if (t_cnt == 7)
            {
                t_cnt             = 0;
                tx_mode           = 0;
                state             = INITIAL;
                current_msg_ptr   = tx_stack;
                current_morse_seq = 0;
                return;
            }
            break;
    }

    t_cnt++;
}


void main(void)
{
    uint8_t p_tx  = 1;
    uint8_t p_st  = 1;
    uint8_t p_del = 1;

    #pragma optsize-
    CLKPR = (1 << CLKPCE);
    CLKPR = 0x00;
    #ifdef _OPTIMIZE_SIZE_
    #pragma optsize+
    #endif

    DDRA = 0x00; PORTA = 0xFF;
    DDRB = 0xFF; PORTB = 0x00;
    DDRC = 0x00; PORTC = 0xFF;
    DDRD = 0x00; PORTD = 0xFF;


    TCCR0A = 0x00;
    TCCR0B = (1<<CS02) | (1<<CS00);
    TCNT0  = 0x3C;
    TIMSK0 = (1<<TOIE0);


    TCCR1A = 0x00;
    TCCR1B = (1<<CS12) | (1<<CS10);
    TCNT1H = 0xFC;
    TCNT1L = 0x2F;
    TIMSK1 = (1<<TOIE1);


    UCSR0B = 0x00;
    UCSR1B = 0x00;
    ACSR   = (1<<ACD);
    ADCSRA = 0x00;
    SPCR   = 0x00;
    TWCR   = 0x00;


    #asm("sei")

    while (1)
    {
        if (!(PINA & (1<<0)) && p_tx)
        {
            tx_mode = !tx_mode;
            p_tx = 0;
        }
        else if (PINA & (1<<0))
        {
            p_tx = 1;
        }

        if (!(PINA & (1<<1)) && p_st)
        {
            if (tx_ptr < tx_stack + 127)
            {
                *tx_ptr++ = PIND;
                *tx_ptr   = '\0';
            }
            p_st = 0;
        }
        else if (PINA & (1<<1))
        {
            p_st = 1;
        }

        if (!(PINA & (1<<2)) && p_del)
        {
            if (tx_ptr > tx_stack)
            {
                tx_ptr--;
                *tx_ptr = '\0';
            }
            p_del = 0;
        }
        else if (PINA & (1<<2))
        {
            p_del = 1;
        }
    }
}

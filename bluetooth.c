    #include "bluetooth.h"
    #define BT_RX_BUF_SIZE 64 // LONGEST COMMAND IS "STATUS?" wich is 56 bits, or TEMP:100, 64 bits.
    static char rx_buffer[BT_RX_BUF_SIZE];
    static int rx_buf_idx = 0;
    static bool rx_overflow = false;

    // PB0 Rx Input
    // PB1 TX output
    void initialize_BT() {
        /**
            Enable the UART1 Module
        */
        SYSCTL_RCGCUART_R |= 0x2; // Bit 1 = 1., Offset 0x618
        while ((SYSCTL_PRUART_R & 0x02) == 0) {} // Wait for UART1 clock ready
        /**
            Enable The Clock to the appropiate GPIO Port B Module, Bit 1 = 1
        */
        SYSCTL_RCGCGPIO_R |= 0x2;

        while ((SYSCTL_PRGPIO_R & 0x2) == 0) {}

        /**
            Configure the Corresponding GPIO line to be controller by the UART, Bits 0 and 1 for the UART1 Tx and Rx.
        */

        GPIO_PORTB_AFSEL_R |= 0x3;

        /**
            Reset the DR2R and Slew registers for pins 0 and 1 on port B
        */
        GPIO_PORTB_DR2R_R |= 0x03; 
        GPIO_PORTB_SLR_R &= ~(0x03);

        /**
            Configure the PMC fields in the GPIOPCTL, To determine the alternate function for each pin. bits [7:4] for PB1 and [3:0] for PB0.
        */
        GPIO_PORTB_PCTL_R = (GPIO_PORTB_PCTL_R & ~(0xFF)) | 0x11;

        /**
            Digital Enable PINS 0 and 1 on the GPIO PORT B
        */

        GPIO_PORTB_DEN_R   |= 0x03;
        GPIO_PORTB_AMSEL_R &= ~(0x03);

        /**
            Configuring the BAUD RATE; BRD = BRDI + BRDF = UARTSysClk / (ClkDiv * Baud Rate)
            (SYSTEM CLK IS 16 MHZ)
        */
        UART1_CTL_R &= ~(0x1);

        while ((UART1_FR_R & 0x08) != 0) {}

        UART1_LCRH_R &= ~(0x10);

        UART1_IBRD_R = 104 ; // Integer Part
        UART1_FBRD_R = 11; // Fractional Part
        UART1_LCRH_R  = 0x70; // 8-bit word, FIFO enabled, 1 stop bit, no parity
        UART1_CC_R    = 0x0;     // System clock source
        UART1_CTL_R  |= 0x300;   // Enable TXE (bit 8) and RXE (bit 9)

        UART1_CTL_R  |= 0x01;
    }
    

    // Send a single byte over UART1 (PB1)
    void BT_WriteChar(char data) {
        while ((UART1_FR_R & 0x20) != 0) {} // Wait while TXFF (bit 5) is 1 (TX FIFO full)
        UART1_DR_R = data;
    }

    // Returns 1 if at least one byte is waiting in the RX FIFO, 0 otherwise
    int BT_DataAvailable(void) {
        return ((UART1_FR_R & 0x10) == 0);
    }

    // Receive a single byte from UART1 (PB0)
    char BT_ReadChar(void) {
        while (!BT_DataAvailable()) {} // Wait while RXFE (bit 4) is 1 (RX FIFO empty)
        return (char)(UART1_DR_R & 0xFF);   // Mask lower 8 bits (bits [11:8] hold error flags)
    }

    // Send a null-terminated string over UART1
    void BT_WriteString(const char *str) {
        while (*str != '\0') {
            BT_WriteChar(*str);
            str++;
        }
    }

    void BT_SendLine(const char *str) {
        BT_WriteString(str);
        BT_WriteChar('\n');
    }

    bool BT_ReadLine(char *dest, uint8_t max_len) {
        if (dest == NULL || max_len == 0) {
            return false;
        }

        while (BT_DataAvailable()) {
            char c = BT_ReadChar();

            if (c == '\r') {
                continue; // Ignore CR in CRLF
            }

            if (c == '\n') {
                rx_buffer[rx_buf_idx] = '\0';
                bool valid = (rx_buf_idx > 0) && (!rx_overflow);
                rx_buf_idx = 0;
                rx_overflow = false;

                if (valid) {
                    strncpy(dest, rx_buffer, max_len - 1);
                    dest[max_len - 1] = '\0';
                    return true;
                }
            } else if (rx_buf_idx < (BT_RX_BUF_SIZE - 1)) {
                rx_buffer[rx_buf_idx++] = c;
            } else {
                rx_overflow = true; // Drop overflow bytes until '\n' arrives
            }
        }

        return false;
    }

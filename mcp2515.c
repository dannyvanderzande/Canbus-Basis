/* *************************************************
Basic MCP2515 CAN library. Rx and Tx of CAN frames

Connections:
MCP2515         PICO            (pin)
---------------------------------------------------------
Vcc     <-->    Vbus            (#40)
GND     <-->    GND             (#38 or other ground pin)
CS      <-->    SPI0_CSn        (#22 / GP17)
SO      <-->    SPI0_RX         (#21 / GP16)
SI      <-->    SPI0_TX         (#25 / GP19)
SCK     <-->    SPI0_SCK        (#24 / GP18)
INT     <-->    GPIO_21         (#27 / GP21)
***************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/binary_info.h"
#include "pico/util/queue.h"
#include "hardware/gpio.h"
#include "hardware/spi.h"
#include "hardware/sync.h"
#include "mcp2515_regs.h"
#include "mcp2515.h"

// #############################################################################
// ##                                                                         ##
// ##   INSTELLING: kristal van je CAN-module                                 ##
// ##                                                                         ##
// ##   Kijk op het zilveren blokje op de module: 8.000 of 16.000.            ##
// ##   Verder hoef je in dit bestand niets aan te passen.                    ##
// ##                                                                         ##
// #############################################################################
#define MCP2515_KRISTAL_MHZ     8       // <-- AANPASSEN  8 of 16

// Bittiming voor 250 kbit/s, sample point 87,5 %. Gelijk aan can_matrix.h.
#if MCP2515_KRISTAL_MHZ == 8
#define MCP2515_CNF1            0x00    // dec 0
#elif MCP2515_KRISTAL_MHZ == 16
#define MCP2515_CNF1            0x01    // dec 1
#else
#error "MCP2515_KRISTAL_MHZ moet 8 of 16 zijn"
#endif
#define MCP2515_CNF2            0xBC    // dec 188
#define MCP2515_CNF3            0x01    // dec 1

static inline void spi_cs_select(void);
static inline void spi_cs_deselect(void);

// CAN function pointers (callbacks)
void (*can_rx_fp)(CAN_DATA_FRAME_STRUCT *) = NULL;
void (*can_tx_fp)(CAN_DATA_FRAME_STRUCT *) = NULL;
void (*can_err_fp)(CAN_ERR_FRAME_STRUCT *) = NULL;

// Ontvangstfilter (zie can_set_filter). Masker 0 = alles doorlaten.
static uint32_t filter_id     = 0;
static uint32_t filter_masker = 0;

// Registeradressen van de 6 filters van de MCP2515 (elk 4 registers op rij)
static const uint8_t FILTER_REGS[6] = {RXF0SIDH, RXF1SIDH, RXF2SIDH,
                                       RXF3SIDH, RXF4SIDH, RXF5SIDH};

void can_init(uint8_t mode) {
    // Init SPI0 op 100 kHz
    spi_init(spi0, 100000);
    spi_set_format(spi0, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);
    gpio_set_function(PICO_DEFAULT_SPI_RX_PIN, GPIO_FUNC_SPI);
    gpio_set_function(PICO_DEFAULT_SPI_SCK_PIN, GPIO_FUNC_SPI);
    gpio_set_function(PICO_DEFAULT_SPI_TX_PIN, GPIO_FUNC_SPI);

    bi_decl(bi_3pins_with_func(PICO_DEFAULT_SPI_RX_PIN, PICO_DEFAULT_SPI_TX_PIN, PICO_DEFAULT_SPI_SCK_PIN, GPIO_FUNC_SPI));

    gpio_init(PICO_DEFAULT_SPI_CSN_PIN);
    gpio_set_dir(PICO_DEFAULT_SPI_CSN_PIN, GPIO_OUT);
    gpio_put(PICO_DEFAULT_SPI_CSN_PIN, 1);

    bi_decl(bi_1pin_with_name(PICO_DEFAULT_SPI_CSN_PIN, "spi CS"));

    // Setup interrupt handler voor MCP2515 INT-pin op GPIO 21
    gpio_set_irq_enabled_with_callback(21, GPIO_IRQ_EDGE_FALL, true, &mcp2515_callback);

    // Init MCP2515 registers
    mcp2515_init(mode);
}

uint8_t can_tx_extended_data_frame(CAN_DATA_FRAME_STRUCT *frame) {
    uint8_t err = 0, tx_buf_id = 0;

    // Zoek een vrije transmitbuffer (van de 3)
    uint8_t status = mcp2515_read_status();
    if ( !(status & 0x04) ) {
        tx_buf_id = 0x00;
    } else if ( !(status & 0x10) ) {
        tx_buf_id = 0x01;
    } else if ( !(status & 0x40) ) {
        tx_buf_id = 0x02;
    } else {
        err = 1;
    }

    if (0 == err) {
        uint8_t buf[14];
        uint8_t datalen = frame->datalen <= 8 ? frame->datalen : 8;

        // Bouw buffer voor Extended ID (29-bit)
        buf[0] = (uint8_t) ((frame->id << 3) >> 24);                                       // TXBnSIDH
        buf[1] = (uint8_t) ((((frame->id << 3) | (frame->id & 0x00030000)) >> 16) | EXIDE); // TXBnSIDL
        buf[2] = (uint8_t) (frame->id >> 8);                                               // TXBnEID8
        buf[3] = (uint8_t) (frame->id);                                                    // TXBnEID0
        buf[4] = datalen;                                                                  // TXBnDLC

        for (uint8_t idx = 0; idx < datalen; idx++) {
            buf[5 + idx] = frame->data[idx];
        }

        mcp2515_load_tx_buffer(tx_buf_id, buf, 13);
        mcp2515_RTS(tx_buf_id);
    } else {
        printf("Error finding free transmitbuffer\n");
    }

    return err;
}

// Stelt in welke berichten de MCP2515 doorlaat. Roep dit aan VOOR can_init(),
// want can_init() schrijft het filter naar de chip.
//   id       het ID dat je wilt ontvangen (29 bits)
//   masker   welke bits van het ID moeten kloppen. 0x1FFFFFFF (536.870.911)
//            = alle bits, dus precies dit ene ID. 0 = filter uit, alles door.
// Andere berichten worden door de chip zelf weggegooid, ze geven geen
// interrupt en komen niet in de callback. De ACK op de bus geeft de chip wel.
void can_set_filter(uint32_t id, uint32_t masker) {
    filter_id     = id;
    filter_masker = masker;
}

// Schrijft een 29-bit ID naar 4 registers op rij (SIDH, SIDL, EID8, EID0), in
// dezelfde indeling als bij het zenden. Voor een filter zet exide het EXIDE-bit,
// dan geldt het filter alleen voor extended frames. Voor een masker false.
void mcp2515_schrijf_id(uint8_t adres, uint32_t id, bool exide) {
    mcp2515_write_register(adres,     (uint8_t)(id >> 21));                         // ID 28..21
    mcp2515_write_register(adres + 1, (uint8_t)(((id >> 13) & 0xE0)                 // ID 20..18
                                      | (exide ? EXIDE : 0) | ((id >> 16) & 0x03))); // ID 17..16
    mcp2515_write_register(adres + 2, (uint8_t)(id >> 8));                          // ID 15..8
    mcp2515_write_register(adres + 3, (uint8_t)id);                                 // ID 7..0
}

void can_set_rx_handler( void (*f)(CAN_DATA_FRAME_STRUCT *) ) {
    if (f != NULL) can_rx_fp = f;
}

void can_set_tx_handler( void (*f)(CAN_DATA_FRAME_STRUCT *) ) {
    if (f != NULL) can_tx_fp = f;
}

void can_set_err_handler( void (*f)(CAN_ERR_FRAME_STRUCT *) ) {
    if (f != NULL) can_err_fp = f;
}

void mcp2515_init(uint8_t mode) {
    mcp2515_reset();
    sleep_ms(10);

    // Ontvangstfilter instellen (kan alleen in configuratiemodus, en daar staat
    // de MCP2515 na de reset in). Beide ontvangstbuffers krijgen hetzelfde
    // masker, anders laat buffer 1 met masker 0 alsnog alles door.
    bool filter_aan = (filter_masker != 0);
    mcp2515_schrijf_id(RXM0SIDH, filter_masker, false);
    mcp2515_schrijf_id(RXM1SIDH, filter_masker, false);
    for (uint8_t i = 0; i < 6; i++) {
        mcp2515_schrijf_id(FILTER_REGS[i], filter_id, true);
    }
    // Zonder filter (masker 0, bijvoorbeeld bij de loopback-test of met
    // BUS_MONITOR) de filters helemaal uitzetten: RXM-bits op 11 = elk bericht
    // ontvangen. Alleen masker 0 is niet genoeg, want het EXIDE-bit van een
    // filter telt altijd mee en zou dan standaard- of extended frames tegenhouden.
    uint8_t rxm = filter_aan ? 0x00 : RXM;
    mcp2515_bit_modify(RXB0CTRL, RXM, rxm);
    mcp2515_bit_modify(RXB1CTRL, RXM, rxm);

    // Bit timing 250 kbps, sample point 87,5%, gelijk aan de can_matrix zodat
    // deze node met de andere nodes praat. Het kristal stel je bovenaan in.
    // Handout-waarden waren CNF2 0xB1 (177) en CNF3 0x85 (133) (sample point 62,5%).
    mcp2515_write_register(CNF1, MCP2515_CNF1);
    mcp2515_write_register(CNF2, MCP2515_CNF2);
    mcp2515_write_register(CNF3, MCP2515_CNF3);

    // Activeer interrupts voor RX0, RX1 en fouten
    mcp2515_write_register(CANINTE, MERRE | ERRIE | RX1IE | RX0IE);

    // Zet modus (REQOP_NORMAL of REQOP_LOOPBACK)
    mcp2515_write_register(CANCTRL, mode);

    // Controleer of modus goed is ingesteld
    uint8_t dummy = mcp2515_read_register(CANSTAT);
    if (mode != (dummy & 0xE0)) {
        printf("Error setting mode!\n");
        mcp2515_write_register(CANCTRL, mode);
    }
}

void mcp2515_callback(uint gpio, uint32_t events) {
    (void)gpio;
    (void)events;

    // De interrupt reageert op een dalende flank van INT. INT blijft laag zolang
    // er nog EEN vlag in CANINTF staat. Daarom alle vlaggen afhandelen tot
    // CANINTF leeg is, anders komt er nooit meer een nieuwe flank en ontvangt
    // de node niets meer (aanpassing op de Les 3-driver).
    uint8_t status = mcp2515_read_register(CANINTF);
    uint8_t buf[14];

    while (status & (RX0IF | RX1IF | ERRIF | MERRF)) {

        // Ontvangen berichten, eerst buffer 0 en dan buffer 1. Het lezen met
        // READ RX BUFFER wist de bijbehorende vlag vanzelf.
        if ( (status & RX0IF) || (status & RX1IF) ) {

            if (status & RX0IF) {
                mcp2515_read_rx_buffer(0, buf, 14);
            } else {
                mcp2515_read_rx_buffer(1, buf, 14);
            }

            // Bouw CAN_DATA_FRAME_STRUCT op uit ontvangen bytes
            CAN_DATA_FRAME_STRUCT frame;

            if (buf[1] & 0x08) {
                // Extended ID (29-bit)
                uint8_t b3 = (buf[0] >> 3);
                uint8_t b2 = (buf[0] << 5) | ((buf[1] & 0xE0) >> 3) | (buf[1] & 0x03);
                uint8_t b1 = buf[2];
                uint8_t b0 = buf[3];
                frame.id = ((uint32_t)b3 << 24) | ((uint32_t)b2 << 16) | ((uint32_t)b1 << 8) | b0;
            } else {
                // Standard ID (11-bit)
                frame.id = (buf[0] << 3) | (buf[1] >> 5);
            }

            // Datalengte (maximaal 8 bytes)
            frame.datalen = (buf[4] & 0x0F) <= 8 ? (buf[4] & 0x0F) : 8;

            // Kopieer databytes
            for (uint8_t idx = 0; idx < frame.datalen; idx++) {
                frame.data[idx] = buf[5 + idx];
            }

            // Roep geregistreerde callback-functie aan in main.c
            if (can_rx_fp != NULL) {
                can_rx_fp(&frame);
            }
        }

        // Foutvlaggen: tellers en EFLG doorgeven aan main.c en de vlaggen wissen
        if (status & (ERRIF | MERRF)) {
            CAN_ERR_FRAME_STRUCT err;
            err.rTEC     = mcp2515_read_register(TEC);
            err.rREC     = mcp2515_read_register(REC);
            err.rEFLG    = mcp2515_read_register(EFLG);
            err.rCANINTF = status;

            mcp2515_bit_modify(EFLG, 0xC0, 0x00);               // RX0OVR en RX1OVR wissen
            mcp2515_bit_modify(CANINTF, ERRIF | MERRF, 0x00);

            if (can_err_fp != NULL) {
                can_err_fp(&err);
            }
        }

        status = mcp2515_read_register(CANINTF);
    }
}

void mcp2515_reset(void) {
    uint8_t buf[] = { CAN_RESET };

    uint32_t irq_status = save_and_disable_interrupts();
    spi_cs_select();
    spi_write_blocking(spi_default, buf, 1);
    spi_cs_deselect();
    restore_interrupts(irq_status);
}

uint8_t mcp2515_read_register(uint8_t addr) {
    uint8_t buf[2];
    buf[0] = CAN_READ;
    buf[1] = addr;
    uint8_t data = 0;

    uint32_t irq_status = save_and_disable_interrupts();
    spi_cs_select();
    spi_write_blocking(spi_default, buf, 2);
    spi_read_blocking(spi_default, 0, &data, 1);
    spi_cs_deselect();
    restore_interrupts(irq_status);

    return data;
}

void mcp2515_read_rx_buffer(uint8_t buffer_id, uint8_t *data, uint8_t len) {
    uint8_t cmd = 0x90;
    switch (buffer_id) {
        case 0x00:
            cmd = 0x90;
            break;
        case 0x01:
            cmd = 0x94;
            break;
    }

    uint32_t irq_status = save_and_disable_interrupts();
    spi_cs_select();
    spi_write_blocking(spi_default, &cmd, 1);
    spi_read_blocking(spi_default, 0, data, len);
    spi_cs_deselect();
    restore_interrupts(irq_status);
}

void mcp2515_write_register(uint8_t addr, uint8_t data) {
    uint8_t buf[3];
    buf[0] = CAN_WRITE;
    buf[1] = addr;
    buf[2] = data;

    uint32_t irq_status = save_and_disable_interrupts();
    spi_cs_select();
    spi_write_blocking(spi_default, buf, 3);
    spi_cs_deselect();
    restore_interrupts(irq_status);
}

void mcp2515_load_tx_buffer(uint8_t buffer_id, uint8_t *data, uint8_t len) {
    uint8_t cmd = 0x40;
    switch (buffer_id) {
        case 0x00:
            cmd = 0x40;
            break;
        case 0x01:
            cmd = 0x42;
            break;
        case 0x02:
            cmd = 0x44;
            break;
    }

    uint32_t irq_status = save_and_disable_interrupts();
    spi_cs_select();
    spi_write_blocking(spi_default, &cmd, 1);
    spi_write_blocking(spi_default, data, len);
    spi_cs_deselect();
    restore_interrupts(irq_status);
}

void mcp2515_RTS(uint8_t tx_buf_id) {
    uint8_t err = 0;
    uint8_t data = 0x00;

    switch (tx_buf_id) {
        case 0x00:
            data = CAN_RTS_TXB0;
            break;
        case 0x01:
            data = CAN_RTS_TXB1;
            break;
        case 0x02:
            data = CAN_RTS_TXB2;
            break;
        default:
            err = 1;
            printf("\tInvalid tx_buf_id: 0x%.2X (%u)\n", tx_buf_id, (unsigned)tx_buf_id);
    }

    if (!err) {
        uint32_t irq_status = save_and_disable_interrupts();
        spi_cs_select();
        spi_write_blocking(spi_default, &data, 1);
        spi_cs_deselect();
        restore_interrupts(irq_status);
    }
}

uint8_t mcp2515_read_status(void) {
    uint8_t txbuf[3] = { CAN_RD_STATUS, 0x00, 0x00 };
    uint8_t rxbuf[2] = { 0 };

    uint32_t irq_status = save_and_disable_interrupts();
    spi_cs_select();
    spi_write_blocking(spi_default, txbuf, 3);
    spi_read_blocking(spi_default, 0, rxbuf, 2);
    spi_cs_deselect();
    restore_interrupts(irq_status);

    return rxbuf[0];
}

uint8_t mcp2515_rx_status(void) {
    uint8_t txbuf[3] = { CAN_RX_STATUS, 0x00, 0x00 };
    uint8_t rxbuf[2] = { 0 };

    uint32_t irq_status = save_and_disable_interrupts();
    spi_cs_select();
    spi_write_blocking(spi_default, txbuf, 3);
    spi_read_blocking(spi_default, 0, rxbuf, 2);
    spi_cs_deselect();
    restore_interrupts(irq_status);

    return rxbuf[0];
}

void mcp2515_bit_modify(uint8_t addr, uint8_t mask, uint8_t data) {
    uint8_t buf[4];
    buf[0] = CAN_BIT_MODIFY;
    buf[1] = addr;
    buf[2] = mask;
    buf[3] = data;

    uint32_t irq_status = save_and_disable_interrupts();
    spi_cs_select();
    spi_write_blocking(spi_default, buf, 4);
    spi_cs_deselect();
    restore_interrupts(irq_status);
}

static inline void spi_cs_select(void) {
    asm volatile("nop \n nop \n nop");
    gpio_put(PICO_DEFAULT_SPI_CSN_PIN, 0);
    asm volatile("nop \n nop \n nop");
}

static inline void spi_cs_deselect(void) {
    asm volatile("nop \n nop \n nop");
    gpio_put(PICO_DEFAULT_SPI_CSN_PIN, 1);
    asm volatile("nop \n nop \n nop");
}

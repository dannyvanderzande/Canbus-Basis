// =============================================================================
// mcp2515_regs.h  -  registernamen en -waarden van de MCP2515 (Les 3, niet
// aanpassen). Uit dit bestand gebruik je alleen REQOP_NORMAL en REQOP_LOOPBACK.
// =============================================================================

#ifndef MCP2515_REGS_H
#define MCP2515_REGS_H

/* Configuration Registers */
#define CANSTAT         0x0E
#define CANCTRL         0x0F
#define BFPCTRL         0x0C
#define TEC             0x1C
#define REC             0x1D
#define CNF3            0x28
#define CNF2            0x29
#define CNF1            0x2A
#define CANINTE         0x2B
#define CANINTF         0x2C
#define EFLG            0x2D
#define TXRTSCTRL       0x0D

/* Receive Filters */
#define RXF0SIDH         0x00
#define RXF0SIDL         0x01
#define RXF0EID8         0x02
#define RXF0EID0         0x03
#define RXF1SIDH         0x04
#define RXF1SIDL         0x05
#define RXF1EID8         0x06
#define RXF1EID0         0x07
#define RXF2SIDH         0x08
#define RXF2SIDL         0x09
#define RXF2EID8         0x0A
#define RXF2EID0         0x0B
#define RXF3SIDH         0x10
#define RXF3SIDL         0x11
#define RXF3EID8         0x12
#define RXF3EID0         0x13
#define RXF4SIDH         0x14
#define RXF4SIDL         0x15
#define RXF4EID8         0x16
#define RXF4EID0         0x17
#define RXF5SIDH         0x18
#define RXF5SIDL         0x19
#define RXF5EID8         0x1A
#define RXF5EID0         0x1B

/* Receive Masks */
#define RXM0SIDH         0x20
#define RXM0SIDL         0x21
#define RXM0EID8         0x22
#define RXM0EID0         0x23
#define RXM1SIDH        0x24
#define RXM1SIDL        0x25
#define RXM1EID8        0x26
#define RXM1EID0        0x27

/* Tx Buffer 0, 1 & 2 */
#define TXB0CTRL        0x30
#define TXB0SIDH        0x31
#define TXB0SIDL        0x32
#define TXB0EID8        0x33
#define TXB0EID0        0x34
#define TXB0DLC         0x35
#define TXB0D0          0x36
#define TXB1CTRL        0x40
#define TXB2CTRL        0x50

/* Rx Buffer 0 & 1 */
#define RXB0CTRL        0x60
#define RXB0SIDH        0x61
#define RXB0SIDL        0x62
#define RXB0EID8        0x63
#define RXB0EID0        0x64
#define RXB0DLC         0x65
#define RXB0D0          0x66
#define RXB1CTRL        0x70
#define RXB1SIDH        0x71
#define RXB1SIDL        0x72
#define RXB1EID8        0x73
#define RXB1EID0        0x74
#define RXB1DLC         0x75
#define RXB1D0          0x76

/* Bit register masks */
#define TXREQ           0x08
#define TXP             0x03
#define RXM             0x60
#define BUKT            0x04
#define REQOP           0xE0
#define ABAT            0x10
#define OSM             0x08
#define CLKEN           0x04
#define CLKPRE          0x03
#define ICOD            0x0E

/* CANINTE & CANINTF */
#define RX0IE           0x01
#define RX1IE           0x02
#define TX0IE           0x04
#define TX1IE           0x08
#define TX2IE            0x10
#define ERRIE            0x20
#define WAKIE            0x40
#define MERRE            0x80

#define RX0IF            0x01
#define RX1IF            0x02
#define TX0IF            0x04
#define TX1IF            0x08
#define TX2IF            0x10
#define ERRIF            0x20
#define WAKIF            0x40
#define MERRF            0x80

/* CANCTRL Operating Modes */
#define REQOP_CONFIG    0x80
#define REQOP_LISTEN    0x60
#define REQOP_LOOPBACK 0x40
#define REQOP_SLEEP     0x20
#define REQOP_NORMAL    0x00

/* CAN SPI commands */
#define CAN_RESET        0xC0
#define CAN_READ         0x03
#define CAN_WRITE        0x02
#define CAN_RTS          0x80
#define CAN_RTS_TXB0     0x81
#define CAN_RTS_TXB1     0x82
#define CAN_RTS_TXB2     0x84
#define CAN_RD_STATUS    0xA0
#define CAN_BIT_MODIFY   0x05
#define CAN_RX_STATUS    0xB0
#define CAN_RD_RX_BUFF   0x90
#define CAN_LOAD_TX      0x40

/* Miscellaneous */
#define DUMMY_BYTE       0x00
#define TXB0             0x31
#define TXB1             0x41
#define TXB2             0x51
#define RXB0             0x61
#define RXB1             0x71
#define EXIDE            0x08

#endif

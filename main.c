// =============================================================================
// main.c  -  BASISPROJECT CAN-node (Raspberry Pi Pico 2 W + MCP2515)
// Omgeving:  VS Code + Pico SDK, C.   Uitleg: zie README.md
//
// Dit bestand is het startpunt voor elke node op het tractornetwerk.
// Je past maar twee plekken aan:
//
//   1. INSTELLINGEN VAN JOUW NODE  (hieronder, na de includes)
//      nodenaam, groepsnummer en je eigen pinnen
//
//   2. JOUW NODE  (helemaal onderaan)
//      node_init()            pinnen en beginwaarden, eenmalig
//      node_verwerk(frame)    wat je doet met een ontvangen bericht
//      node_taken(nu_ms)      periodiek werk, zoals je eigen bericht versturen
//
// Alles daartussen is voor iedereen gelijk en hoef je niet te veranderen:
//   - opstarten van USB-serial, board-LED en CAN-driver (Les 3)
//   - loopback zelf-test van SPI, interrupt en callback
//   - ontvangen via de interrupt in een kleine buffer, zodat er geen frames
//     verloren gaan als de hoofdlus even bezig is
//   - zenden via can_zend(), met DRY_RUN en foutmelding
//   - non-blocking hoofdlus met hartslag-LED en statusregel
// =============================================================================

#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/gpio.h"
#include "mcp2515.h"
#include "mcp2515_regs.h"   // voor REQOP_NORMAL en REQOP_LOOPBACK

// =============================================================================
// 1. INSTELLINGEN VAN JOUW NODE   (alleen dit blok verschilt per groep)
// =============================================================================

// Naam van de node, wordt bij het opstarten geprint
#define NODE_NAAM           "CAN-basis"

// Groepsnummer volgens de groepsindeling (1 of 2). Bepaalt je eigen zend-ID,
// zie can_matrix.h sectie 1. Moet VOOR #include "can_matrix.h" staan.
#define CAN_GROEP           1

// Eigen pinnen van deze node, bijvoorbeeld:
// #define PIN_UIT_1        0       // GP0
// #define PIN_IN_1         2       // GP2
//
// Niet gebruiken, deze zijn bezet door de MCP2515:
//   GP16 (SO), GP17 (CS), GP18 (SCK), GP19 (SI), GP21 (INT)

#include "can_matrix.h"     // gedeelde afspraken (ID's, lengtes, cyclustijden)

// -----------------------------------------------------------------------------
// Execution flags
// -----------------------------------------------------------------------------
#define RUN_LOOPBACK_TEST   true    // zelf-test: frame zenden en zelf ontvangen
#define RUN_APPLICATION     true    // de applicatie draaien
#define SHOW_LED_FEEDBACK   true    // board-LED hartslag aan of uit
#define SHOW_STATUS         true    // elke LOG_MS een statusregel printen
#define DEBUG_MODE          true    // elk ontvangen en verzonden frame printen
#define DRY_RUN             false   // true = frames alleen printen, niet zenden

// -----------------------------------------------------------------------------
// Constanten
// -----------------------------------------------------------------------------
// Intervallen in ms
#define USB_WACHT_MS        3000    // max. wachten op de seriele monitor
#define HEARTBEAT_MS        500     // knippertijd board-LED
#define LOG_MS              1000    // interval statusregel
#define LOOPBACK_WACHT_MS   50      // max. wachten op het loopback-frame

// INT-pin van de MCP2515 (vast, zie aansluitschema)
#define MCP_INT_PIN         21      // GP21, fysiek pin 27

// Loopback-testbericht (binnen het testbereik 0x700 (1.792)..0x7FF (2.047))
#define LOOPBACK_TEST_ID    0x7FF    // dec 2.047
#define LOOPBACK_TEST_DLC   1
#define LOOPBACK_TEST_B0    0xA5    // dec 165

// Ontvangstbuffer, moet een macht van 2 zijn (2, 4, 8, 16 ...)
#define RX_BUFFER_GROOTTE   8
#define RX_BUFFER_MASKER    (RX_BUFFER_GROOTTE - 1)

// -----------------------------------------------------------------------------
// Gedeelde variabelen met de interrupt (altijd volatile)
// -----------------------------------------------------------------------------
// De interrupt schrijft op rx_kop, de hoofdlus leest op rx_staart.
// Zijn ze gelijk, dan is de buffer leeg.
static volatile CAN_DATA_FRAME_STRUCT rx_buffer[RX_BUFFER_GROOTTE];
static volatile uint8_t  rx_kop        = 0;
static volatile uint8_t  rx_staart     = 0;
static volatile uint32_t rx_overloop   = 0;     // frames die niet meer pasten
static volatile uint32_t rx_teller     = 0;     // totaal ontvangen frames
static volatile bool     lb_ontvangen  = false; // loopback-frame gezien
static volatile uint8_t  laatste_eflg  = 0;     // laatste foutvlaggen MCP2515
static volatile bool     fout_gemeld   = false;

static uint32_t tx_teller  = 0;                 // totaal verzonden frames
static bool     led_ok     = false;

// -----------------------------------------------------------------------------
// Prototypes
// -----------------------------------------------------------------------------
void on_can_rx(CAN_DATA_FRAME_STRUCT *frame);
void on_can_err(CAN_ERR_FRAME_STRUCT *err);
uint8_t can_zend(CAN_DATA_FRAME_STRUCT *frame);

static void node_init(void);
static void node_verwerk(const CAN_DATA_FRAME_STRUCT *frame);
static void node_taken(uint32_t nu_ms);


// =============================================================================
// Hulpfuncties (voor iedereen gelijk)
// =============================================================================

// Tijd sinds het opstarten in milliseconden (Pico SDK)
static inline uint32_t get_time_ms(void) {
    return to_ms_since_boot(get_absolute_time());
}

// Board-LED aan of uit, alleen als de wifi-chip goed is opgestart
static void board_led(bool aan) {
    if (led_ok) {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, aan);
    }
}

// Print een frame als  RX ID 0x110 (272)  DLC 2  [01 2A]  dec [1 42]
static void print_frame(const char *richting, const CAN_DATA_FRAME_STRUCT *frame) {
    printf("%s ID 0x%03lX (%lu)  DLC %u  [", richting, (unsigned long)frame->id,
           (unsigned long)frame->id, (unsigned)frame->datalen);
    for (uint8_t i = 0; i < frame->datalen && i < 8; i++) {
        printf(i ? " %02X" : "%02X", frame->data[i]);
    }
    printf("]  dec [");
    for (uint8_t i = 0; i < frame->datalen && i < 8; i++) {
        printf(i ? " %u" : "%u", (unsigned)frame->data[i]);
    }
    printf("]\n");
}

// Verstuurt een frame. Gebruik deze in plaats van can_tx_extended_data_frame,
// dan werken DRY_RUN en DEBUG_MODE vanzelf. Geeft 0 terug als het gelukt is.
uint8_t can_zend(CAN_DATA_FRAME_STRUCT *frame) {
    if (DEBUG_MODE || DRY_RUN) {
        print_frame(DRY_RUN ? "TX (dry run)" : "TX", frame);
    }
    if (DRY_RUN) {
        return 0;
    }
    uint8_t err = can_tx_extended_data_frame(frame);
    if (err) {
        printf("Zenden mislukt, ID 0x%03lX (%lu), fout %u\n", (unsigned long)frame->id,
               (unsigned long)frame->id,
               (unsigned)err);
    } else {
        tx_teller++;
    }
    return err;
}

// Haalt het oudste frame uit de ontvangstbuffer. Geeft false als hij leeg is.
static bool rx_haal(CAN_DATA_FRAME_STRUCT *uit) {
    if (rx_staart == rx_kop) {
        return false;
    }
    const volatile CAN_DATA_FRAME_STRUCT *bron = &rx_buffer[rx_staart];
    uit->id = bron->id;
    uit->datalen = bron->datalen;
    for (uint8_t i = 0; i < 8; i++) {
        uit->data[i] = bron->data[i];
    }
    rx_staart = (rx_staart + 1) & RX_BUFFER_MASKER;
    return true;
}


// =============================================================================
// Stap 1: Loopback zelf-test. Stuurt een testframe en controleert of de callback
// het binnenkrijgt. Zo weet je dat SPI, de interrupt en de callback werken.
// =============================================================================
static void stap_loopback_test(void) {
    can_init(REQOP_LOOPBACK);

    lb_ontvangen = false;
    CAN_DATA_FRAME_STRUCT tx = {.id = LOOPBACK_TEST_ID, .datalen = LOOPBACK_TEST_DLC};
    tx.data[0] = LOOPBACK_TEST_B0;
    can_tx_extended_data_frame(&tx);

    uint32_t start_ms = get_time_ms();
    while (!lb_ontvangen && get_time_ms() - start_ms < LOOPBACK_WACHT_MS) {
        tight_loop_contents();
    }
    printf("Loopback test: %s\n", lb_ontvangen ? "GESLAAGD" : "MISLUKT");

    // Het testframe niet doorgeven aan de applicatie
    rx_staart = rx_kop;
}


// =============================================================================
// Stap 2: Applicatie (non-blocking hoofdlus)
// =============================================================================
static void stap_applicatie(void) {
    can_init(REQOP_NORMAL);
    printf("%s actief, groep %d, matrix %s%s\n", NODE_NAAM, CAN_GROEP,
           CAN_MATRIX_VERSIE, DRY_RUN ? ", DRY RUN" : "");

    uint32_t vorige_hb_ms  = 0;
    uint32_t vorige_log_ms = 0;
    bool     hb_aan        = false;
    CAN_DATA_FRAME_STRUCT frame;

    while (true) {
        uint32_t nu_ms = get_time_ms();

        // Taak 1: alle ontvangen frames verwerken
        while (rx_haal(&frame)) {
            if (DEBUG_MODE) {
                print_frame("RX", &frame);
            }
            node_verwerk(&frame);
        }

        // Taak 2: het werk van deze node. Met een verse tijd, omdat node_verwerk()
        // in taak 1 een tijdstip kan opslaan dat later is dan nu_ms. Met de oude
        // nu_ms wordt nu - laatst dan negatief, en als uint32_t een enorm getal
        // (valse timeout).
        node_taken(get_time_ms());

        // Taak 3: board-LED hartslag (laat zien dat het programma draait)
        if (nu_ms - vorige_hb_ms >= HEARTBEAT_MS) {
            vorige_hb_ms = nu_ms;
            hb_aan = !hb_aan;
            board_led(SHOW_LED_FEEDBACK && hb_aan);
        }

        // Taak 4: CAN-fout melden (hier en niet in de interrupt, printf is daar te traag)
        if (fout_gemeld) {
            fout_gemeld = false;
            printf("CAN-fout gedetecteerd, EFLG 0x%02X (%u)\n", (unsigned)laatste_eflg,
                   (unsigned)laatste_eflg);
        }

        // Taak 5: statusregel
        if (SHOW_STATUS && nu_ms - vorige_log_ms >= LOG_MS) {
            vorige_log_ms = nu_ms;
            printf("Status: RX %lu, TX %lu, overloop %lu\n",
                   (unsigned long)rx_teller, (unsigned long)tx_teller,
                   (unsigned long)rx_overloop);
        }
    }
}


int main() {
    stdio_init_all();

    led_ok = (cyw43_arch_init() == 0);
    board_led(true);

    uint32_t start_ms = get_time_ms();
    while (!stdio_usb_connected() && get_time_ms() - start_ms < USB_WACHT_MS) {
        tight_loop_contents();
    }
    printf("\n%s gestart\n", NODE_NAAM);
    if (!led_ok) {
        printf("LED-init mislukt, programma gaat door\n");
    }

    // Pico 2 (RP2350): een pin is na het opstarten afgeschermd tot hij als GPIO
    // wordt ingesteld. De Les 3-driver doet dat niet voor de INT-pin, en dan komt
    // de interrupt nooit binnen. Daarom hier eerst als ingang instellen.
    gpio_init(MCP_INT_PIN);
    gpio_set_dir(MCP_INT_PIN, GPIO_IN);

    node_init();

    can_set_rx_handler(&on_can_rx);
    can_set_err_handler(&on_can_err);

    if (RUN_LOOPBACK_TEST) {
        stap_loopback_test();
    }
    if (RUN_APPLICATION) {
        stap_applicatie();
    }

    while (true) {
        tight_loop_contents();
    }
}


/* ***************************************************************************
 * CAN CALLBACK FUNCTIES (aangeroepen vanuit de MCP2515-interrupt)
 * Gouden regel: hier alleen snel opslaan, nooit printf, sleep_ms of zware code.
 * ***************************************************************************/

void on_can_rx(CAN_DATA_FRAME_STRUCT *frame) {
    rx_teller++;
    if (frame->id == LOOPBACK_TEST_ID) {
        lb_ontvangen = true;
    }

    uint8_t volgende = (rx_kop + 1) & RX_BUFFER_MASKER;
    if (volgende == rx_staart) {
        rx_overloop++;          // buffer vol, dit frame gaat verloren
        return;
    }
    volatile CAN_DATA_FRAME_STRUCT *doel = &rx_buffer[rx_kop];
    doel->id = frame->id;
    doel->datalen = frame->datalen;
    for (uint8_t i = 0; i < 8; i++) {
        doel->data[i] = frame->data[i];
    }
    rx_kop = volgende;          // pas na het kopieren, dan leest de lus nooit half
}

void on_can_err(CAN_ERR_FRAME_STRUCT *err) {
    laatste_eflg = err->rEFLG;
    fout_gemeld = true;
}


/* ***************************************************************************
 * 2. JOUW NODE
 * Hieronder komt de logica van je eigen node. De functies worden vanzelf
 * aangeroepen door de code hierboven.
 * ***************************************************************************/

// Eenmalig bij het opstarten, voordat de CAN-driver start.
// Zet hier je pinnen klaar (gpio_init, gpio_set_dir, gpio_pull_up ...).
static void node_init(void) {
}

// Voor elk ontvangen frame, in de hoofdlus (dus niet in de interrupt).
// Filter op de ID's uit can_matrix.h waar jouw node naar luistert.
// Met CAN_MASK_BEIDE_GROEPEN ontvang je beide groepen van een node.
static void node_verwerk(const CAN_DATA_FRAME_STRUCT *frame) {
    (void)frame;
}

// Elke ronde van de hoofdlus. Doe hier niets dat blokkeert, maar werk met
// tijden, bijvoorbeeld  if (nu_ms - vorige_ms >= CAN_CYCLUS_..._MS) { ... }
// Versturen gaat met can_zend().
static void node_taken(uint32_t nu_ms) {
    (void)nu_ms;
}

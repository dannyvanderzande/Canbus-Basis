# Canbus-Basis

Basiscode voor een node op het CAN-netwerk van de tractor (CAN-project, Avans). Elke groep begint met deze bestanden en voegt alleen de eigen logica toe.

Hardware: Raspberry Pi Pico 2 W met een MCP2515 CAN-module (kristal 8 MHz).
Bus: 250 kbit/s, 29-bit extended frames.

## Over dit project

In het CAN-project van Avans (ETD-B, Digitale systemen) bouwt de klas samen het elektrische netwerk van een tractor na. Elke functie van de tractor is een eigen node, zoals de richtingaanwijzers, de achterlichten, het dashboard, de motorbewaking, de versnellingsbak en de GPS. Elke node wordt door twee groepen gebouwd, en alle nodes communiceren met elkaar over één gedeelde CAN-bus.

Zo'n netwerk werkt alleen als iedereen dezelfde snelheid, hetzelfde frameformaat en dezelfde ID's gebruikt. Deze repo bundelt daarom alles wat voor elke node gelijk is.

- De afspraken die de klas samen heeft vastgesteld, als document en als code (`can_matrix.h`).
- Een basisprogramma waar elke groep mee begint, zodat opstarten, zenden, ontvangen en zelftest overal hetzelfde werken.
- De CAN-driver uit Les 3, een introductie op CAN en het aansluitschema.

## Documentatie

| Map | Bestand | Doel |
| --- | --- | --- |
| `docs/introductie` | [CAN-bus-introductie.docx](docs/introductie/CAN-bus-introductie.docx) | Achtergrond over CAN. Hoe de bus werkt, bittiming, frames, arbitrage, foutafhandeling, berichtontwerp en foutzoeken. Lees dit eerst als CAN nieuw voor je is. |
| `docs/afspraken` | [CAN-afspraken-tractornetwerk.docx](docs/afspraken/CAN-afspraken-tractornetwerk.docx) | De met de klas vastgestelde afspraken voor elke node. Bekabeling, snelheid, frameformaat, ID-tabel en de regels per bericht. `can_matrix.h` is hiervan de code-versie. |
| `docs/aansluitschema` | [algemeen_aansluitschema.pdf](docs/aansluitschema/algemeen_aansluitschema.pdf) | Hoe je de MCP2515 op de Pico 2 W aansluit, met de spanningsdelers. Ook als [afbeelding](docs/aansluitschema/algemeen_aansluitschema.png). |
| `docs/pinout` | [pico-2w-pinout.png](docs/pinout/pico-2w-pinout.png) | Pinout van de Raspberry Pi Pico 2 W. Welke GPIO op welke fysieke pin zit en welke functies (SPI, I2C, UART, ADC) elke pin heeft. Handig als je eigen knoppen, LED's of een display aansluit. |

## In het kort

1. Maak in VS Code een nieuw Pico-project en zet deze 5 bestanden erin.
2. Pas in `main.c` het blok **1. INSTELLINGEN VAN JOUW NODE** aan.
3. Schrijf je eigen logica in het blok **2. JOUW NODE** onderaan `main.c`.
4. Kijk in `can_matrix.h` welk ID, welke lengte en welke cyclustijd bij jouw node horen.

De andere bestanden pas je niet aan.

## Welk bestand doet wat

| Bestand | Wat het doet | Aanpassen? |
| --- | --- | --- |
| `main.c` | Het programma van je node. Start alles op, ontvangt en verstuurt frames en roept jouw functies aan. | Ja, alleen blok 1 en blok 2 |
| `can_matrix.h` | De afspraken die voor het hele netwerk gelden. Busnelheid, het ID, de lengte en de cyclustijd van elke node, plus hulpfuncties voor getallen en bewaking. | Nee, voor iedereen gelijk |
| `mcp2515.c` | De CAN-driver uit Les 3. Praat via SPI met de MCP2515. | Nee |
| `mcp2515.h` | De functies van de driver die `main.c` gebruikt. | Nee |
| `mcp2515_regs.h` | Namen van de registers in de MCP2515. | Nee |
| `docs/` | Introductie, afspraken, aansluitschema en pinout, zie Documentatie hierboven. | Nee |

Aan de driver zijn twee dingen veranderd ten opzichte van Les 3.

- De bittiming is ingesteld op 250 kbit/s bij een kristal van 8 MHz met een sample point van 87,5 % (CNF1 0x00 (0), CNF2 0xBC (188), CNF3 0x01 (1)). Dat is de afspraak voor het hele netwerk.
- De interrupt-afhandeling werkt nu alle vlaggen af, ook als beide ontvangstbuffers tegelijk vol zijn of er een foutvlag staat. In de originele versie bleef INT dan laag hangen en ontving de node na het eerste bericht niets meer. Fouten gaan nu ook echt naar `on_can_err()`.

Daarnaast zet `main.c` bij het opstarten GP21 (INT) eerst als GPIO-ingang. Op de Pico 2 (RP2350) is een pin anders afgeschermd en komt de interrupt nooit binnen.

## Hoe main.c in elkaar zit

`main.c` is van boven naar beneden zo opgebouwd. Alleen de twee vetgedrukte delen zijn van jou.

| Deel | Inhoud |
| --- | --- |
| Includes | Pico SDK en de CAN-driver |
| **1. Instellingen van jouw node** | `NODE_NAAM`, `CAN_GROEP` (1 of 2) en je eigen pinnen |
| Vlaggen | `RUN_...`, `SHOW_...`, `DEBUG_MODE` en `DRY_RUN` om onderdelen aan of uit te zetten |
| Constanten | tijden, loopback-testbericht, grootte van de ontvangstbuffer |
| Hulpfuncties | `can_zend()`, tijd in ms, frame printen, ontvangstbuffer lezen |
| Loopback-test | controleert bij het opstarten of SPI, interrupt en callback werken |
| Hoofdlus | verwerkt ontvangen frames, roept `node_taken()` aan, LED en statusregel |
| Callbacks | `on_can_rx()` en `on_can_err()`, draaien in de interrupt |
| **2. Jouw node** | `node_init()`, `node_verwerk()` en `node_taken()` |

### De drie functies van jouw node

| Functie | Wanneer | Waarvoor |
| --- | --- | --- |
| `node_init()` | eenmalig bij het opstarten | pinnen klaarzetten met `gpio_init` en `gpio_set_dir` |
| `node_verwerk(frame)` | voor elk ontvangen frame | kijken of het ID voor jou is en de data gebruiken |
| `node_taken(nu_ms)` | elke ronde van de hoofdlus | je eigen bericht versturen, uitgangen aansturen, timeouts bewaken |

Deze functies draaien in de hoofdlus, niet in de interrupt. Je mag er dus gewoon `printf` gebruiken. Gebruik geen `sleep_ms`, maar werk met tijden, zoals hieronder.

### Voorbeeld voor een node die zendt

```c
static uint8_t alive = 0;

static void node_taken(uint32_t nu_ms) {
    static uint32_t vorige_ms = 0;
    if (nu_ms - vorige_ms >= CAN_CYCLUS_RICHTING_ALARM_MS) {
        vorige_ms = nu_ms;
        CAN_DATA_FRAME_STRUCT frame = {.id = CAN_ID_RICHTING_ALARM,
                                       .datalen = CAN_DLC_RICHTING_ALARM};
        frame.data[0] = 0;              // jouw data
        frame.data[1] = alive++;        // laatste byte = alive counter
        can_zend(&frame);
    }
}
```

### Voorbeeld voor een node die ontvangt

```c
static uint8_t  richting_data   = 0;
static uint32_t richting_tijd_ms = 0;

static void node_verwerk(const CAN_DATA_FRAME_STRUCT *frame) {
    // Masker zodat je het bericht van beide groepen van die node ontvangt
    if ((frame->id & CAN_MASK_BEIDE_GROEPEN) == CAN_ID_RICHTING_ALARM_BASIS
        && frame->datalen == CAN_DLC_RICHTING_ALARM) {
        richting_data    = frame->data[0];
        richting_tijd_ms = get_time_ms();
    }
}
```

Bewaken of de zender er nog is, doe je in `node_taken()` met `can_timeout(nu_ms, richting_tijd_ms, CAN_CYCLUS_RICHTING_ALARM_MS)`. Geeft die `true`, kies dan een veilige toestand.

### Vlaggen bovenin main.c

| Vlag | Doet |
| --- | --- |
| `RUN_LOOPBACK_TEST` | zelftest bij het opstarten |
| `RUN_APPLICATION` | de hoofdlus draaien |
| `SHOW_LED_FEEDBACK` | board-LED laten knipperen als hartslag |
| `SHOW_STATUS` | elke seconde het aantal ontvangen en verzonden frames printen |
| `DEBUG_MODE` | elk ontvangen en verzonden frame printen |
| `DRY_RUN` | frames alleen printen, niet echt op de bus zetten |

## can_matrix.h

Op een CAN-bus heeft een bericht geen adres maar een ID. Dat ID zegt wat voor bericht het is, en een lager ID gaat voor bij drukte. Daarom moet iedereen precies dezelfde ID's, lengtes en cyclustijden gebruiken. Die staan in `can_matrix.h`.

- Iedereen gebruikt **hetzelfde, ongewijzigde** bestand. Alle nodes staan erin, ook die je niet gebruikt. Een `#define` kost geen geheugen.
- Wil je iets aan de afspraken veranderen, overleg dan. Daarna krijgt iedereen een nieuwe versie.
- `CAN_GROEP` moet gedefinieerd zijn **voor** `#include "can_matrix.h"`. In `main.c` staat dat al goed.

Per node staan er vier namen in.

| Naam | Betekenis | Gebruik |
| --- | --- | --- |
| `CAN_ID_..._BASIS` | ID van groep 1 | bij ontvangen, met `CAN_MASK_BEIDE_GROEPEN` |
| `CAN_ID_...` | ID van jouw groep (groep 2 = basis + 1) | bij zenden |
| `CAN_DLC_...` | aantal databytes | bij zenden en om te controleren bij ontvangen |
| `CAN_CYCLUS_..._MS` | hoe vaak het bericht komt | bij zenden en voor de timeout |

### ID-tabel versie 1.0

| Prio | Groep 1 | Groep 2 | Node | Groepen | DLC | Cyclus |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 0x100 (256) | 0x101 (257) | Claxon drukknop | 15 en 16 | 2 | 100 ms |
| 2 | 0x110 (272) | 0x111 (273) | Richtingaanwijzer / Alarmlichten | 3 en 4 | 2 | 500 ms |
| 3 | 0x120 (288) | 0x121 (289) | Achterlicht unit | 5 en 6 | 3 | 1000 ms |
| 4 | 0x130 (304) | 0x131 (305) | Autopilot | 7 en 8 | 3 | 200 ms |
| 5 | 0x140 (320) | 0x141 (321) | Automatische versnellingsbak | 17 en 18 | 4 | 100 ms |
| 6 | 0x150 (336) | 0x151 (337) | Engine power monitoring | 11 en 12 | 7 | 100 ms |
| 7 | 0x160 (352) | 0x161 (353) | Engine status monitoring | 9 en 10 | 5 | 1000 ms |
| 8 | 0x170 (368) | 0x171 (369) | GPS positie | 1 en 2 | 8 | 200 ms |
| 8 | 0x172 (370) | 0x173 (371) | GPS status | 1 en 2 | 7 | 200 ms |
| 9 | 0x180 (384) | 0x181 (385) | Dashboard | 13 en 14 | 2 | 1000 ms |
| 10 | 0x190 (400) | 0x191 (401) | Claxon (terugmelding) | 19 en 20 | 2 | 1000 ms |

0x000 (0) t/m 0x0FF (255) is gereserveerd voor een noodstop. 0x700 (1.792) t/m 0x7FF (2.047) is vrij om mee te testen.

### Regels voor elk bericht

- De laatste byte is de alive counter. Die telt bij elke verzending 1 op.
- Getallen van meer dan 1 byte zet je met de laagste byte eerst. Gebruik `can_put_u16()`, `can_get_u16()` en de andere hulpfuncties.
- Ongebruikte bits zijn 0. 0xFF (255) betekent "niet beschikbaar", 0xFE (254) betekent "fout".
- Komt een bericht 3 keer de cyclustijd niet binnen, dan kiest de ontvanger een veilige toestand.
- Hetzelfde bericht hooguit elke 20 ms versturen.
- Wat de databytes betekenen, bepaalt de groep die het bericht verstuurt.

### Waarom staat er static inline voor de hulpfuncties?

De hulpfuncties staan in een header die je met `#include` in je code plakt. `static` zorgt dat er geen dubbele functies ontstaan als meerdere .c bestanden de header gebruiken. `inline` vraagt de compiler de korte functie direct in te voegen. Zo heeft `can_matrix.h` geen apart .c bestand nodig.

## Project maken in VS Code

1. Installeer in VS Code de extensie **Raspberry Pi Pico** en open hem in de linker balk.
2. Kies **New C/C++ Project**. Board `Pico 2 W`, geef het project de naam van je node en maak het aan.
3. Kopieer de 5 bestanden uit deze repo naar de projectmap. Vervang de `.c` die de extensie aanmaakte door `main.c`.
4. Pas in `CMakeLists.txt` drie dingen aan. Vervang `MijnNode` door je projectnaam.

   ```cmake
   add_executable(MijnNode
       main.c
       mcp2515.c
   )

   pico_enable_stdio_usb(MijnNode 1)

   target_link_libraries(MijnNode
       pico_stdlib
       hardware_spi
       hardware_gpio
       pico_cyw43_arch_none
   )
   ```

5. Klik op **Compile** en flash met **Run**, of sleep het `.uf2` uit `build` naar de Pico terwijl je BOOTSEL ingedrukt houdt.
6. Open de Serial Monitor. Je ziet `CAN-basis gestart` en `Loopback test: GESLAAGD`, en de board-LED knippert.

## Aansluiten

![Aansluitschema Pico 2 W en MCP2515](docs/aansluitschema/algemeen_aansluitschema.png)

Printversie: [docs/aansluitschema/algemeen_aansluitschema.pdf](docs/aansluitschema/algemeen_aansluitschema.pdf)

| MCP2515 | Pico 2 W |
| --- | --- |
| VCC | VBUS (pin 40, 5 V) |
| GND | GND (pin 38) |
| CS | GP17 (pin 22) |
| SO | GP16 (pin 21), via spanningsdeler |
| SI | GP19 (pin 25) |
| SCK | GP18 (pin 24) |
| INT | GP21 (pin 27), via spanningsdeler |

De module werkt op 5 V, de Pico verdraagt maximaal 3,3 V. Zet daarom op **SO en INT** een spanningsdeler van 1,8 kΩ in serie en 3 kΩ naar GND. De weerstand van 120 Ω op de module plaats je alleen op de twee nodes aan de uiteinden van de bus.

### Pinout Pico 2 W

Voor je eigen pinnen (knoppen, LED's, display) kun je de pinout gebruiken. De pinnen hierboven zijn al bezet door de MCP2515: GP16 t/m GP19 (SPI0) en GP21 (INT).

![Pinout Raspberry Pi Pico 2 W](docs/pinout/pico-2w-pinout.png)

Afbeelding: Raspberry Pi Ltd, licentie CC BY-SA 4.0.

## Problemen

| Wat je ziet | Waarschijnlijke oorzaak |
| --- | --- |
| `Loopback test: MISLUKT` | SPI of INT verkeerd aangesloten, of de module krijgt geen 5 V |
| Loopback lukt, maar er komt niets binnen | geen tweede node actief, of CAN_H en CAN_L verwisseld |
| Alleen CAN-foutmeldingen | andere bitsnelheid of kristal dan de rest, of afsluiting ontbreekt |
| `overloop` in de statusregel loopt op | `node_verwerk()` of `node_taken()` doet te veel per ronde |
| Waarden kloppen niet | verkeerde byte-volgorde of andere versie van `can_matrix.h` |

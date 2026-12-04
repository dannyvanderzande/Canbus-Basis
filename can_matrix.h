// >>> In dit bestand pas je NIETS aan. Je instellingen staan bovenaan main.c. <<<
// =============================================================================
//
//   can_matrix.h
//   Gedeelde CAN-afspraken voor het tractornetwerk (CAN project, Avans)
//
//   Versie: zie CAN_MATRIX_VERSIE hieronder
//
// =============================================================================
//
//   WAT IS DIT BESTAND?
//   Hierin staan alleen de afspraken die voor ALLE nodes gelijk moeten zijn,
//   zodat de nodes samen op een bus werken:
//     - de snelheid van de bus
//     - welk ID elke zender mag versturen, met de lengte en de cyclustijd
//     - welk ID elke ontvanger mag gebruiken voor een terugmelding (optioneel)
//     - de algemene regels (alive counter, byte-volgorde, timeout)
//     - een paar generieke hulpfuncties
//
//   WAT STAAT ER BEWUST NIET IN?
//   De inhoud van een bericht, dus wat elke byte en elke bit betekent en hoe
//   je waarden omrekent, is het ontwerp van de groep die die node bouwt.
//   Dat zet je in je eigen .c bestand, niet hier. Zo doet dit bestand niet
//   al het werk van elke node voor je.
//
//   ALLE NODES STAAN ERIN, OOK ALS JE ZE NIET GEBRUIKT
//   Elk project krijgt exact hetzelfde bestand. In je eigen code gebruik je
//   alleen de namen van berichten die jouw node verstuurt of ontvangt. De
//   rest kost niets, want een #define neemt geen geheugen in. Dun dit
//   bestand dus niet uit, anders lopen de kopieen uit elkaar.
//
//   Meer uitleg staat in de README van het basisproject (GitHub Canbus-Basis).
//
//   HOE GEBRUIK JE HET?
//   1. Zet dit bestand in je projectmap, naast je eigen .c bestanden.
//   2. Zet bovenaan je eigen code, VOOR de include, je groepsnummer:
//
//          #define CAN_GROEP 1          // 1 of 2, zie de groepsindeling
//          #include "can_matrix.h"
//
//   3. Gebruik voor het ID, de lengte en de cyclus de namen uit dit bestand.
//      Dus CAN_ID_RICHTING_ALARM en niet 0x110 (272).
//   4. Zet in je ontvanger het filter op het ID van je eigen zender, zie
//      sectie 1. Dan reageert hij niet op de berichten van andere groepen.
//
//   NIET ZELF AANPASSEN
//   Wil je iets aan de afspraken veranderen? Overleg met de beheerder.
//   Na een wijziging krijgt iedereen een nieuwe versie van dit bestand.
//
//   Werkt in gewone C (Pico SDK) en in Arduino (C++). Geen library nodig.
//
// =============================================================================

#ifndef CAN_MATRIX_H
#define CAN_MATRIX_H

#include <stdint.h>     // voor uint8_t, uint16_t, int32_t enzovoort
#include <stdbool.h>    // voor bool, true en false

// Versie van de afspraken. Print deze bij het opstarten, dan zie je meteen
// of iedereen dezelfde versie gebruikt.
#define CAN_MATRIX_VERSIE           "2.0"


// =============================================================================
//   1. JOUW GROEP
// =============================================================================
//
//   Elke groep bouwt een zender en een ontvanger. Alle nodes van de klas
//   hangen op een bus en zien dus elkaars berichten, maar alleen de zender
//   en ontvanger van dezelfde groep reageren op elkaar.
//
//   Elke node-functie wordt door twee groepen gebouwd. Twee nodes mogen nooit
//   hetzelfde ID versturen, anders botsen hun berichten op de bus.
//   Daarom de afspraak:
//
//       Groep 1 verstuurt op het basis-ID         (bijvoorbeeld 0x110 (272))
//       Groep 2 verstuurt op het basis-ID + 1     (bijvoorbeeld 0x111 (273))
//
//   Als je CAN_GROEP goed zet, is bijvoorbeeld CAN_ID_RICHTING_ALARM vanzelf
//   het ID van jouw groep.
//
//   ONTVANGEN: ALLEEN JE EIGEN GROEP
//   Je ontvanger laat met het hardwarefilter van de MCP2515 alleen het ID
//   van je eigen zender door:
//
//       can_set_filter(CAN_ID_RICHTING_ALARM, CAN_MASK_EXACT);  // voor can_init()
//
//   TERUGMELDING VAN DE ONTVANGER (optioneel)
//   Wil je ontvanger iets terugsturen naar je zender (bijvoorbeeld "lamp
//   kapot")? Gebruik dan het terugmeld-ID, CAN_ID_..._TERUG. Dat is het
//   zend-ID plus CAN_OFFSET_TERUG (0x100 (256)), dus voor groep 1 van node 2
//   0x210 (528). Een terugmelding is NIET verplicht, gebruik hem alleen als je
//   node er iets aan heeft. Zo blijven de zend-ID's gelijk en hebben terugmeldingen
//   altijd een lagere prioriteit dan de gewone berichten. Inhoud, lengte en
//   cyclustijd van de terugmelding bepaalt de groep zelf.

// Controle: is CAN_GROEP wel ingesteld? Zo niet, dan stopt het compileren.
#ifndef CAN_GROEP
#error "Zet #define CAN_GROEP 1 (of 2) in je code, voor #include \"can_matrix.h\""
#endif
#if (CAN_GROEP != 1) && (CAN_GROEP != 2)
#error "CAN_GROEP moet 1 of 2 zijn"
#endif

// Rekent het basis-ID om naar het ID van jouw groep (groep 2 telt er 1 bij op)
//   Groep 1   CAN_GROEP - 1 = 0   dus basis + 0   bijv. 0x110 (272)
//   Groep 2   CAN_GROEP - 1 = 1   dus basis + 1   bijv. 0x111 (273)
// De haakjes om (basis) zorgen dat een berekening als argument goed gaat.
#define CAN_ID_EIGEN(basis)         ((basis) + (CAN_GROEP - 1))

// Van welke groep komt een ontvangen bericht? Geeft 1 of 2 terug.
//   & 0x01 (1)  houdt alleen het laatste bit over (0 = groep 1, 1 = groep 2)
//   + 1     maakt daar groepsnummer 1 of 2 van
// Voorbeeld: CAN_ID_GROEP_VAN(0x111 (273)) geeft 2
#define CAN_ID_GROEP_VAN(id)        (((id) & 0x01) + 1)

// Afstand tussen het zend-ID en het terugmeld-ID van dezelfde groep (optioneel)
#define CAN_OFFSET_TERUG            0x100    // dec 256

// Masker voor can_set_filter: alle 29 bits moeten kloppen, dus precies een ID.
#define CAN_MASK_EXACT              0x1FFFFFFF  // dec 536.870.911

// Masker voor de GPS-ontvanger. Die moet twee ID's ontvangen, positie en
// status. Bit 1 (waarde 2) mag verschillen, het groepsbit (bit 0) niet. Zo
// komen 0x170 (368) en 0x172 (370) van groep 1 door, en niets van groep 2.
// Gebruik met ONTVANG_ID = CAN_ID_GPS_POSITIE.
#define CAN_MASK_GPS                0x1FFFFFFD  // dec 536.870.909

// Masker om berichten van BEIDE groepen te herkennen. Alleen voor diagnose
// (bijvoorbeeld een bus-monitor), NIET in je ontvanger, die luistert alleen
// naar de eigen groep.
// 0x7FE (2.046) is binair 111 1111 1110, alleen het laatste bit (het groepsbit) is 0.
// Na (id & masker) zijn 0x110 (272) en 0x111 (273) allebei 0x110 (272), het basis-ID.
#define CAN_MASK_BEIDE_GROEPEN      0x7FE    // dec 2.046


// =============================================================================
//   2. SNELHEID VAN DE BUS
// =============================================================================
//
//   Alle nodes praten even snel: 250 kbit/s. De MCP2515 stel je in met drie
//   registers, CNF1, CNF2 en CNF3. Welke waarden je nodig hebt hangt af van
//   het kristal op je module. Kijk op het zilveren blokje, daar staat 8.000
//   of 16.000.

#define CAN_BITRATE                 250000      // bits per seconde

// Module met een kristal van 8 MHz (zoals de module die op BrightSpace is gelinkt)
#define CAN_CNF1_8MHZ               0x00    // dec 0
#define CAN_CNF2_8MHZ               0xBC    // dec 188
#define CAN_CNF3_8MHZ               0x01    // dec 1

// Module met een kristal van 16 MHz (waarschijnlijk niet van toepassing!)
#define CAN_CNF1_16MHZ              0x01    // dec 1
#define CAN_CNF2_16MHZ              0xBC    // dec 188
#define CAN_CNF3_16MHZ              0x01    // dec 1


// =============================================================================
//   3. ALGEMENE AFSPRAKEN
// =============================================================================
//
//   - Elk bericht heeft een vast ID van 29 bits (extended CAN-frame), want
//     iedereen gebruikt de Les 3-driver die extended verstuurt.
//   - Elk bericht heeft een vaste lengte (de DLC) en een vaste cyclustijd.
//   - De LAATSTE byte van een bericht is de alive counter. Die telt bij elk
//     verstuurd bericht 1 op. Zo ziet de ontvanger dat de zender nog leeft.
//   - Getallen van meer dan 1 byte: LAAGSTE byte eerst. Gebruik de
//     hulpfuncties onderaan dit bestand.
//   - Bits die je niet gebruikt, maak je altijd 0.
//   - Krijg je een bericht 3 keer de cyclustijd niet binnen? Dan is die node
//     weg en kiest jouw node een veilige toestand.

// Speciale waarden, voor iedereen gelijk zodat een ontvanger ze herkent
#define CAN_NIET_BESCHIKBAAR_U8     0xFF        // er is (nog) geen meting (dec 255)
#define CAN_FOUT_U8                 0xFE        // de sensor is kapot (dec 254)
#define CAN_NIET_BESCHIKBAAR_U16    0xFFFF      // hetzelfde, voor 2 bytes (dec 65.535)
#define CAN_FOUT_U16                0xFFFE    // dec 65.534
#define CAN_NIET_BESCHIKBAAR_I32    0x7FFFFFFF  // hetzelfde, voor 4 bytes (dec 2.147.483.647)

// Timing
#define CAN_TIMEOUT_FACTOR          3           // node weg na 3 x de cyclustijd
#define CAN_MIN_TUSSENTIJD_MS       20          // stuur hetzelfde bericht hooguit
                                                // elke 20 ms (bijv. denderende knop)

// ID's 0x700 (1.792) t/m 0x7FF (2.047) zijn vrij om mee te testen. Nooit in de eindversie.
#define CAN_ID_TEST_MIN             0x700    // dec 1.792


// =============================================================================
//   4. ID-TABEL VAN ALLE NODES (vastgesteld, versie 2.0)
// =============================================================================
//
//   Een LAAG ID betekent een HOGE prioriteit. Willen twee nodes tegelijk
//   zenden, dan gaat het laagste ID voor. Volgorde: eerst veiligheid, dan
//   besturing en aandrijving, dan meten en informeren.
//
//   Per node staan hier alleen het ID, de lengte en de cyclustijd. Wat er IN
//   het bericht staat, legt de groep vast in zijn eigen code.
//
//   Zender = het bericht van de zender van de groep. Terug = de optionele
//   terugmelding van de ontvanger van dezelfde groep (zend-ID + 0x100 (256)).
//
//                Zender                     Terugmelding (optioneel)
//   Prio  Groep 1      Groep 2      Groep 1      Groep 2      Node                               Groepen
//   ----  -----------  -----------  -----------  -----------  ---------------------------------  -------
//    1    0x100 (256)  0x101 (257)  0x200 (512)  0x201 (513)  Claxon drukknop                    15 en 16
//    2    0x110 (272)  0x111 (273)  0x210 (528)  0x211 (529)  Richtingaanwijzer / Alarmlichten   3 en 4
//    3    0x120 (288)  0x121 (289)  0x220 (544)  0x221 (545)  Achterlicht unit                   5 en 6
//    4    0x130 (304)  0x131 (305)  0x230 (560)  0x231 (561)  Autopilot                          7 en 8
//    5    0x140 (320)  0x141 (321)  0x240 (576)  0x241 (577)  Automatische versnellingsbak       17 en 18
//    6    0x150 (336)  0x151 (337)  0x250 (592)  0x251 (593)  Engine power monitoring            11 en 12
//    7    0x160 (352)  0x161 (353)  0x260 (608)  0x261 (609)  Engine status monitoring           9 en 10
//    8    0x170 (368)  0x171 (369)  0x270 (624)  0x271 (625)  GPS positie                        1 en 2
//    8    0x172 (370)  0x173 (371)  -            -            GPS status                         1 en 2
//    9    0x180 (384)  0x181 (385)  0x280 (640)  0x281 (641)  Dashboard                          13 en 14
//   10    0x190 (400)  0x191 (401)  0x290 (656)  0x291 (657)  Claxon                             19 en 20
//
//   Vrij: 0x000 (0) t/m 0x0FF (255) voor een eventuele noodstop, 0x700 (1.792) t/m 0x7FF (2.047) test.
//
//   Per node steeds:
//     CAN_ID_..._BASIS    het zend-ID van groep 1
//     CAN_ID_...          het zend-ID van JOUW groep (zender en ontvangstfilter)
//     CAN_ID_..._TERUG    het terugmeld-ID van JOUW groep (optioneel)
//     CAN_DLC_...         het aantal databytes van het zendbericht
//     CAN_CYCLUS_..._MS   hoe vaak het zendbericht verstuurd wordt

// Prio 1   Claxon drukknop
#define CAN_ID_CLAXON_KNOP_BASIS        0x100    // dec 256
#define CAN_ID_CLAXON_KNOP              CAN_ID_EIGEN(CAN_ID_CLAXON_KNOP_BASIS)
#define CAN_ID_CLAXON_KNOP_TERUG        CAN_ID_EIGEN(CAN_ID_CLAXON_KNOP_BASIS + CAN_OFFSET_TERUG)   // optioneel
#define CAN_DLC_CLAXON_KNOP             2
#define CAN_CYCLUS_CLAXON_KNOP_MS       100

// Prio 2   Richtingaanwijzer / Alarmlichten
#define CAN_ID_RICHTING_ALARM_BASIS     0x110    // dec 272
#define CAN_ID_RICHTING_ALARM           CAN_ID_EIGEN(CAN_ID_RICHTING_ALARM_BASIS)
#define CAN_ID_RICHTING_ALARM_TERUG     CAN_ID_EIGEN(CAN_ID_RICHTING_ALARM_BASIS + CAN_OFFSET_TERUG)   // optioneel
#define CAN_DLC_RICHTING_ALARM          2
#define CAN_CYCLUS_RICHTING_ALARM_MS    500

// Prio 3   Achterlicht unit
#define CAN_ID_ACHTERLICHT_BASIS        0x120    // dec 288
#define CAN_ID_ACHTERLICHT              CAN_ID_EIGEN(CAN_ID_ACHTERLICHT_BASIS)
#define CAN_ID_ACHTERLICHT_TERUG        CAN_ID_EIGEN(CAN_ID_ACHTERLICHT_BASIS + CAN_OFFSET_TERUG)   // optioneel
#define CAN_DLC_ACHTERLICHT             3
#define CAN_CYCLUS_ACHTERLICHT_MS       1000

// Prio 4   Autopilot
#define CAN_ID_AUTOPILOT_BASIS          0x130    // dec 304
#define CAN_ID_AUTOPILOT                CAN_ID_EIGEN(CAN_ID_AUTOPILOT_BASIS)
#define CAN_ID_AUTOPILOT_TERUG          CAN_ID_EIGEN(CAN_ID_AUTOPILOT_BASIS + CAN_OFFSET_TERUG)   // optioneel
#define CAN_DLC_AUTOPILOT               3
#define CAN_CYCLUS_AUTOPILOT_MS         200

// Prio 5   Automatische versnellingsbak
#define CAN_ID_VERSNELLINGSBAK_BASIS    0x140    // dec 320
#define CAN_ID_VERSNELLINGSBAK          CAN_ID_EIGEN(CAN_ID_VERSNELLINGSBAK_BASIS)
#define CAN_ID_VERSNELLINGSBAK_TERUG    CAN_ID_EIGEN(CAN_ID_VERSNELLINGSBAK_BASIS + CAN_OFFSET_TERUG)   // optioneel
#define CAN_DLC_VERSNELLINGSBAK         4
#define CAN_CYCLUS_VERSNELLINGSBAK_MS   100

// Prio 6   Engine power monitoring
#define CAN_ID_ENGINE_POWER_BASIS       0x150    // dec 336
#define CAN_ID_ENGINE_POWER             CAN_ID_EIGEN(CAN_ID_ENGINE_POWER_BASIS)
#define CAN_ID_ENGINE_POWER_TERUG       CAN_ID_EIGEN(CAN_ID_ENGINE_POWER_BASIS + CAN_OFFSET_TERUG)   // optioneel
#define CAN_DLC_ENGINE_POWER            7
#define CAN_CYCLUS_ENGINE_POWER_MS      100

// Prio 7   Engine status monitoring
#define CAN_ID_ENGINE_STATUS_BASIS      0x160    // dec 352
#define CAN_ID_ENGINE_STATUS            CAN_ID_EIGEN(CAN_ID_ENGINE_STATUS_BASIS)
#define CAN_ID_ENGINE_STATUS_TERUG      CAN_ID_EIGEN(CAN_ID_ENGINE_STATUS_BASIS + CAN_OFFSET_TERUG)   // optioneel
#define CAN_DLC_ENGINE_STATUS           5
#define CAN_CYCLUS_ENGINE_STATUS_MS     1000

// Prio 8   GPS positie
#define CAN_ID_GPS_POSITIE_BASIS        0x170    // dec 368
#define CAN_ID_GPS_POSITIE              CAN_ID_EIGEN(CAN_ID_GPS_POSITIE_BASIS)
#define CAN_ID_GPS_POSITIE_TERUG        CAN_ID_EIGEN(CAN_ID_GPS_POSITIE_BASIS + CAN_OFFSET_TERUG)   // optioneel
#define CAN_DLC_GPS_POSITIE             8
#define CAN_CYCLUS_GPS_MS               200     // geldt voor positie en status

// Prio 8   GPS status
#define CAN_ID_GPS_STATUS_BASIS         0x172    // dec 370
#define CAN_ID_GPS_STATUS               CAN_ID_EIGEN(CAN_ID_GPS_STATUS_BASIS)
#define CAN_DLC_GPS_STATUS              7

// Prio 9   Dashboard
#define CAN_ID_DASHBOARD_BASIS          0x180    // dec 384
#define CAN_ID_DASHBOARD                CAN_ID_EIGEN(CAN_ID_DASHBOARD_BASIS)
#define CAN_ID_DASHBOARD_TERUG          CAN_ID_EIGEN(CAN_ID_DASHBOARD_BASIS + CAN_OFFSET_TERUG)   // optioneel
#define CAN_DLC_DASHBOARD               2
#define CAN_CYCLUS_DASHBOARD_MS         1000

// Prio 10  Claxon (status)
#define CAN_ID_CLAXON_BASIS             0x190    // dec 400
#define CAN_ID_CLAXON                   CAN_ID_EIGEN(CAN_ID_CLAXON_BASIS)
#define CAN_ID_CLAXON_TERUG             CAN_ID_EIGEN(CAN_ID_CLAXON_BASIS + CAN_OFFSET_TERUG)   // optioneel
#define CAN_DLC_CLAXON                  2
#define CAN_CYCLUS_CLAXON_MS            1000


// =============================================================================
//   5. GETALLEN VAN MEERDERE BYTES IN EEN BERICHT ZETTEN
// =============================================================================
//
//   Afspraak: de LAAGSTE byte komt eerst. Deze hulpjes zijn voor iedereen
//   gelijk, zodat zender en ontvanger een getal op dezelfde manier lezen.
//
//   can_put_...(data, positie, waarde)   zet een getal in het bericht
//   can_get_...(data, positie)           haalt een getal uit het bericht
//
//   u16 = 2 bytes zonder min-teken   i16 = 2 bytes met min-teken
//   i32 = 4 bytes met min-teken
//
//   Parameters bij alle functies:
//     data     de databytes van het bericht, bijv. frame.data
//     pos      op welke byte het getal begint (0 = eerste byte)
//     waarde   het getal dat je erin zet (alleen bij can_put_...)
//
//   Let op, de functies controleren niet of pos binnen het bericht valt.
//   Een u16 op pos 7 schrijft voorbij de 8 databytes. Kies pos dus zelf goed.
//
//   "static inline": zie de README. Kort gezegd mag dit daardoor in
//   een header staan zonder dat de linker over dubbele functies klaagt.

// Zet een getal van 2 bytes (0 t/m 65535) in het bericht.
// Voorbeeld: waarde 1850 = 0x073A geeft data[pos] = 0x3A (58), data[pos+1] = 0x07 (7)
static inline void can_put_u16(uint8_t *data, uint8_t pos, uint16_t waarde) {
    data[pos]     = (uint8_t)(waarde & 0xFF);   // & 0xFF (255) houdt de laagste 8 bits over
    data[pos + 1] = (uint8_t)(waarde >> 8);     // >> 8 schuift de hoogste byte omlaag
}

// Haalt een getal van 2 bytes uit het bericht, het omgekeerde van can_put_u16.
// De hoogste byte wordt 8 plaatsen naar links geschoven en met | (OF) bij de
// laagste byte gevoegd. Uit 0x3A (58) en 0x07 (7) komt zo weer 0x073A = 1850.
static inline uint16_t can_get_u16(const uint8_t *data, uint8_t pos) {
    return (uint16_t)(data[pos] | (data[pos + 1] << 8));
}

// Zet een getal van 2 bytes MET min-teken (-32768 t/m 32767) in het bericht.
// Een negatief getal is in het geheugen gewoon een bitpatroon (two's
// complement). Door het als uint16_t te behandelen, gaan de bits ongewijzigd
// mee. Daarom kan dezelfde functie als bij u16 gebruikt worden.
// Voorbeeld: -1 wordt 0xFFFF (65.535), dus data[pos] = 0xFF (255) en data[pos+1] = 0xFF (255)
static inline void can_put_i16(uint8_t *data, uint8_t pos, int16_t waarde) {
    can_put_u16(data, pos, (uint16_t)waarde);
}

// Haalt een getal van 2 bytes met min-teken uit het bericht.
// Eerst als u16 lezen, daarna terugzetten naar int16_t. Zo wordt 0xFFFF (65.535) weer -1.
static inline int16_t can_get_i16(const uint8_t *data, uint8_t pos) {
    return (int16_t)can_get_u16(data, pos);
}

// Zet een getal van 4 bytes met min-teken in het bericht, bijv. een GPS-
// coordinaat. Werkt net als can_put_u16, maar dan met vier bytes.
// Het rekenen gebeurt met een uint32_t, want schuiven (>>) met een negatief
// getal geeft in C niet altijd hetzelfde resultaat. Zonder teken wel.
static inline void can_put_i32(uint8_t *data, uint8_t pos, int32_t waarde) {
    uint32_t u = (uint32_t)waarde;              // zelfde bits, zonder min-teken
    data[pos]     = (uint8_t)(u & 0xFF);        // bits 0 t/m 7, laagste byte eerst
    data[pos + 1] = (uint8_t)((u >> 8) & 0xFF); // bits 8 t/m 15
    data[pos + 2] = (uint8_t)((u >> 16) & 0xFF);// bits 16 t/m 23
    data[pos + 3] = (uint8_t)(u >> 24);         // bits 24 t/m 31, hoogste als laatste
}

// Haalt een getal van 4 bytes met min-teken uit het bericht.
// Elke byte wordt eerst naar uint32_t omgezet en dan naar zijn plek geschoven.
// Zonder die omzetting zou data[pos + 3] << 24 als int gerekend worden en
// kan het bovenste bit fout gaan.
static inline int32_t can_get_i32(const uint8_t *data, uint8_t pos) {
    uint32_t u = (uint32_t)data[pos]            // bits 0 t/m 7
               | ((uint32_t)data[pos + 1] << 8) // bits 8 t/m 15
               | ((uint32_t)data[pos + 2] << 16)// bits 16 t/m 23
               | ((uint32_t)data[pos + 3] << 24);// bits 24 t/m 31
    return (int32_t)u;                          // terug naar een getal met min-teken
}


// =============================================================================
//   6. CONTROLEREN OF EEN NODE NOG LEEFT
// =============================================================================

//   Twee manieren om een andere node te bewaken:
//     can_timeout    komt het bericht nog wel binnen?
//     can_alive_ok   komt er binnen, maar staat de zender niet stil?
//   Gebruik ze allebei. Een vastgelopen node kan nog steeds hetzelfde
//   bericht blijven sturen, dan merk je dat alleen aan de alive counter.

// Geeft true als een bericht te lang wegblijft (langer dan 3 x de cyclustijd).
//   nu_ms       de tijd van nu, bijvoorbeeld get_time_ms()
//   laatst_ms   het moment waarop het bericht het laatst binnenkwam
//   cyclus_ms   hoe vaak het bericht hoort te komen (CAN_CYCLUS_..._MS)
// Voorbeeld: cyclus 500 ms, dan timeout na 1500 ms zonder bericht.
// (nu_ms - laatst_ms) gaat ook goed als de milliseconde-teller na ongeveer
// 49 dagen weer bij 0 begint, omdat het aftrekken met uint32_t rondloopt.
// Ligt laatst_ms later dan nu_ms (bericht binnengekomen nadat nu_ms is
// opgehaald), dan is het verschil negatief en is er geen timeout.
static inline bool can_timeout(uint32_t nu_ms, uint32_t laatst_ms, uint32_t cyclus_ms) {
    int32_t verschil_ms = (int32_t)(nu_ms - laatst_ms);
    return verschil_ms >= (int32_t)(CAN_TIMEOUT_FACTOR * cyclus_ms);
}

// Geeft true als de alive counter veranderd is sinds het vorige bericht.
// Blijft hij gelijk, dan is de zender vastgelopen.
//   nieuw   de alive counter uit het bericht dat net binnenkwam (laatste byte)
//   vorig   de alive counter uit het bericht daarvoor (zelf bewaren)
// Na 255 telt de counter verder bij 0. Dat is ook een verandering, dus prima.
static inline bool can_alive_ok(uint8_t nieuw, uint8_t vorig) {
    return nieuw != vorig;
}

#endif  // CAN_MATRIX_H

# PCB-PROJECTS

## sterownik_co – sterownik CO z krzywa grzewcza (ESP32)

Sterownik siłownika Danfoss 0-10 V (24 V AC/DC) z krzywą grzewczą, oparty na ESP32-DevKitC V4 (38 pin).
Projekt KiCad 8.0, płytka 2-warstwowa 100 x 105 mm, elementy po jednej stronie (TOP).

- Wyjście 0-10 V (DAC IO25 -> LM358, wzmocnienie 3,1) na siłownik (zacisk SN / SP / Y)
- Czujniki NTC 10k B3950: temperatura zewnętrzna (IO34) i zasilania CO (IO35), pomiar 3V3 (IO39)
- 7 wyjść pomp przez ULN2003A na przekaźniki interfejsowe 24 V DC (zacisk J8: +24V, P1..P7; IO23, IO22, IO21, IO19, IO18, IO17, IO16)
- Zasilanie 24 V AC/DC wspólne z siłownikiem (prostowanie jednopołówkowe, GND = SN), LM2576HV-5 + LM317 (+15 V)
- Firmware Arduino: krzywa grzewcza + regulator PI, WWW / JSON, sterowanie pompami (`sterownik_co/firmware/sterownik_co/sterownik_co.ino`)

### Wizualizacja płytki

Render 3D z KiCad 8 (widok izometryczny):

![Płytka 3D – widok izometryczny](sterownik_co/img/pcb_3d_iso.png)

Render 3D z góry (strona elementów, TOP):

![Płytka 3D – widok z góry](sterownik_co/img/pcb_3d_top.png)

Ścieżki (czerwone – TOP, wylewka GND – BOTTOM):

![Ścieżki PCB](sterownik_co/img/pcb_sciezki.png)

**Rozmieszczenie złączy (od góry, lewa→prawa):** J7 24 V DC (zasilanie cewek), J8 +24V / P1…P7 (przekaźniki pomp).
**Dół płytki:** J5 NTC zewn., J6 NTC CO, J2 siłownik SN / SP / Y, J1 zasilanie 24 V AC/DC.

## Sposób działania

### Zasilanie
- Sterownik zasilany jest z **tego samego transformatora 24 V AC** (lub zasilacza 24 V DC) co siłownik Danfoss (zacisk **J1**).
- Napięcie jest prostowane **jednopołówkowo** (D1). Dzięki temu masa sterownika (GND) jest tym samym punktem co zacisk **SN** siłownika. Przy mostku Graetza sygnał Y „pływałby” względem SN.
- Za diodą: bezpiecznik PTC F1 (0,5 A), kondensator C1 470 µF i transil D2. Wynik to napięcie VRAW ok. 24–36 V DC.
- **LM2576HV-5** (U1) robi z VRAW 5 V dla płytki ESP32-DevKitC (przez diodę D4, która blokuje cofanie się napięcia z USB). Stabilizator 3,3 V jest na samym DevKitC.
- **LM317** (U2) daje +15,3 V dla wzmacniacza wyjściowego. Dzięki temu LM358 osiąga pełne 10 V na wyjściu.
- Cewki przekaźników pomp zasila **osobny zasilacz 24 V DC** (zacisk **J7**). Jego 0 V jest połączone z GND sterownika.

### Pomiar temperatur
- Dwa czujniki **NTC 10 kΩ B3950** pracują w dzielnikach napięcia zasilanych z 3,3 V:
  - zewnętrzny (J5): podciąganie 33 kΩ, najlepsza czułość w zakresie −30…+20 °C, wejście IO34,
  - zasilania CO (J6): podciąganie 4,7 kΩ, najlepsza czułość w zakresie 20…90 °C, wejście IO35.
- Każde wejście ma filtr 1 kΩ + 100 nF. Używane są wyłącznie kanały ADC1, więc pomiar działa przy włączonym WiFi.
- Dzielnik 10k/10k na IO39 mierzy rzeczywiste 3,3 V. Firmware liczy oporność NTC ratiometrycznie, $R_{NTC} = R_{pull} \cdot \frac{U}{U_{3V3} - U}$, a z niej temperaturę ze wzoru B.
- Temperatura zewnętrzna jest dodatkowo uśredniana (stała czasowa ok. 10 min).

### Krzywa grzewcza i regulacja
Temperatura zadana zasilania CO wynika z temperatury zewnętrznej:

$$T_{zad} = T_{pok} + P + N \cdot (T_{pok} - T_{zew})$$

gdzie $N$ to nachylenie krzywej (domyślnie 1,4), $P$ to przesunięcie równoległe, a $T_{pok}$ to zadana temperatura pokojowa (21 °C). Wynik jest ograniczony do zakresu $T_{min}$…$T_{max}$ (25…75 °C).

- **Regulator PI** porównuje $T_{zad}$ z temperaturą zasilania CO i wylicza otwarcie zaworu 0…100 %. Ma zabezpieczenie przed nasycaniem całki (anti-windup). Domyślnie $K_p$ = 4 %/K, $T_i$ = 180 s.
- **Lato:** gdy $T_{zew}$ przekroczy próg „lato” (domyślnie 17 °C), zawór się zamyka, a pompy w trybie automatycznym się wyłączają.
- **Awaria czujnika** (przerwa lub zwarcie): zawór ustawia się na stałe otwarcie 30 %, a dioda LED statusu szybko miga.

### Wyjście 0-10 V na siłownik
- DAC ESP32 (IO25, 8 bitów, 0–3,3 V) → filtr RC 10 kΩ/100 nF → **LM358** ze wzmocnieniem $1 + \frac{21k}{10k} = 3{,}1$ → rezystor 100 Ω → zacisk **Y**.
- Zakres wyjścia to 0–10,2 V, krok ok. 40 mV. Wyjście chroni transil D5.
- W firmware wybiera się tryb **0-10 V** lub **2-10 V**; ustaw go zgodnie z przełącznikiem DIP siłownika. Zalecany jest tryb 2-10 V.
- Zacisk **J2**: SN (0 V), SP (24 V~ przelotowo z J1), Y (sygnał), więc siłownik podłącza się jednym kablem.

### Pompy (7 wyjść)
- Piny IO23, IO22, IO21, IO19, IO18, IO17, IO16 sterują wejściami **ULN2003A**. Wyjścia ULN załączają do masy cewki przekaźników interfejsowych 24 V DC.
- Diody gaszące ULN są podłączone do +24 V przez pin COM. Przy starcie ESP32 wyjścia są wyłączone.
- Każde wyjście ma zieloną diodę LED stanu (świeci przy załączonej pompie).
- Zacisk **J8**, patrząc od lewej: **+24V, P1 … P7**. Przekaźniki dopiero w rozdzielnicy przełączają pompy 230 V, więc na płytce nie ma napięcia sieciowego.
- Tryby każdej pompy: 0 = wyłączona, 1 = załączona, 2 = automatyczna (pracuje, gdy działa krzywa grzewcza). Domyślnie P1 (pompa obiegu CO) ma tryb automatyczny.
- Pompa przełącza się automatycznie najwyżej raz na 60 s.

### Obsługa przez WiFi
- `http://<ip>/` zwraca stan w JSON: temperatury, temperaturę zadaną, otwarcie zaworu, napięcie Y, stan pomp.
- `http://<ip>/set?nachylenie=1.4&przesuniecie=0&pokoj=21&tmin=25&tmax=75&lato=17&kp=4&ti=180&tryb=2` zmienia parametry.
- `http://<ip>/pompa?nr=1..7&stan=0|1|2` steruje pompami.
- Ustawienia zapisują się w pamięci ESP32 (Preferences). Sieć WiFi ustawia się w `WIFI_SSID` / `WIFI_PASS` w kodzie.

### Diody LED
| LED | Znaczenie |
|---|---|
| D7 (zielona) | zasilanie 5 V |
| D6 (żółta) | wolne miganie = regulacja działa, szybkie = awaria czujnika, zgaszona = tryb lato |
| D8…D14 | załączenie pomp P1…P7 |

## Wykaz elementów

Elementy montowane na płytce (wygenerowane z KiCad, pełny plik: `sterownik_co/sterownik_co_BOM.csv`):

| Oznaczenia | Ilość | Wartość | Obudowa | Producent / nr katalogowy | Funkcja |
|---|---|---|---|---|---|
| C1 | 1 | 470uF/63V | THT Ø12,5 mm | — | kondensator wejściowy VRAW |
| C2, C5 | 2 | 100nF/100V | 0805 | — | odsprzęganie VRAW (LM2576, LM317) |
| C3 | 1 | 470uF/16V low ESR | THT Ø8 mm | — | kondensator wyjściowy 5 V |
| C4, C8, C9, C10, C11, C12 | 6 | 100nF | 0805 | — | odsprzęganie i filtry ADC/DAC |
| C6 | 1 | 10uF/25V | 1206 | — | wyjście LM317 (+15 V) |
| C13 | 1 | 100nF/50V | 0805 | — | odsprzęganie +24 V DC |
| C14 | 1 | 1uF/50V | 1206 | — | odsprzęganie +24 V DC |
| D1 | 1 | S1M | D_SMA | Vishay S1M-E3/61T | prostownik jednopołówkowy 24 V AC |
| D2 | 1 | SMAJ40CA | D_SMA | Littelfuse SMAJ40CA | TVS na VRAW |
| D3 | 1 | STPS2H100A | D_SMA | STMicroelectronics STPS2H100A | dioda Schottky przetwornicy |
| D4 | 1 | SS14 | D_SMA | onsemi SS14 | separacja 5 V -> DevKitC (USB) |
| D5 | 1 | SMAJ12CA | D_SMA | Littelfuse SMAJ12CA | TVS na wyjściu Y |
| D6 | 1 | zolta (STATUS) | 0805 | — | LED statusu (IO4) |
| D7 | 1 | zielona (PWR) | 0805 | — | LED zasilania |
| D8, D9, D10, D11, D12, D13, D14 | 7 | zielona | 0805 | — | LED stanu pomp P1..P7 |
| F1 | 1 | 0.5A/60V PTC | radialny 5,1 mm | Bourns MF-R050 | bezpiecznik polimerowy (PTC) |
| H1, H2, H3, H4 | 4 | M3 | otwór M3 | — | otwory montażowe |
| J1 | 1 | 24V AC/DC | MKDS 1,5/2-5,08 (2 pin) | Phoenix Contact 1715721 | zasilanie 24 V AC/DC |
| J2 | 1 | Silownik SN/SP/Y | MKDS 1,5/3-5,08 (3 pin) | Phoenix Contact 1715734 | siłownik SN / SP / Y |
| J3 | 1 | ESP32-DevKitC lewe (J2) | gniazdo 1x19 2,54 mm | — | gniazdo DevKitC (J2: 3V3..5V) |
| J4 | 1 | ESP32-DevKitC prawe (J3) | gniazdo 1x19 2,54 mm | — | gniazdo DevKitC (J3: GND..CLK) |
| J5 | 1 | NTC zewn. | MKDS 1,5/2-5,08 (2 pin) | Phoenix Contact 1715721 | czujnik NTC zewnętrzny |
| J6 | 1 | NTC CO | MKDS 1,5/2-5,08 (2 pin) | Phoenix Contact 1715721 | czujnik NTC zasilania CO |
| J7 | 1 | 24V DC (cewki) | MKDS 1,5/2-5,08 (2 pin) | Phoenix Contact 1715721 | zasilanie cewek 24 V DC |
| J8 | 1 | Przekazniki pomp 24V DC | MKDS 1,5/8-5,08 (8 pin) | — | wyjścia pomp +24V, P1..P7 |
| L1 | 1 | 220uH/1A | SRR1260 12x12 mm | Bourns SRR1260-221K | dławik przetwornicy |
| R1 | 1 | 240R 1% | 0805 | — | LM317 (ustawienie 15,3 V) |
| R2 | 1 | 2k7 1% | 0805 | — | LM317 (ustawienie 15,3 V) |
| R5, R17, R18, R19, R20, R21, R22, R23 | 8 | 10k | 0805 | — | filtr DAC (R5), LED pomp (R17..R23) |
| R6 | 1 | 21k 1% | 0805 | — | wzmocnienie x3,1 (Rf) |
| R7, R13, R14 | 3 | 10k 1% | 0805 | — | wzmocnienie (Rg), dzielnik pomiaru 3V3 |
| R8 | 1 | 100R 1206 | 1206 | — | rezystor szeregowy wyjścia Y |
| R9 | 1 | 33k 1% | 0805 | — | podciąganie NTC zewn. |
| R10, R12, R15 | 3 | 1k | 0805 | — | szeregowe ADC (R10, R12), LED statusu (R15) |
| R11 | 1 | 4k7 1% | 0805 | — | podciąganie NTC CO |
| R16 | 1 | 2k2 | 0805 | — | LED zasilania |
| U1 | 1 | LM2576HVS-5 | TO-263-5 | Texas Instruments LM2576HVS-5.0/NOPB | przetwornica 5 V (do 60 V wej.) |
| U2 | 1 | LM317 | SOT-223 | Texas Instruments LM317DCYR | stabilizator +15 V dla wzmacniacza |
| U3 | 1 | LM358 | SOIC-8 | Texas Instruments LM358DR | wzmacniacz wyjścia 0-10 V |
| U4 | 1 | ULN2003A | SOIC-16 | Texas Instruments ULN2003ADR | sterownik 7 przekaźników |

**Do kupienia osobno (poza płytką):**

| Element | Ilość | Uwagi |
|---|---|---|
| ESP32-DevKitC V4 (38 pin, ESP32-WROOM-32) | 1 | wkładany w gniazda J3/J4, rozstaw rzędów 25,4 mm – sprawdź swój moduł |
| Czujnik NTC 10 kΩ B3950 | 2 | zewnętrzny (hermetyczny) + przylgowy/zanurzeniowy na rurę zasilania CO |
| Siłownik Danfoss 0-10 V, 24 V AC/DC (np. AME 435) | 1 | wejście Y ok. 24 kΩ |
| Transformator 24 V AC (lub zasilacz 24 V DC) | 1 | zasila sterownik i siłownik |
| Zasilacz 24 V DC (SELV) | 1 | zasilanie cewek przekaźników pomp (J7) |
| Przekaźnik interfejsowy 24 V DC (np. Finder 38.51) | 7 | styk 230 V dla pomp, montaż na szynie DIN |
| Śruby / tulejki dystansowe M3 | 4 | otwory H1…H4 |

> Kondensatory, rezystory i diody LED nie mają jeszcze przypisanych konkretnych numerów katalogowych – dobierz je pod wybrany sklep lub usługę montażu (wartości, obudowy i napięcia jak w tabeli).

## Pliki

Pliki: schemat `sterownik_co/sterownik_co.kicad_sch` (PDF: `sterownik_co/sterownik_co_schemat.pdf`), PCB `sterownik_co/sterownik_co.kicad_pcb`, BOM `sterownik_co/sterownik_co_BOM.csv`.

> Projekt koncepcyjny: footprinty i pinouty części nie zostały w pełni zweryfikowane z kartami katalogowymi; firmware nie był kompilowany. Sprawdź przed zamówieniem płytek.

---

## es32g15 – odtworzenie płytki ES32G15 (ESP32-DevKitC, DIN, RS485, NTC, AI/AO, DI/DO)

Odtworzenie w KiCad 8 płytki **ES32G15** firmy eletechsup – bazy pod moduł ESP32-DevKitC (38 pin) do montażu na szynie DIN.
Źródło: schemat producenta (`Schematic_ES32G15.pdf`), instrukcja i zdjęcia z karty produktu:
<https://www.485io.com/esp32-board-c-64/es32g15-din-rail-wifi-rs485-remote-io-control-board-esp32devkitc-base-plate-ntc-ai-ao-di-do-multifunction-development-board-for-arduino-plc-p-1790.html>

- Płytka 2-warstwowa **121 x 72 mm** (wymiar z instrukcji), elementy po stronie TOP, 4 otwory M3, wylewki GND na obu warstwach
- Zasilanie **DC 12–28 V** (XL1509-5.0 → 5 V, 3,3 V z modułu DevKitC), dioda 1N4007 przed odwrotną polaryzacją
- **4x NTC 10k** (T1–T4: IO14, IO27, IO33, IO32), dzielnik 10k + filtr 1k/100 nF
- **2x wejście 0–5/10 V** (Vi1, Vi2 → IO36, IO39) i **2x wejście 0/4–20 mA** (Ii1, Ii2 → IO34, IO35, bocznik 91 Ω 0,1 %), bufory LM324
- **2x wyjście analogowe** z DAC (IO25, IO26): napięciowe 0–10 V (Vo1, Vo2) albo prądowe 0/4–20 mA (Io1, Io2) – wybór przełącznikiem DIP SW1
- **4x wejście NPN** (IN1–IN4) przez transoptory EL357N → IO19, IO18, IO5, IO17, diody LED IN1–IN4
- **4x przekaźnik 10 A** (SRD-5VDC) sterowany przez ULN2402A z IO12, IO13, IO21, IO23, diody LED CH1–CH4, zaciski NO/COM/NC
- **RS485** (BL3085 / MAX3485): A+, B− (IO1 = TX, IO3 = RX, IO22 = DE/RE), transile SMAJ
- **5 wolnych portów**: IO15, IO2, IO0, IO4, IO16

### Wizualizacja płytki

Render 3D z KiCad 8 (widok z góry, z opisami zacisków jak na oryginale):

![ES32G15 – render 3D](es32g15/img/pcb_3d_top.png)

Ścieżki (czerwone – TOP, niebieskie – BOTTOM, wylewka GND):

![ES32G15 – ścieżki](es32g15/img/pcb_sciezki.png)

Schemat (pełny PDF: [`es32g15/es32g15_schemat.pdf`](es32g15/es32g15_schemat.pdf)):

![ES32G15 – schemat](es32g15/img/schemat_podglad.png)

**Rozmieszczenie zacisków (raster 3,96 mm):**
- góra (lewa→prawa): VIN, GND, A+, B−, GND, Vo1, Vo2, GND, Io1, Io2, Vi1, GND, Vi2, GND, Ii1, GND, Ii2, GND, 3.3V, 5V
- dół (lewa→prawa): GND, IN1, IN2, IN3, IN4, IO15, IO2, IO0, IO4, IO16, T1+, T1−, T2+, T2−, T3+, T3−, T4+, T4−
- prawa krawędź: NO/COM/NC przekaźników 1–4

### Sposób działania (skrót)

- **Zasilanie:** VIN (12–28 V) → dioda N3 → +12V → przetwornica XL1509-5.0 (L1 68 µH, dioda SS34) → +5V dla modułu ESP32, przekaźników i ULN2402A. +12V zasila też wzmacniacze wyjściowe LM324 (U5, U6) – pełne 10 V / 20 mA na wyjściu; U3 (wejścia) pracuje z 3,3 V.
- **NTC:** termistor między +3V3 a węzłem NTC_k, rezystor 10k do GND; napięcie przez filtr 1k/100 nF trafia na ADC1. Temperaturę liczy się ze wzoru B.
- **Wejścia analogowe:** napięcie 0–10 V jest dzielone 43k/10k, prąd 0–20 mA zamieniany na napięcie na boczniku 91 Ω; wtórniki LM324 (U3) podają sygnał na IO34–IO39.
- **Wyjścia analogowe:** DAC ESP32 (0–3,3 V) przez SW1 trafia na wzmacniacz napięciowy (U6, wzmocnienie ok. 3,1 → 0–10 V) albo na źródło prądowe (U5, rezystor 165 Ω, dioda 1N5819) → 0–20 mA.
- **Wejścia cyfrowe:** zwarcie INx do GND zapala diodę transoptora; tranzystor ściąga IOx do GND (aktywny stan niski), LED INx sygnalizuje stan.
- **Przekaźniki:** IO12/13/21/23 → ULN2402A → cewki 5 V, LED CH1–CH4 równolegle z cewkami.
- **RS485:** BL3085 w trybie half-duplex, kierunek przełączany IO22, rezystory polaryzujące 4,7k (A+ do 3,3 V, B− do GND).

### Pliki produkcyjne

- Gerber + wiercenia: [`es32g15/production/es32g15-gerbers.zip`](es32g15/production/es32g15-gerbers.zip)
- Pozycje elementów (format JLCPCB): [`es32g15/production/positions.csv`](es32g15/production/positions.csv)
- BOM: [`es32g15/es32g15_BOM.csv`](es32g15/es32g15_BOM.csv)

DRC (KiCad 8): 0 niepołączonych, jedyne błędy to 15× „courtyards_overlap” – celowo stykające się bloki złączy 3,96 mm (jak w oryginale). Minimalne parametry (ścieżka 0,25 mm, odstęp 0,2 mm, via 0,3/0,6 mm) mieszczą się w limitach JLCPCB.

### Wykaz elementów

| Oznaczenia | Ilość | Wartość / typ | Obudowa (footprint) |
|---|---|---|---|
| C1, C2, C3, C4 | 4 | 10pF | `C_0603_1608Metric` |
| C5, C7 | 2 | 220uF | `CP_Elec_6.3x7.7` |
| C6, C8, C9, C10, C11, C12, C13, C14, C15, C16 | 10 | 100nF | `C_0603_1608Metric` |
| CH1, CH2, CH3, CH4, PWR1 | 5 | LED-0805_R | `LED_0805_2012Metric` |
| D1, D2 | 2 | SMAJ6.5CA | `D_SMA` |
| D3 | 1 | SMAJ12CA | `D_SMA` |
| D4, D5, D6 | 3 | 1N5819W | `D_SOD-123` |
| L1 | 1 | CD75/68uH | `L_7.3x7.3_H3.5` |
| LI1, LI2, LI3, LI4 | 4 | LED-0805_G | `LED_0805_2012Metric` |
| N3 | 1 | 1N4007 | `D_SMA` |
| OPT1, OPT2, OPT3, OPT4 | 4 | EL357N (OPT) | `SOP-4_4.4x2.6mm_P1.27mm` |
| P1, P3, P4, P6, P7, P12, P13, P14 | 8 | KF396-3.96-3P | `Molex_KK-396_A-41791-0003_1x03_P3.96mm_Vertical` |
| P2, P5, P8, P9, P10, P11, P15, P17, P18, P20, P21, P22, P23 | 13 | KF396-3.96-2P | `Molex_KK-396_A-41791-0002_1x02_P3.96mm_Vertical` |
| R1 | 1 | 470R | `R_0603_1608Metric` |
| R2, R3, R4 | 3 | 4.7K | `R_0603_1608Metric` |
| R5, R15 | 2 | 43K 1% | `R_0603_1608Metric` |
| R6, R16 | 2 | 10K 1% | `R_0603_1608Metric` |
| R7, R13, R27, R30, R32, R34 | 6 | 1K | `R_0603_1608Metric` |
| R8, R14 | 2 | 91R 0.1% | `R_0603_1608Metric` |
| R9, R10, R11, R12, R17, R18, R19, R20, R23, R25, R28, R29, R31, R33 | 14 | 10K | `R_0603_1608Metric` |
| R21, R22 | 2 | 165R 1% | `R_0603_1608Metric` |
| R24, R26 | 2 | 21K | `R_0603_1608Metric` |
| RA1 | 1 | 1K | `R_Array_Convex_4x0603` |
| RA2 | 1 | 2K | `R_Array_Convex_4x0603` |
| RA3 | 1 | 10K | `R_Array_Convex_4x0603` |
| RA4 | 1 | 470R | `R_Array_Convex_4x0603` |
| RELAY1, RELAY2, RELAY3, RELAY4 | 4 | SRD-5VDC-SL-C | `Relay_SPDT_SANYOU_SRD_Series_Form_C` |
| SD1 | 1 | SS34_SMB | `D_SMB` |
| SW1 | 1 | DS-04BP | `SW_DIP_SPSTx04_Slide_6.7x11.72mm_W8.61mm_P2.54mm_LowProfile` |
| U1 | 1 | ESP32-DevKitC-V4 | `ESP32-DevKitC-V4_Socket` |
| U2 | 1 | BL3085 (MAX3485) | `SOIC-8_3.9x4.9mm_P1.27mm` |
| U3, U5, U6 | 3 | LM324DR | `SOIC-14_3.9x8.7mm_P1.27mm` |
| U4 | 1 | ULN2402A | `SSOP-10_3.9x4.9mm_P1.00mm` |
| U7 | 1 | XL1509-5.0 | `SOIC-8_3.9x4.9mm_P1.27mm` |

### Uwagi

- Zamienniki: EL357N narysowany symbolem PC817 (obudowa SOP-4), BL3085 jako MAX3485, dławik CD75 jako footprint 7,3×7,3 mm, złącza KF396 jako Molex KK-396 (ten sam raster 3,96 mm – obrys sprawdzić z kupionymi złączami).
- Rozmieszczenie elementów wewnątrz płytki jest własne (inspirowane zdjęciem), nie jest kopią 1:1 oryginału.
- Styki przekaźników mogą pracować z napięciem sieciowym – zachowano odstęp ok. 2 mm od obwodów niskonapięciowych i brak wylewki GND w strefie styków; zgodności z normami bezpieczeństwa nie weryfikowano.
- Orientację pinów XL1509, ULN2402A, EL357N i przekaźnika należy potwierdzić z kartami katalogowymi przed zamówieniem.

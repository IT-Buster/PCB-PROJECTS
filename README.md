# PCB-PROJECTS

## sterownik_co – sterownik CO z krzywa grzewcza (ESP32)

Sterownik siłownika Danfoss 0-10 V (24 V AC/DC) z krzywą grzewczą, oparty na ESP32-DevKitC V4 (38 pin).
Projekt KiCad 8.0, płytka 2-warstwowa 100 x 105 mm, elementy po jednej stronie (TOP).

- Wyjście 0-10 V (DAC IO25 -> LM358, wzmocnienie 3,1) na siłownik (zacisk SN / SP / Y)
- Czujniki NTC 10k B3950: temperatura zewnętrzna (IO34) i zasilania CO (IO35), pomiar 3V3 (IO39)
- 7 wyjść pomp przez ULN2003A na przekaźniki interfejsowe 24 V DC (zacisk J8: +24V, P1..P7; IO23, IO22, IO21, IO19, IO18, IO17, IO16)
- Zasilanie 24 V AC/DC wspólne z siłownikiem (prostowanie jednopołówkowe, GND = SN), LM2576HV-5 + LM317 (+15 V)
- Firmware Arduino: krzywa grzewcza + regulator PI, WWW / JSON, sterowanie pompami (`sterownik_co/firmware/sterownik_co/sterownik_co.ino`)
irmware/sterownik_co/sterownik_co.ino)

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

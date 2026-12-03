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

Pliki: schemat `sterownik_co/sterownik_co.kicad_sch` (PDF: `sterownik_co/sterownik_co_schemat.pdf`), PCB `sterownik_co/sterownik_co.kicad_pcb`, BOM `sterownik_co/sterownik_co_BOM.csv`.

> Projekt koncepcyjny: footprinty i pinouty części nie zostały w pełni zweryfikowane z kartami katalogowymi; firmware nie był kompilowany. Sprawdź przed zamówieniem płytek.

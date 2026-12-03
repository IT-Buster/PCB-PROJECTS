# PCB-PROJECTS

## sterownik_co – sterownik CO z krzywa grzewcza (ESP32)

Sterownik siłownika Danfoss 0-10 V (24 V AC/DC) z krzywą grzewczą, oparty na ESP32-DevKitC V4 (38 pin).
Projekt KiCad 8.0, płytka 2-warstwowa 100 x 105 mm, elementy po jednej stronie (TOP).

- Wyjście 0-10 V (DAC IO25 -> LM358, wzmocnienie 3,1) na siłownik (zacisk SN / SP / Y)
- Czujniki NTC 10k B3950: temperatura zewnętrzna (IO34) i zasilania CO (IO35), pomiar 3V3 (IO39)
- 7 wyjść pomp przez ULN2003A na przekaźniki interfejsowe 24 V DC (zacisk J8: +24V, P1..P7; IO23, IO22, IO21, IO19, IO18, IO17, IO16)
- Zasilanie 24 V AC/DC wspólne z siłownikiem (prostowanie jednopołówkowe, GND = SN), LM2576HV-5 + LM317 (+15 V)
- Firmware Arduino: krzywa grzewcza + regulator PI, WWW / JSON, sterowanie pompami (irmware/sterownik_co/sterownik_co.ino)

Pliki: schemat sterownik_co.kicad_sch (PDF: sterownik_co_schemat.pdf), PCB sterownik_co.kicad_pcb, BOM sterownik_co_BOM.csv.

> Projekt koncepcyjny: footprinty i pinouty części nie zostały w pełni zweryfikowane z kartami katalogowymi; firmware nie był kompilowany. Sprawdź przed zamówieniem płytek.

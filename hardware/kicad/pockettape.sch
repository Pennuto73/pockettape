EESchema Schematic File Version 4
EELAYER 30 0
EELAYER END
$Descr A3 16535 11693
encoding utf-8
Sheet 1 1
Title "PocketTape"
Date "2026-11-22"
Rev "1"
Comp ""
Comment1 "Registratore digitale per pocket Sharp e TI-74"
Comment2 ""
Comment3 ""
Comment4 ""
$EndDescr
$Comp
L ESP32-C3_SuperMini U1
U 1 1 5F000001
P 3000 2600
F 0 "U1" H 3000 2050 50  0000 C CNN
F 1 "ESP32-C3 Super Mini" H 3000 3150 50  0000 C CNN
F 2 "" H 3000 2600 50  0001 C CNN
F 3 "" H 3000 2600 50  0001 C CNN
	1    3000 2600
	1    0    0    -1  
$EndComp
Wire Wire Line
	2350 2250 2050 2250
Text Label 2050 2250 2    50   ~ 0
SD_MISO
Wire Wire Line
	2350 2350 2050 2350
Text Label 2050 2350 2    50   ~ 0
MOSI
Wire Wire Line
	2350 2450 2050 2450
Text Label 2050 2450 2    50   ~ 0
SD_CS
NoConn ~ 2350 2550
Wire Wire Line
	2350 2650 2050 2650
Text Label 2050 2650 2    50   ~ 0
LCD_RST
Wire Wire Line
	2350 2750 2050 2750
Text Label 2050 2750 2    50   ~ 0
TAPE_OUT_DRV
Wire Wire Line
	2350 2850 2050 2850
Text Label 2050 2850 2    50   ~ 0
LCD_SCE
Wire Wire Line
	2350 2950 2050 2950
Text Label 2050 2950 2    50   ~ 0
LCD_DC
Wire Wire Line
	3650 2250 3950 2250
Text Label 3950 2250 0    50   ~ 0
+5V
Wire Wire Line
	3650 2350 3950 2350
Text Label 3950 2350 0    50   ~ 0
GND
Wire Wire Line
	3650 2450 3950 2450
Text Label 3950 2450 0    50   ~ 0
+3V3
Wire Wire Line
	3650 2550 3950 2550
Text Label 3950 2550 0    50   ~ 0
SCK
Wire Wire Line
	3650 2650 3950 2650
Text Label 3950 2650 0    50   ~ 0
TAPE_IN
Wire Wire Line
	3650 2750 3950 2750
Text Label 3950 2750 0    50   ~ 0
JOY_SW
Wire Wire Line
	3650 2850 3950 2850
Text Label 3950 2850 0    50   ~ 0
JOY_Y
Wire Wire Line
	3650 2950 3950 2950
Text Label 3950 2950 0    50   ~ 0
JOY_X
Text Notes 2200 1750 0    60   ~ 0
ESP32-C3 Super Mini - alimentato dall'USB, MAI dal pocket
Text Notes 2200 3400 0    50   ~ 0
IO8 = LED blu sul modulo (nessun collegamento esterno)
$Comp
L SD_Module J1
U 1 1 5F000002
P 6000 1700
F 0 "J1" H 6000 1250 50  0000 C CNN
F 1 "Lettore microSD SPI" H 6000 2150 50  0000 C CNN
F 2 "" H 6000 1700 50  0001 C CNN
F 3 "" H 6000 1700 50  0001 C CNN
	1    6000 1700
	1    0    0    -1  
$EndComp
Wire Wire Line
	5500 1450 5200 1450
Text Label 5200 1450 2    50   ~ 0
GND
Wire Wire Line
	5500 1550 5200 1550
Text Label 5200 1550 2    50   ~ 0
+5V
Wire Wire Line
	5500 1650 5200 1650
Text Label 5200 1650 2    50   ~ 0
SD_CS
Wire Wire Line
	5500 1750 5200 1750
Text Label 5200 1750 2    50   ~ 0
MOSI
Wire Wire Line
	5500 1850 5200 1850
Text Label 5200 1850 2    50   ~ 0
SCK
Wire Wire Line
	5500 1950 5200 1950
Text Label 5200 1950 2    50   ~ 0
SD_MISO
Text Notes 5300 1050 0    50   ~ 0
Lettore SD (in alternativa: +3.3 del modulo su +3V3, +5 scollegato)
$Comp
L Nokia5110_LCD J2
U 1 1 5F000003
P 6000 3300
F 0 "J2" H 6000 2750 50  0000 C CNN
F 1 "Nokia 5110 (PCD8544)" H 6000 3850 50  0000 C CNN
F 2 "" H 6000 3300 50  0001 C CNN
F 3 "" H 6000 3300 50  0001 C CNN
	1    6000 3300
	1    0    0    -1  
$EndComp
Wire Wire Line
	5450 2950 5150 2950
Text Label 5150 2950 2    50   ~ 0
+3V3
Wire Wire Line
	5450 3050 5150 3050
Text Label 5150 3050 2    50   ~ 0
GND
Wire Wire Line
	5450 3150 5150 3150
Text Label 5150 3150 2    50   ~ 0
LCD_SCE
Wire Wire Line
	5450 3250 5150 3250
Text Label 5150 3250 2    50   ~ 0
LCD_RST
Wire Wire Line
	5450 3350 5150 3350
Text Label 5150 3350 2    50   ~ 0
LCD_DC
Wire Wire Line
	5450 3450 5150 3450
Text Label 5150 3450 2    50   ~ 0
MOSI
Wire Wire Line
	5450 3550 5150 3550
Text Label 5150 3550 2    50   ~ 0
SCK
Wire Wire Line
	5450 3650 5150 3650
Text Label 5150 3650 2    50   ~ 0
LCD_LED
$Comp
L R R1
U 1 1 5F000004
P 7300 3800
F 0 "R1" H 7380 3800 50  0000 C CNN
F 1 "330" H 7220 3800 50  0000 C CNN
F 2 "" H 7300 3800 50  0001 C CNN
F 3 "" H 7300 3800 50  0001 C CNN
	1    7300 3800
	1    0    0    -1  
$EndComp
Wire Wire Line
	7300 3650 7300 3350
Text Label 7300 3350 1    50   ~ 0
LCD_LED
Wire Wire Line
	7300 3950 7300 4250
Text Label 7300 4250 3    50   ~ 0
+3V3
Text Notes 5300 2550 0    50   ~ 0
Display Nokia 5110: SCK e MOSI in comune con la SD
$Comp
L Joystick_KY-023 J3
U 1 1 5F000005
P 6000 5000
F 0 "J3" H 6000 4600 50  0000 C CNN
F 1 "Joystick PS2 (KY-023)" H 6000 5400 50  0000 C CNN
F 2 "" H 6000 5000 50  0001 C CNN
F 3 "" H 6000 5000 50  0001 C CNN
	1    6000 5000
	1    0    0    -1  
$EndComp
Wire Wire Line
	5450 4800 5150 4800
Text Label 5150 4800 2    50   ~ 0
GND
Wire Wire Line
	5450 4900 5150 4900
Text Label 5150 4900 2    50   ~ 0
+3V3
Wire Wire Line
	5450 5000 5150 5000
Text Label 5150 5000 2    50   ~ 0
JOY_X
Wire Wire Line
	5450 5100 5150 5100
Text Label 5150 5100 2    50   ~ 0
JOY_Y
Wire Wire Line
	5450 5200 5150 5200
Text Label 5150 5200 2    50   ~ 0
JOY_SW
Text Notes 5300 4450 0    50   ~ 0
Joystick: alimentazione a 3V3, NON 5V
Text Notes 1500 5500 0    70   ~ 0
SCHEDA DI INTERFACCIA NASTRO (comune a Sharp e TI-74)
$Comp
L R R2
U 1 1 5F000006
P 1900 6200
F 0 "R2" H 1980 6200 50  0000 C CNN
F 1 "33k" H 1820 6200 50  0000 C CNN
F 2 "" H 1900 6200 50  0001 C CNN
F 3 "" H 1900 6200 50  0001 C CNN
	1    1900 6200
	1    0    0    -1  
$EndComp
Wire Wire Line
	1900 6050 1900 5750
Text Label 1900 5750 1    50   ~ 0
+3V3
Wire Wire Line
	1900 6350 1900 6650
Text Label 1900 6650 3    50   ~ 0
TAPE_IN
$Comp
L D D1
U 1 1 5F000007
P 2800 6800
F 0 "D1" H 2800 6700 50  0000 C CNN
F 1 "1N4148 / BAT42" H 2800 6900 50  0000 C CNN
F 2 "" H 2800 6800 50  0001 C CNN
F 3 "" H 2800 6800 50  0001 C CNN
	1    2800 6800
	1    0    0    -1  
$EndComp
Wire Wire Line
	2650 6800 2350 6800
Text Label 2350 6800 2    50   ~ 0
TAPE_IN_LINE
Wire Wire Line
	2950 6800 3250 6800
Text Label 3250 6800 0    50   ~ 0
TAPE_IN
Text Notes 1500 7200 0    50   ~ 0
Ingresso: diodo con catodo verso il cavo; pull-up 33k (10k con Schottky)
$Comp
L R R3
U 1 1 5F000008
P 1900 8200
F 0 "R3" H 1980 8200 50  0000 C CNN
F 1 "2k2" H 1820 8200 50  0000 C CNN
F 2 "" H 1900 8200 50  0001 C CNN
F 3 "" H 1900 8200 50  0001 C CNN
	1    1900 8200
	1    0    0    -1  
$EndComp
Wire Wire Line
	1900 8050 1900 7750
Text Label 1900 7750 1    50   ~ 0
TAPE_OUT_DRV
Wire Wire Line
	1900 8350 1900 8650
Text Label 1900 8650 3    50   ~ 0
Q1_B
$Comp
L R R4
U 1 1 5F000009
P 2700 8900
F 0 "R4" H 2780 8900 50  0000 C CNN
F 1 "270k" H 2620 8900 50  0000 C CNN
F 2 "" H 2700 8900 50  0001 C CNN
F 3 "" H 2700 8900 50  0001 C CNN
	1    2700 8900
	1    0    0    -1  
$EndComp
Wire Wire Line
	2700 8750 2700 8450
Text Label 2700 8450 1    50   ~ 0
Q1_B
Wire Wire Line
	2700 9050 2700 9350
Text Label 2700 9350 3    50   ~ 0
GND
$Comp
L Q_NPN_CBE Q1
U 1 1 5F00000A
P 3700 8400
F 0 "Q1" H 3950 8350 50  0000 C CNN
F 1 "BC337" H 3950 8450 50  0000 C CNN
F 2 "" H 3700 8400 50  0001 C CNN
F 3 "" H 3700 8400 50  0001 C CNN
	1    3700 8400
	1    0    0    -1  
$EndComp
Wire Wire Line
	3800 8200 3800 7900
Text Label 3800 7900 1    50   ~ 0
TAPE_OUT_LINE
Wire Wire Line
	3500 8400 3200 8400
Text Label 3200 8400 2    50   ~ 0
Q1_B
Wire Wire Line
	3800 8600 3800 8900
Text Label 3800 8900 3    50   ~ 0
GND
$Comp
L R R5
U 1 1 5F00000B
P 4700 7900
F 0 "R5" H 4780 7900 50  0000 C CNN
F 1 "10k" H 4620 7900 50  0000 C CNN
F 2 "" H 4700 7900 50  0001 C CNN
F 3 "" H 4700 7900 50  0001 C CNN
	1    4700 7900
	1    0    0    -1  
$EndComp
Wire Wire Line
	4700 7750 4700 7450
Text Label 4700 7450 1    50   ~ 0
POCKET_VCC
Wire Wire Line
	4700 8050 4700 8350
Text Label 4700 8350 3    50   ~ 0
TAPE_OUT_LINE
Text Notes 1500 9700 0    50   ~ 0
Uscita: NPN open collector, pull-up 10k verso la Vcc del pocket (TAPE_OUT_INVERTED 1)
$Comp
L Tape_Connector_4p J4
U 1 1 5F00000C
P 6300 7700
F 0 "J4" H 6300 7350 50  0000 C CNN
F 1 "Connettore scheda nastro" H 6300 8050 50  0000 C CNN
F 2 "" H 6300 7700 50  0001 C CNN
F 3 "" H 6300 7700 50  0001 C CNN
	1    6300 7700
	1    0    0    -1  
$EndComp
Wire Wire Line
	5850 7550 5550 7550
Text Label 5550 7550 2    50   ~ 0
GND
Wire Wire Line
	5850 7650 5550 7650
Text Label 5550 7650 2    50   ~ 0
TAPE_IN_LINE
Wire Wire Line
	5850 7750 5550 7750
Text Label 5550 7750 2    50   ~ 0
TAPE_OUT_LINE
Wire Wire Line
	5850 7850 5550 7850
Text Label 5550 7850 2    50   ~ 0
POCKET_VCC
Text Notes 8000 5500 0    70   ~ 0
CAVI (uno alla volta sul connettore J4)
$Comp
L Sharp_11pin J5
U 1 1 5F00000D
P 9200 6700
F 0 "J5" H 9200 6000 50  0000 C CNN
F 1 "Sharp 11 pin (PC-1260/1261, PC-E500)" H 9200 7400 50  0000 C CNN
F 2 "" H 9200 6700 50  0001 C CNN
F 3 "" H 9200 6700 50  0001 C CNN
	1    9200 6700
	1    0    0    -1  
$EndComp
NoConn ~ 8650 6200
Wire Wire Line
	8650 6300 8350 6300
Text Label 8350 6300 2    50   ~ 0
POCKET_VCC
Wire Wire Line
	8650 6400 8350 6400
Text Label 8350 6400 2    50   ~ 0
GND
NoConn ~ 8650 6500
NoConn ~ 8650 6600
Wire Wire Line
	8650 6700 8350 6700
Text Label 8350 6700 2    50   ~ 0
TAPE_OUT_LINE
Wire Wire Line
	8650 6800 8350 6800
Text Label 8350 6800 2    50   ~ 0
TAPE_IN_LINE
NoConn ~ 8650 6900
NoConn ~ 8650 7000
NoConn ~ 8650 7100
NoConn ~ 8650 7200
Text Notes 8300 7650 0    50   ~ 0
Sharp: pin 2 Vcc, 3 GND, 6 XIN, 7 MT OUT
$Comp
L TI74_DockBus_10pin J6
U 1 1 5F00000E
P 12000 6650
F 0 "J6" H 12000 6000 50  0000 C CNN
F 1 "TI-74 DOCK-BUS" H 12000 7300 50  0000 C CNN
F 2 "" H 12000 6650 50  0001 C CNN
F 3 "" H 12000 6650 50  0001 C CNN
	1    12000 6650
	1    0    0    -1  
$EndComp
NoConn ~ 11450 6200
NoConn ~ 11450 6300
Wire Wire Line
	11450 6400 11150 6400
Text Label 11150 6400 2    50   ~ 0
TAPE_OUT_LINE
NoConn ~ 11450 6500
NoConn ~ 11450 6600
Wire Wire Line
	11450 6700 11150 6700
Text Label 11150 6700 2    50   ~ 0
TAPE_IN_LINE
NoConn ~ 11450 6800
NoConn ~ 11450 6900
NoConn ~ 11450 7000
Wire Wire Line
	11450 7100 11150 7100
Text Label 11150 7100 2    50   ~ 0
GND
Text Notes 10800 7600 0    50   ~ 0
TI-74: pin 3 D0, 6 D3, 10 GND; VCC del connettore J4 non collegato
$EndSCHEMATC

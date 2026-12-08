// EleCircuit - vstavane ukazkove obvody
#include "examples.h"

const Example kExamples[] = {
{ L"LED so spínačom a rezistorom", R"EC(EleCircuit 1
$ dt 1e-05
$ speed 0.55
BAT 0 6 0 0 0 0 1 "B1" v=9
W 0 0 4 0 0 0 2 ""
S 4 0 8 0 0 0 3 "S1" on=1
R 8 0 12 0 0 0 4 "R1" r=390
LED 12 0 12 6 0 0 5 "D1" color=0 vf=1.8
W 12 6 0 6 0 0 6 ""
GND 0 6 0 7 0 0 7 ""
TEXT -1 -5 0 0 0 0 8 "" text="Kliknite na spínač S1. Potom skúste zmeniť R1 na 10 Ω – LED zhorí!" size=0.8
)EC" },
{ L"RC článok – nabíjanie kondenzátora", R"EC(EleCircuit 1
$ dt 2e-05
$ speed 0.6
$ tdiv 0.01
SQ 0 6 0 0 0 0 1 "G1" wave=1 amp=2.5 freq=10 off=2.5
R 0 0 6 0 0 0 2 "R1" r=1000
C 6 0 6 6 0 0 3 "C1" c=1e-05
W 6 6 0 6 0 0 4 ""
GND 0 6 0 7 0 0 5 ""
TEXT -1 -5 0 0 0 0 6 "" text="Časová konštanta τ = R·C = 10 ms" size=0.8
$ scope 1 0
$ scope 3 0
)EC" },
{ L"Jednocestný usmerňovač s filtrom", R"EC(EleCircuit 1
$ dt 2e-05
$ speed 0.6
$ tdiv 0.01
AC 0 6 0 0 0 0 1 "G1" amp=10 freq=50
D 0 0 4 0 0 0 2 "D1"
W 4 0 8 0 0 0 3 ""
C 4 0 4 6 0 0 4 "C1" c=0.0001 pol=1
R 8 0 8 6 0 0 5 "Rz" r=1000
W 8 6 4 6 0 0 6 ""
W 4 6 0 6 0 0 7 ""
GND 0 6 0 7 0 0 8 ""
$ scope 1 0
$ scope 5 0
)EC" },
{ L"Graetzov mostík – dvojcestný usmerňovač", R"EC(EleCircuit 1
$ dt 2e-05
$ speed 0.6
$ tdiv 0.01
AC 0 6 0 2 0 0 1 "G1" amp=12 freq=50
W 0 2 4 2 0 0 2 ""
W 4 2 4 4 0 0 3 ""
W 0 6 0 10 0 0 4 ""
W 0 10 12 10 0 0 5 ""
W 12 10 12 4 0 0 6 ""
D 4 4 8 0 0 0 7 "D1"
D 12 4 8 0 0 0 8 "D2"
D 8 8 4 4 0 0 9 "D3"
D 8 8 12 4 0 0 10 "D4"
W 8 0 16 0 0 0 11 ""
C 16 0 16 8 0 0 12 "C1" c=0.00047 pol=1
W 16 0 20 0 0 0 13 ""
R 20 0 20 8 0 0 14 "Rz" r=470
W 8 8 16 8 0 0 15 ""
W 16 8 20 8 0 0 16 ""
GND 16 8 16 9 0 0 17 ""
$ scope 1 0
$ scope 14 0
)EC" },
{ L"Tranzistor ako spínač (žiarovka)", R"EC(EleCircuit 1
$ dt 1e-05
$ speed 0.5
V 0 10 0 0 0 0 1 "U1" v=12
W 0 0 4 0 0 0 2 ""
W 4 0 12 0 0 0 3 ""
LAMP 12 0 12 4 0 0 4 "Z1" vr=12 pr=5
NPN 9 6 0 0 0 0 5 "T1" beta=100
W 4 0 4 2 0 0 6 ""
S 4 2 4 6 0 0 7 "S1" on=0
R 4 6 9 6 0 0 8 "Rb" r=1000
W 12 8 12 10 0 0 9 ""
W 12 10 0 10 0 0 10 ""
GND 0 10 0 11 0 0 11 ""
TEXT -1 -5 0 0 0 0 12 "" text="Malý prúd bázy spína veľký prúd kolektora. Kliknite na S1." size=0.8
)EC" },
{ L"Zosilňovač so spoločným emitorom", R"EC(EleCircuit 1
$ dt 2e-06
$ speed 0.55
$ tdiv 0.0005
VCC 11 0 11 -1 0 0 1 "" v=12
W 5 0 11 0 0 0 2 ""
R 11 0 11 4 0 0 3 "Rc" r=2200
R 5 0 5 6 0 0 4 "R1" r=47000
R 5 6 5 12 0 0 5 "R2" r=10000
W 5 6 8 6 0 0 6 ""
NPN 8 6 0 0 0 0 7 "T1" beta=150
R 11 8 11 12 0 0 8 "Re" r=470
W 5 12 11 12 0 0 9 ""
GND 5 12 5 13 0 0 10 ""
AC 1 12 1 6 0 0 11 "G1" amp=0.1 freq=1000
C 1 6 5 6 0 0 12 "C1" c=1e-06
W 1 12 5 12 0 0 13 ""
PROBE 11 4 14 4 0 0 14 "Výstup"
$ scope 11 0
$ scope 14 0
)EC" },
{ L"Invertujúci zosilňovač s OZ", R"EC(EleCircuit 1
$ dt 2e-06
$ speed 0.55
$ tdiv 0.0005
OA 8 5 0 0 0 0 1 "OZ1"
R 2 4 6 4 0 0 2 "R1" r=10000
W 6 4 8 4 0 0 3 ""
W 6 4 6 1 0 0 4 ""
R 6 1 13 1 0 0 5 "R2" r=100000
W 13 1 13 5 0 0 6 ""
GND 8 6 8 7 0 0 7 ""
AC 2 8 2 4 0 0 8 "G1" amp=1 freq=1000
GND 2 8 2 9 0 0 9 ""
PROBE 13 5 16 5 0 0 10 "Uvýst"
TEXT 1 -4 0 0 0 0 11 "" text="Zosilnenie A = −R2/R1 = −10" size=0.8
$ scope 8 0
$ scope 10 0
)EC" },
{ L"Astabilný multivibrátor 555 (blikač)", R"EC(EleCircuit 1
$ dt 2e-05
$ speed 0.75
$ tdiv 0.05
555 10 6 0 0 0 0 1 "IO1"
VCC 4 0 4 -1 0 0 2 "" v=9
W 4 0 6 0 0 0 3 ""
W 6 0 12 0 0 0 4 ""
W 12 0 15 0 0 0 5 ""
W 15 0 15 2 0 0 6 ""
W 12 0 12 2 0 0 7 ""
R 6 0 6 4 0 0 8 "RA" r=1000
W 6 4 10 4 0 0 9 ""
R 6 4 6 8 0 0 10 "RB" r=10000
W 6 8 10 8 0 0 11 ""
W 10 6 10 8 0 0 12 ""
C 6 8 6 12 0 0 13 "C1" c=1e-05 pol=1
W 6 12 13 12 0 0 14 ""
W 13 12 13 10 0 0 15 ""
GND 6 12 6 13 0 0 16 ""
R 17 5 21 5 0 0 17 "R1" r=470
LED 21 5 21 9 0 0 18 "D1"
W 21 9 21 12 0 0 19 ""
W 13 12 17 12 0 0 20 ""
W 17 12 21 12 0 0 21 ""
C 17 7 17 12 0 0 22 "C2" c=1e-08
TEXT 4 -5 0 0 0 0 23 "" text="f = 1,44 / ((RA + 2·RB)·C1) ≈ 6,9 Hz" size=0.8
$ scope 13 0
$ scope 1 0
)EC" },
{ L"Logika – polsčítačka", R"EC(EleCircuit 1
$ dt 1e-05
$ speed 0.4
LIN 4 2 1 2 0 0 1 "A"
LIN 4 4 1 4 0 0 2 "B"
XOR 8 3 0 0 0 0 3 ""
AND 8 9 0 0 0 0 4 ""
W 4 2 6 2 0 0 5 ""
W 6 2 8 2 0 0 6 ""
W 6 2 6 8 0 0 7 ""
W 6 8 8 8 0 0 8 ""
W 4 4 5 4 0 0 9 ""
W 5 4 8 4 0 0 10 ""
W 5 4 5 10 0 0 11 ""
W 5 10 8 10 0 0 12 ""
LOUT 13 3 16 3 0 0 13 "S"
LOUT 13 9 16 9 0 0 14 "C"
TEXT 0 -4 0 0 0 0 15 "" text="Polsčítačka: S = A ⊕ B, C = A · B  (kliknite na A a B)" size=0.8
)EC" },
{ L"D klopný obvod – delič frekvencie", R"EC(EleCircuit 1
$ dt 0.0001
$ speed 0.6
$ tdiv 0.5
CLK 5 6 2 6 0 0 1 "CLK" freq=2
W 5 6 8 6 0 0 2 ""
DFF 8 5 0 0 0 0 3 "KO1"
W 13 6 14 6 0 0 4 ""
W 14 6 14 9 0 0 5 ""
W 14 9 7 9 0 0 6 ""
W 7 9 7 4 0 0 7 ""
W 7 4 8 4 0 0 8 ""
LOUT 13 4 16 4 0 0 9 "Q"
TEXT 1 0 0 0 0 0 10 "" text="Q̅ → D: výstup má polovičnú frekvenciu" size=0.8
$ scope 1 0
$ scope 3 0
)EC" },
{ L"Sériový RLC obvod – rezonancia", R"EC(EleCircuit 1
$ dt 1e-06
$ speed 0.5
$ tdiv 0.0005
AC 0 6 0 0 0 0 1 "G1" amp=1 freq=1591.5
R 0 0 4 0 0 0 2 "R1" r=10
L 4 0 8 0 0 0 3 "L1" l=0.01
C 8 0 8 6 0 0 4 "C1" c=1e-06
W 8 6 0 6 0 0 5 ""
GND 0 6 0 7 0 0 6 ""
TEXT -1 -5 0 0 0 0 7 "" text="Rezonancia: f0 = 1/(2π√(LC)) ≈ 1,59 kHz. Skúste zmeniť frekvenciu G1." size=0.8
$ scope 1 0
$ scope 4 0
)EC" },
{ L"Transformátor 230 V / 23 V", R"EC(EleCircuit 1
$ dt 2e-05
$ speed 0.6
$ tdiv 0.005
AC 0 4 0 0 0 0 1 "G1" amp=325 freq=50
W 0 0 4 0 0 0 2 ""
W 0 4 4 4 0 0 3 ""
GND 0 4 0 5 0 0 4 ""
TR 4 2 0 0 0 0 5 "T1" l1=10 ratio=0.1 k=0.999
W 8 0 12 0 0 0 6 ""
W 8 4 12 4 0 0 7 ""
R 12 0 12 4 0 0 8 "Rz" r=100
W 12 0 16 0 0 0 9 ""
W 12 4 16 4 0 0 10 ""
VM 16 0 16 4 0 0 11 "V1" mode=1
GND 8 4 8 5 0 0 12 ""
$ scope 1 0
$ scope 8 0
)EC" },
{ L"Zenerov stabilizátor napätia", R"EC(EleCircuit 1
$ dt 1e-05
$ speed 0.5
V 0 6 0 0 0 0 1 "U1" v=12
R 0 0 6 0 0 0 2 "R1" r=470
ZD 6 6 6 0 0 0 3 "D1" vz=5.1
W 6 0 10 0 0 0 4 ""
R 10 0 10 6 0 0 5 "Rz" r=1000
W 10 6 6 6 0 0 6 ""
W 6 6 0 6 0 0 7 ""
GND 0 6 0 7 0 0 8 ""
W 10 0 14 0 0 0 9 ""
W 10 6 14 6 0 0 10 ""
VM 14 0 14 6 0 0 11 "V1"
TEXT -1 -5 0 0 0 0 12 "" text="Zmeňte napätie U1 (8 – 20 V) – výstup ostáva ≈ 5,1 V." size=0.8
)EC" },
{ L"Delič napätia s potenciometrom", R"EC(EleCircuit 1
$ dt 1e-05
$ speed 0.5
V 0 6 0 2 0 0 1 "U1" v=10
W 0 2 4 2 0 0 2 ""
POT 4 2 0 0 1 0 3 "P1" r=10000 pos=0.3
W 0 6 4 6 0 0 4 ""
W 6 4 9 4 0 0 5 ""
VM 9 4 9 8 0 0 6 "V1"
W 4 6 4 8 0 0 7 ""
W 4 8 9 8 0 0 8 ""
GND 0 6 0 7 0 0 9 ""
TEXT -1 -3 0 0 0 0 10 "" text="Posúvajte bežec kolieskom myši nad potenciometrom." size=0.8
)EC" },
};
const int kNumExamples = (int)(sizeof(kExamples) / sizeof(kExamples[0]));

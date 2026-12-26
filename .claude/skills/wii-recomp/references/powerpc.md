# PowerPC: Broadway (Wii) und Gekko (GameCube)

32 Bit, big-endian, verwandt mit dem PowerPC 750CL. Jeder Befehl ist 4 Byte lang. [A]
Herkunft der Angaben: [G] geprüft, [W] WiiBrew, [A] Allgemeinwissen.

## Register und Aufrufregeln (EABI, CodeWarrior) [A]

| Register | Rolle |
|---|---|
| r0 | Hilfsregister. Als Basis in `lwz`, `stw`, `addi`, `lis` bedeutet es die Zahl 0, nicht den Inhalt |
| r1 | Stapelzeiger. `0(r1)` zeigt auf den vorigen Rahmen, dadurch lassen sich Aufrufketten lesen |
| r2 / r13 | Basis für kleine Daten: `.sdata2/.sbss2` (r2) und `.sdata/.sbss` (r13). Beide ändern sich nie |
| r3 bis r10 | Argumente, Rückgabe in r3 (64 Bit: r3 = obere, r4 = untere Hälfte) |
| r11, r12 | Hilfsregister, oft Ziel virtueller Aufrufe und Basis von `_savegpr_N` |
| r14 bis r31 | muss die gerufene Funktion erhalten |
| f1 bis f8 | Gleitkomma-Argumente, Rückgabe in f1 |
| f14 bis f31 | muss die gerufene Funktion erhalten, bei Paired Singles **beide** Hälften (`psq_st` im Prolog) |
| cr0, cr1, cr5 bis cr7 | flüchtig. cr2 bis cr4 bleiben erhalten |
| LR, CTR | Rücksprungadresse, Zähler oder Sprungziel |

- Prolog: `stwu r1,-N(r1)`, `mflr r0`, `stw r0,N+4(r1)`. Der LR liegt im Rahmen des **Aufrufers** bei +4.
- C++: `this` in r3. Virtueller Aufruf: `lwz r12,0(r3)`, `lwz r12,X(r12)`, `mtctr r12`, `bctrl`. Bei CodeWarrior beginnen die Funktionszeiger der Tabelle bei +8.
- Funktionen mit variabler Argumentzahl: cr1.eq sagt, ob Gleitkomma-Argumente in f1 bis f8 liegen (`crset`/`crclr 4*cr1+eq` vor dem Aufruf).

## Muster beim Lesen

Mit [G] markierte Zeilen und Regeln wurden als Testprogramm auf qemu (750CL) ausgeführt, der Rest ist [A].

| Code | Bedeutung |
|---|---|
| `lis rX,HA` + `addi/lwz rX,LO` | 32-Bit-Adresse. LO ist vorzeichenbehaftet, HA deshalb um 1 höher, wenn LO ≥ 0x8000 [G] |
| `lis` + `ori` | 32-Bit-Zahl, hier ohne Korrektur |
| `cntlzw r0,rX` + `srwi r0,r0,5` | `rX == 0` [G] |
| `srawi rX,rX,n` + `addze` | vorzeichenbehaftete Division durch 2^n, rundet zur Null [G] |
| `mulhw` mit großer Konstante | Division durch eine Konstante |
| `rlwinm rA,rS,SH,MB,ME` | nach links drehen, Bits MB bis ME behalten. Bit 0 ist das **höchste** [G] |
| `rlwimi` | Bitfeld in ein vorhandenes Register einsetzen |
| `cmplwi rX,N`, `bgt`, `lwzx`, `mtctr`, `bctr` | Sprungtabelle, N+1 Einträge |
| `fctiwz f0,f1`, `stfd`, `lwz` vom unteren Wort | `(int)float` [G] |
| Doubles `0x43300000_80000000` abziehen | `(float)int` [G]. Ohne `8`: vorzeichenlos |
| `mftbu, mftb, mftbu, cmpw, bne` | 64-Bit-Zeit lesen |
| Befehl mit Punkt (`add.`) | setzt cr0 mit |

Bits werden vom höchsten zum niedrigsten gezählt. `Bit 31` ist das niederwertigste.

## Paired Singles

Jedes Gleitkommaregister hält entweder ein Double oder zwei Singles (ps0, ps1). Dafür muss HID2[PSE] gesetzt sein. [A]

- `lfs` lädt den Wert in **beide** Hälften. `lfd` und Double-Befehle lassen ps1 unbestimmt. [A]
- Single-Befehle wie `fadds` schreiben ps0 und ps1. [A]
- `ps_mr` auf einem einfachen Wert muss diesen erst in ein Paar wandeln. [G]
- ps0 kann mehr als Single-Genauigkeit tragen, wenn vorher ein Double-Befehl lief. Eine Vektor-Normierung lag um 1 Einheit daneben, weil zu früh auf Single gerundet wurde. [G]
- `ps_sum0`, `ps_muls0`, `ps_madds1` und Verwandte mischen Hälften. Reihenfolge der Operanden im Handbuch nachsehen. [A]

### Quantisierung (GQR0 bis GQR7, SPR 912 bis 919) [G]

`psq_l`/`psq_st` wandeln beim Laden und Speichern:

| Bits (vom niedrigsten gezählt) | Feld |
|---|---|
| 0 bis 2 | Speichertyp |
| 8 bis 13 | Speicherskala, 6 Bit mit Vorzeichen |
| 16 bis 18 | Ladetyp |
| 24 bis 29 | Ladeskala, 6 Bit mit Vorzeichen |

Typen: 0 = Float, 4 = u8, 5 = u16, 6 = s8, 7 = s16. Laden teilt durch 2^Skala, Speichern multipliziert mit 2^Skala und sättigt.
W=1 lädt nur einen Wert, ps1 wird 1.0. [A] SDK-Threads starten mit GQR2 bis 5 = u8, u16, s8, s16 ohne Skala. [G]
GQR gehört zum Thread-Zustand und muss beim Threadwechsel mit. [A]

## Rechnen: wo PC und Broadway auseinandergehen

- `fmadds` und Verwandte runden **einmal** am Ende. Echtes FMA nutzen, keine Multiplikation plus Addition. Compiler: `-ffp-contract=off -fno-fast-math`, damit er nichts eigenmächtig zusammenzieht. [G]
- Der Faktor frC wird bei Single-Multiplikationen auf 25 Bit gerundet. qemu bildet das nicht nach, Dolphin schon. [G]
- `fres`, `frsqrte`, `ps_res`, `ps_rsqrte` sind Tabellen-Schätzwerte. Bitgenau nachbilden, nicht `1/x` rechnen: Spiele verfeinern sie mit Newton-Schritten. `fres` liest das volle Double. [G]
- FPSCR[NI]=1: winzige (subnormale) Zahlen werden 0. Auf x86 mit FTZ/DAZ nachbilden und mit `-fdenormal-fp-math=dynamic` bauen, sonst ersetzt Clang Bitvergleiche durch Gleitkommavergleiche und `fres` liefert NaN. [G]
- `fctiw`/`fctiwz` sättigen. NaN wird 0x80000000. Das obere Wort des Ergebnisses ist nicht festgelegt. [G]
- `fsel`: `frA >= 0 ? frC : frB`, auch -0.0 zählt als ≥ 0, NaN wählt frB. [G]
- `divw` durch 0 löst nichts aus, das Ergebnis ist nicht festgelegt. In C++ ist es undefiniertes Verhalten oder ein Absturz, also abfangen. [A]
- `slw`/`srw` nehmen 6 Bit: ab 32 kommt 0 heraus. x86 nimmt nur 5 Bit. `sraw` füllt dann mit dem Vorzeichen. [G]
- `srawi`/`sraw` setzen CA nur, wenn der Wert negativ ist **und** Einsen hinausgeschoben wurden. [G]
- `subf rD,rA,rB` rechnet rB − rA. CA bei Subtraktion heißt „kein Borgen“. [G]

**Referenzen haben selbst Fehler.** Dolphins Interpreter verliert bei `addme`/`subfme` den Übertrag von b+CA, bei `psq_st` mit NaN in Ganzzahlformate schreibt er 0 statt zu sättigen. Deshalb gegen zwei Referenzen prüfen und jede Abweichung einzeln entscheiden. [G]

## Fallen für Übersetzer nach C/C++

- **f1 an der Funktionsgrenze eindeutig halten.** Gibt eine Funktion f1 je nach Weg als Paar oder als Einzelwert zurück, kann ein Aufrufer über Zeiger das nicht wissen. Folge bei uns: Hüfthöhe 0,01 statt 1,04, die Figur versank im Boden. Lösung: vor jeder Rückkehr wandeln. [G]
- **Leseschleifen ohne Nebenwirkung darf der C++-Compiler entfernen.** Speicher, den ein Interrupt oder Wecker ändert, muss echt gewartet werden. [G]
- **Der CPU-Zustand darf nicht hinter dem Rücken des Compilers geändert werden**, etwa über Helfer trotz `restrict`. [G]
- **Sprungtabellen**: Obergrenze am `cmplwi` ablesen, nicht raten. Ein Zustand kann absichtlich den Eintrag vor der Tabelle treffen. [G]
- **Daten im Codebereich**: `.init` enthält Tabellen und Text, die nicht als Funktion übersetzt werden dürfen. [G]
- **Endaufrufe** (`b andere_funktion` am Ende) sind Aufrufe, keine Sprünge in der Funktion. [A]
- **C++-Ausnahmen** im Spiel: Abwickeln läuft über Tabellen und springt mitten in Funktionen. Manche Spiele beenden so ihre Aufgaben. Ziele gezielt behandeln, alle anderen laut abbrechen lassen. [G]
- **Speicherzugriffe** sind big-endian und dürfen bei `lwz`/`stw` ungerade liegen. `memcpy` plus Byte-Tausch, keine Zeiger-Umwandlung. [A]
- `sc`, `rfi`, `mtmsr`, `mtspr` gehören ins Betriebssystem. Die ganze SDK-Funktion ersetzen, nicht den Befehl nachspielen. [A]
- Cache-Befehle (`dcbf`, `dcbi`, `icbi`, `sync`) sind meist wirkungslos auf dem PC. **Ausnahme `dcbz`**: setzt 32 Byte auf 0. [G]
- `icbi` nach Schreiben in Code zeigt selbstverändernden Code oder nachgeladene Module an. [A]

## Wichtige Sonderregister

| SPR | Name | |
|---|---|---|
| 1, 8, 9 | XER, LR, CTR | |
| 22 | DEC | zählt mit der Zeitbasis herunter |
| 26, 27 | SRR0, SRR1 | Rückkehr aus Ausnahmen |
| 268, 269 | TBL, TBU lesen | |
| 912 bis 919 | GQR0 bis GQR7 | |
| 920 | HID2 | Paired Singles, Locked Cache, Schreibpuffer |
| 921 | WPAR | Adresse des Schreibpuffers, meist 0x0C008000 |
| 922, 923 | DMAU, DMAL | DMA zum Locked Cache |
| 1008, 1009, 1011 | HID0, HID1, HID4 | |
| 1017 | L2CR | |

Die Nummern 22, 268, 269, 912 bis 920, 1008, 1009 und 1011 stehen so im geprüften Übersetzer, der Rest ist [A].

# EleCircuit

Interaktívny simulátor elektrických obvodov pre Windows (C++20, Win32 + Direct2D).
Nakreslite obvod, spustite simuláciu a hneď vidíte napätia, prúdy a priebehy.

![EleCircuit](docs/screenshot.png)

## Stiahnutie

- **[EleCircuit.exe – najnovšia verzia](../../releases/latest)** (Windows 10/11, 64-bit, jeden súbor bez inštalácie)
- Webová stránka: **https://elecircuit.pages.dev**

Program nie je digitálne podpísaný – pri prvom spustení môže Windows SmartScreen zobraziť upozornenie:
kliknite na *Ďalšie informácie → Spustiť aj tak*.

## Zostavenie

Treba Visual Studio 2019/2022 (alebo Build Tools) s komponentom „Desktop development with C++“.

```
build.bat
```

Výsledok: `build\EleCircuit.exe` a jeho prenosná kópia `dist\EleCircuit.exe`: jeden súbor bez ďalších závislostí (runtime C++ aj manifest sú vložené v exe), stačí ho skopírovať na iný počítač s Windows 10/11 a spustiť.

Ikona aplikácie je `res\app.ico`. Nanovo ju vytvorí `res\make_icon.ps1`.

## Režimy, jazyk a vzhľad

- **Basic** – meranie elektrických obvodov: zdroje, rezistory, kondenzátory, cievky, transformátor, žiarovka,
  spínače, poistka, dióda, LED, voltmeter, ampérmeter.
- **Extended** – všetky súčiastky vrátane tranzistorov, OZ, časovača 555 a číslicovej logiky.
- Prepínač Basic / Extended je nad zoznamom súčiastok, ďalej v menu Zobraziť a v okne **Nastavenia** (ozubené koliesko vpravo v lište alebo `Ctrl+,`).
- Jazyk: slovenčina / angličtina (pri prvom spustení podľa jazyka Windows).
- Téma: podľa systému Windows (svetlá / tmavá, mení sa automaticky), alebo napevno tmavá či svetlá.
  Farba zvýraznenia sa preberá z Windows.
- Meranie: **ideálne** (prístroje neovplyvňujú obvod) alebo **reálne** – použije sa vnútorný odpor voltmetra, ampérmetra a batérie,
  ktorý zadáte dvojklikom na súčiastku (predvolene 0 = ideálny; napr. voltmeter 10 MΩ, ampérmeter 1 Ω). Prepína sa v Nastaveniach alebo v menu Simulácia.
- **Jednotky** (Nastavenia → Jednotky): *Automaticky* ukazuje hodnoty s predponami (5 mA, 4.7 kΩ, 100 µs), *Vždy základné* len v základných jednotkách V, A, Ω, s… (0.005 A, 4700 Ω, 0.0001 s) – platí pre súčiastky, meracie prístroje, osciloskop aj Priebehy. Zadávať sa dá oboma spôsobmi (`4k7` aj `4700`).
- Pri spustení sa ukáže úvodná obrazovka s logom a priebehom načítania, potom sa otvorí hlavné okno.
- Súbory `.ecir` sa dajú otvárať dvojklikom: Nastavenia → **Otvárať .ecir dvojklikom** (zapisuje sa len do `HKCU\Software\Classes`, tlačidlom sa to dá aj zrušiť).
- Nastavenia sa ukladajú do registra `HKCU\Software\EleCircuit`.

## Ovládanie

| Akcia | Ako |
|---|---|
| Vložiť súčiastku | klik v palete vľavo, potom klik/ťah na plátne |
| Vodič | `W`, alebo ťah z vývodu súčiastky |
| Otočiť / zrkadliť | `R` / `F` |
| Zmazať | `Del` |
| Späť / znova | `Ctrl+Z` / `Ctrl+Y` |
| Kopírovať / vložiť / duplikovať | `Ctrl+C` / `Ctrl+V` / `Ctrl+D` |
| Spustiť / pozastaviť simuláciu | `Medzerník` alebo tlačidlo ▶ (po otvorení obvodu je simulácia zastavená) |
| Posun / zoom | stredné tlačidlo alebo pravé tlačidlo + ťah / koliesko |
| Prepínač, tlačidlo, logický vstup | klik počas simulácie |
| Potenciometer | koliesko myši nad ním |
| Upraviť hodnoty súčiastky | dvojklik na súčiastku, alebo pravé tlačidlo → Upraviť vlastnosti |
| Pridať do osciloskopu | pravé tlačidlo na súčiastke → Osciloskop |
| Údaje voltmetrov a ampérmetrov | okienko „Meracie prístroje“ vpravo hore na plátne (klik na hlavičku ho zbalí, vypína sa v Nastaveniach alebo v menu Zobraziť) |
| Priebehy | záložka **Priebehy** v hornej lište alebo `Ctrl+T`: obvod sa vypočíta od t = 0 a priebehy všetkých voltmetrov, ampérmetrov a priebehov z osciloskopu sa nakreslia do grafu s osami; tabuľka ukazuje hodnoty pri kurzore. Klik = kurzor, koliesko = zoom času, Ctrl+koliesko = zoom zvislej osi, pravé ťahanie = posun, pravý klik = menu (prepočítať, celý rozsah, CSV). Dĺžka grafu sa nastavuje v Nastaveniach („Čas priebehov“). `F5` = prepočítať, `Esc` = späť na schému |
| Farba vodiča (napr. vyznačenie slučky) | vyberte vodiče → pravé tlačidlo → Farba vodiča, alebo dvojklik na vodič |
| Farby vodičov celkovo | Nastavenia alebo Zobraziť → Farby vodičov: podľa napätia / podľa uzlov / jednotná |
| Nastavenia | ozubené koliesko vpravo v hornej lište alebo `Ctrl+,` |

## Súčiastky

Pasívne (R, potenciometer, C, L, transformátor, žiarovka, poistka), zdroje (jednosmerný zdroj – krúžok so znakom =, batéria, AC, obdĺžnikový, prúdový),
spínače (vypínač, tlačidlo, prepínač), polovodiče (dióda, LED, Zenerova dióda, NPN, PNP, N-MOSFET, P-MOSFET),
integrované obvody (operačný zosilňovač, časovač 555), logika (vstup, výstup, hodiny, AND, OR, NOT, NAND, NOR, XOR,
D a JK preklápací obvod), meracie prístroje (voltmeter, ampérmeter, sonda) a popisky.

Simulácia: modifikovaná uzlová analýza, lichobežníková integrácia, Newton–Raphson pre nelineárne prvky.

Súbory obvodov: `.ecir` (textový formát UTF-8). Export obrázka do PNG.

## Automatický test

```
build\EleCircuit.exe --test C:\cesta\k\priecinku
```

Prejde scenár ovládania myšou (vkladanie, vodiče zo svoriek, úpravy, undo/redo, presun, kopírovanie),
všetky interné testovacie obvody (obrázky `exNN.png` + namerané hodnoty v `log.txt`) a katalóg všetkých súčiastok
(IEC, ANSI, svetlá téma). Výsledok `UI test: 0 chyb` znamená, že všetko prešlo.

## Autor a licencia

Autor a vývojár: **Martin Marián Králik**

© 2026 Martin Marián Králik. Všetky práva vyhradené. Podrobnosti sú v súbore [LICENSE](LICENSE).

- **Môžete:** program používať (aj vo výučbe), kopírovať a šíriť ho – aj zdrojový kód – ale **iba v nezmenenej podobe**,
  s uvedením autora a so súborom LICENSE.
- **Nemôžete bez písomného súhlasu autora:** program alebo kód upravovať, šíriť upravené verzie
  ani používať časti kódu, grafiky či ikon v iných projektoch.
- **Chcete niečo zmeniť alebo vylepšiť?** Najprv to konzultujte s autorom – založte
  [Issue](../../issues) alebo použite kontakt na stránke https://elecircuit.pages.dev.

// EleCircuit - preklady ulozenych textov (nazvy suciastok, parametre, priklady)
// Texty, ktore sa skladaju pri vykresleni, sa prekladaju priamo cez L2(sk, en).
#include "core.h"
#include <unordered_map>

int g_lang = 0;

static const wchar_t* const kDict[][2] = {
    // ---- kategorie palety
    { L"Základné", L"Basics" },
    { L"Zdroje", L"Sources" },
    { L"Pasívne súčiastky", L"Passive components" },
    { L"Spínače a ochrany", L"Switches & protection" },
    { L"Polovodiče", L"Semiconductors" },
    { L"Integrované obvody", L"Integrated circuits" },
    { L"Číslicová logika", L"Digital logic" },
    { L"Meranie a popis", L"Measurement & labels" },
    // ---- nazvy suciastok
    { L"Vodič", L"Wire" },
    { L"Uzemnenie", L"Ground" },
    { L"Napájací bod", L"Supply rail" },
    { L"Rezistor", L"Resistor" },
    { L"Potenciometer", L"Potentiometer" },
    { L"Kondenzátor", L"Capacitor" },
    { L"Cievka", L"Inductor" },
    { L"Transformátor", L"Transformer" },
    { L"Žiarovka", L"Lamp" },
    { L"Jednosmerný zdroj", L"DC source" },
    { L"Striedavý zdroj", L"AC source" },
    { L"Generátor obdĺžnika", L"Square wave generator" },
    { L"Prúdový zdroj", L"Current source" },
    { L"Spínač", L"Switch" },
    { L"Tlačidlo", L"Push button" },
    { L"Prepínač", L"Changeover switch" },
    { L"Poistka", L"Fuse" },
    { L"Dióda", L"Diode" },
    { L"LED dióda", L"LED" },
    { L"Zenerova dióda", L"Zener diode" },
    { L"Tranzistor NPN", L"NPN transistor" },
    { L"Tranzistor PNP", L"PNP transistor" },
    { L"Operačný zosilňovač", L"Operational amplifier" },
    { L"Časovač 555", L"555 timer" },
    { L"Logický vstup", L"Logic input" },
    { L"Logický výstup", L"Logic output" },
    { L"Hodiny", L"Clock" },
    { L"Hradlo AND", L"AND gate" },
    { L"Hradlo OR", L"OR gate" },
    { L"Invertor NOT", L"NOT gate (inverter)" },
    { L"Hradlo NAND", L"NAND gate" },
    { L"Hradlo NOR", L"NOR gate" },
    { L"Hradlo XOR", L"XOR gate" },
    { L"Klopný obvod D", L"D flip-flop" },
    { L"Klopný obvod JK", L"JK flip-flop" },
    { L"Ampérmeter", L"Ammeter" },
    { L"Sonda napätia", L"Voltage probe" },
    { L"Text / popis", L"Text / label" },
    // ---- kratke popisy suciastok
    { L"Spojenie s nulovým odporom. Ťahaním nakreslite vodič.", L"Zero-resistance connection. Drag to draw a wire." },
    { L"Referenčný uzol 0 V.", L"Reference node 0 V." },
    { L"Zdroj napätia voči zemi (napr. +5 V).", L"Voltage source referenced to ground (e.g. +5 V)." },
    { L"Lineárny odpor, U = R·I.", L"Linear resistance, U = R·I." },
    { L"Premenlivý odpor s bežcom. Koliesko myši mení polohu.", L"Variable resistor with a wiper. The mouse wheel moves it." },
    { L"Dve magneticky viazané cievky.", L"Two magnetically coupled coils." },
    { L"Svieti podľa príkonu.", L"Brightness follows the input power." },
    { L"Zdroj stáleho jednosmerného napätia (napr. laboratórny zdroj).", L"Constant DC voltage source (e.g. a lab power supply)." },
    { L"Batéria", L"Battery" },
    { L"Batéria / článok so stálym napätím.", L"Battery / cell with a constant voltage." },
    { L"Generátor sínus/obdĺžnik/trojuholník/píla.", L"Sine / square / triangle / sawtooth generator." },
    { L"Pravouhlé impulzy 0 – 5 V.", L"Rectangular pulses 0 – 5 V." },
    { L"Zdroj stáleho prúdu.", L"Constant current source." },
    { L"Kliknutím zapnete / vypnete.", L"Click to switch on / off." },
    { L"Zopnuté len kým držíte myš.", L"Closed only while you hold the mouse button." },
    { L"Prepína spoločný kontakt medzi A a B.", L"Switches the common contact between A and B." },
    { L"Pri nadprúde sa pretaví. Kliknutím vymeníte.", L"Blows on overcurrent. Click to replace it." },
    { L"Shockleyho model PN prechodu.", L"Shockley model of a PN junction." },
    { L"Svieti podľa prúdu. Pri nadprúde zhorí.", L"Brightness follows the current. Burns out on overcurrent." },
    { L"Stabilizácia napätia v závernom smere.", L"Voltage regulation in the reverse direction." },
    { L"Bipolárny tranzistor (Ebers-Moll).", L"Bipolar junction transistor (Ebers-Moll)." },
    { L"Unipolárny tranzistor s kanálom N.", L"Field-effect transistor, N channel." },
    { L"Unipolárny tranzistor s kanálom P.", L"Field-effect transistor, P channel." },
    { L"Ideálny OZ so saturáciou výstupu.", L"Ideal op-amp with output saturation." },
    { L"Klasický časovač – astabilný/monostabilný.", L"Classic timer – astable / monostable." },
    { L"Kliknutím prepnete 0 / 1.", L"Click to toggle 0 / 1." },
    { L"Zobrazuje logickú úroveň.", L"Shows the logic level." },
    { L"Periodický hodinový signál.", L"Periodic clock signal." },
    { L"Logický súčin.", L"Logical AND." },
    { L"Logický súčet.", L"Logical OR." },
    { L"Negácia.", L"Negation." },
    { L"Negovaný logický súčin.", L"Negated AND." },
    { L"Negovaný logický súčet.", L"Negated OR." },
    { L"Exkluzívny súčet.", L"Exclusive OR." },
    { L"Preklápa sa nábežnou hranou hodín.", L"Changes state on the rising clock edge." },
    { L"J=K=1 → preklopenie.", L"J=K=1 → toggle." },
    { L"Meria napätie (DC / RMS / priemer).", L"Measures voltage (DC / RMS / average)." },
    { L"Meria prúd (DC / RMS / priemer).", L"Measures current (DC / RMS / average)." },
    { L"Zobrazí napätie bodu voči zemi.", L"Shows the voltage of a point to ground." },
    { L"Textová poznámka v schéme.", L"Text note in the schematic." },
    // ---- parametre suciastok
    { L"Napätie", L"Voltage" },
    { L"Odpor", L"Resistance" },
    { L"Celkový odpor", L"Total resistance" },
    { L"Poloha bežca", L"Wiper position" },
    { L"Kapacita", L"Capacitance" },
    { L"Typ", L"Type" },
    { L"Nepolarizovaný", L"Non-polarised" },
    { L"Elektrolytický", L"Electrolytic" },
    { L"Indukčnosť", L"Inductance" },
    { L"Indukčnosť primáru", L"Primary inductance" },
    { L"Prevod N2/N1", L"Turns ratio N2/N1" },
    { L"Činiteľ väzby k", L"Coupling factor k" },
    { L"Menovité napätie", L"Rated voltage" },
    { L"Menovitý výkon", L"Rated power" },
    { L"Priebeh", L"Waveform" },
    { L"Sínus", L"Sine" },
    { L"Obdĺžnik", L"Square" },
    { L"Trojuholník", L"Triangle" },
    { L"Píla", L"Sawtooth" },
    { L"Amplitúda", L"Amplitude" },
    { L"Frekvencia", L"Frequency" },
    { L"Jednosmerná zložka", L"DC offset" },
    { L"Fáza", L"Phase" },
    { L"Strieda", L"Duty cycle" },
    { L"Prúd", L"Current" },
    { L"Stav", L"State" },
    { L"Vypnutý", L"Off" },
    { L"Zapnutý", L"On" },
    { L"Typ kontaktu", L"Contact type" },
    { L"Spínací (NO)", L"Normally open (NO)" },
    { L"Rozpínací (NC)", L"Normally closed (NC)" },
    { L"Poloha", L"Position" },
    { L"A (hore)", L"A (up)" },
    { L"B (dole)", L"B (down)" },
    { L"Menovitý prúd", L"Rated current" },
    { L"Saturačný prúd Is", L"Saturation current Is" },
    { L"Emisný koeficient n", L"Emission coefficient n" },
    { L"Farba", L"Colour" },
    { L"Červená", L"Red" },
    { L"Zelená", L"Green" },
    { L"Žltá", L"Yellow" },
    { L"Modrá", L"Blue" },
    { L"Biela", L"White" },
    { L"Oranžová", L"Orange" },
    { L"Prahové napätie Uf", L"Forward voltage Uf" },
    { L"Môže zhorieť", L"Can burn out" },
    { L"Nie", L"No" },
    { L"Áno", L"Yes" },
    { L"Zenerovo napätie", L"Zener voltage" },
    { L"Prúdové zosilnenie β (h21E)", L"Current gain β (hFE)" },
    { L"Inverzné zosilnenie βR", L"Reverse current gain βR" },
    { L"Prahové napätie |Uth|", L"Threshold voltage |Uth|" },
    { L"Strmosť K", L"Transconductance K" },
    { L"Modulácia dĺžky kanála λ", L"Channel-length modulation λ" },
    { L"Zosilnenie naprázdno A", L"Open-loop gain A" },
    { L"Max. výstupné napätie", L"Max. output voltage" },
    { L"Min. výstupné napätie", L"Min. output voltage" },
    { L"Počet vstupov", L"Number of inputs" },
    { L"Napätie log. 1", L"Logic 1 voltage" },
    { L"Prahové napätie", L"Threshold voltage" },
    { L"Režim merania", L"Measurement mode" },
    { L"Farba vodiča", L"Wire colour" },
    { L"Automaticky", L"Automatic" },
    { L"Červená", L"Red" },
    { L"Oranžová", L"Orange" },
    { L"Žltá", L"Yellow" },
    { L"Zelená", L"Green" },
    { L"Modrá", L"Blue" },
    { L"Fialová", L"Purple" },
    { L"Ružová", L"Pink" },
    { L"Hnedá", L"Brown" },
    { L"Sivá", L"Grey" },
    { L"Vnútorný odpor (pri reálnom meraní, 0 = ideálny)", L"Internal resistance (real measurement, 0 = ideal)" },
    { L"DC – okamžitá hodnota", L"DC – instantaneous value" },
    { L"AC – efektívna hodnota (RMS)", L"AC – effective value (RMS)" },
    { L"Stredná hodnota", L"Average value" },
    { L"Veľkosť písma", L"Font size" },
    { L"Popis", L"Label" },
    // ---- nastavenia simulacie (panel vpravo)
    { L"Časový krok simulácie", L"Simulation time step" },
    { L"Rozsah farieb napätia (0 = automaticky)", L"Voltage colour range (0 = automatic)" },
    // ---- chyby simulacie
    { L"Singulárna matica – skontrolujte skratovaný zdroj napätia alebo paralelné zdroje.", L"Singular matrix – check for a short-circuited voltage source or parallel voltage sources." },
    { L"Simulácia zlyhala (nekonečná hodnota). Skúste menší časový krok.", L"Simulation failed (infinite value). Try a smaller time step." },
    // ---- priklady: nazvy
    { L"LED so spínačom a rezistorom", L"LED with a switch and a resistor" },
    { L"RC článok – nabíjanie kondenzátora", L"RC circuit – charging a capacitor" },
    { L"Jednocestný usmerňovač s filtrom", L"Half-wave rectifier with filter" },
    { L"Graetzov mostík – dvojcestný usmerňovač", L"Bridge rectifier – full-wave" },
    { L"Tranzistor ako spínač (žiarovka)", L"Transistor as a switch (lamp)" },
    { L"Zosilňovač so spoločným emitorom", L"Common-emitter amplifier" },
    { L"Invertujúci zosilňovač s OZ", L"Inverting op-amp amplifier" },
    { L"Astabilný multivibrátor 555 (blikač)", L"555 astable multivibrator (blinker)" },
    { L"Logika – polsčítačka", L"Logic – half adder" },
    { L"D klopný obvod – delič frekvencie", L"D flip-flop – frequency divider" },
    { L"Sériový RLC obvod – rezonancia", L"Series RLC circuit – resonance" },
    { L"Transformátor 230 V / 23 V", L"Transformer 230 V / 23 V" },
    { L"Zenerov stabilizátor napätia", L"Zener voltage regulator" },
    { L"Delič napätia s potenciometrom", L"Voltage divider with a potentiometer" },
    // ---- priklady: popisky v schemach
    { L"Kliknite na spínač S1. Potom skúste zmeniť R1 na 10 Ω – LED zhorí!", L"Click switch S1. Then try changing R1 to 10 Ω – the LED burns out!" },
    { L"Časová konštanta τ = R·C = 10 ms", L"Time constant τ = R·C = 10 ms" },
    { L"Malý prúd bázy spína veľký prúd kolektora. Kliknite na S1.", L"A small base current switches a large collector current. Click S1." },
    { L"Výstup", L"Output" },
    { L"Uvýst", L"Uout" },
    { L"Zosilnenie A = −R2/R1 = −10", L"Gain A = −R2/R1 = −10" },
    { L"f = 1,44 / ((RA + 2·RB)·C1) ≈ 6,9 Hz", L"f = 1.44 / ((RA + 2·RB)·C1) ≈ 6.9 Hz" },
    { L"Polsčítačka: S = A ⊕ B, C = A · B  (kliknite na A a B)", L"Half adder: S = A ⊕ B, C = A · B  (click A and B)" },
    { L"Q̅ → D: výstup má polovičnú frekvenciu", L"Q̅ → D: the output has half the frequency" },
    { L"Rezonancia: f0 = 1/(2π√(LC)) ≈ 1,59 kHz. Skúste zmeniť frekvenciu G1.", L"Resonance: f0 = 1/(2π√(LC)) ≈ 1.59 kHz. Try changing the frequency of G1." },
    { L"Zmeňte napätie U1 (8 – 20 V) – výstup ostáva ≈ 5,1 V.", L"Change voltage U1 (8 – 20 V) – the output stays ≈ 5.1 V." },
    { L"Posúvajte bežec kolieskom myši nad potenciometrom.", L"Move the wiper with the mouse wheel over the potentiometer." },
};

static const std::unordered_map<std::wstring, const wchar_t*>& dict() {
    static std::unordered_map<std::wstring, const wchar_t*> m = [] {
        std::unordered_map<std::wstring, const wchar_t*> d;
        for (auto& p : kDict) d.emplace(p[0], p[1]);
        return d;
    }();
    return m;
}

const wchar_t* tr(const wchar_t* sk) {
    if (g_lang != 1 || !sk) return sk;
    auto& d = dict();
    auto it = d.find(sk);
    return it == d.end() ? sk : it->second;
}

// text v lubovolnom jazyku (zo slovnika) -> text v aktualnom jazyku
std::wstring trAny(const std::wstring& s) {
    static std::unordered_map<std::wstring, const wchar_t*> back = [] {
        std::unordered_map<std::wstring, const wchar_t*> d;
        for (auto& p : kDict) d.emplace(p[1], p[0]);
        return d;
    }();
    auto it = back.find(s);
    return tr(it == back.end() ? s : std::wstring(it->second));
}

std::wstring tr(const std::wstring& sk) {
    if (g_lang != 1) return sk;
    auto& d = dict();
    auto it = d.find(sk);
    return it == d.end() ? sk : std::wstring(it->second);
}

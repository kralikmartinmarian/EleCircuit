#include "elements.h"
#include "sim.h"
#include <cstring>

bool g_realMeas = false;

static const double VT = 0.025865;     // tepelne napatie pri 27 °C
static const double RON = 1e-3;        // odpor zopnuteho kontaktu
static const double ROUT_LOGIC = 25;   // vystupny odpor logickych obvodov

static double pnjlim(double vnew, double vold, double vt, double vcrit, bool& lim) {
    if (vnew > vcrit && std::fabs(vnew - vold) > 2 * vt) {
        if (vold > 0) {
            double arg = 1 + (vnew - vold) / vt;
            vnew = arg > 0 ? vold + vt * std::log(arg) : vcrit;
        } else {
            vnew = vt * std::log(vnew / vt);
        }
        lim = true;
    }
    return vnew;
}
static double sexp(double a) { return std::exp(std::min(a, 300.0)); }

// ---------------------------------------------------------------- tabulka prvkov
static const ElemInfo kInfo[] = {
    { ET::Wire, "W", L"Vodič", L"Základné", true, 0, 0, L"", L"Spojenie s nulovým odporom. Ťahaním nakreslite vodič." },
    { ET::Ground, "GND", L"Uzemnenie", L"Základné", true, 0, 1, L"", L"Referenčný uzol 0 V." },
    { ET::Rail, "VCC", L"Napájací bod", L"Zdroje", true, 0, -1, L"", L"Zdroj napätia voči zemi (napr. +5 V)." },
    { ET::Resistor, "R", L"Rezistor", L"Pasívne súčiastky", true, 4, 0, L"R", L"Lineárny odpor, U = R·I." },
    { ET::Pot, "POT", L"Potenciometer", L"Pasívne súčiastky", false, 0, 0, L"P", L"Premenlivý odpor s bežcom. Koliesko myši mení polohu." },
    { ET::Capacitor, "C", L"Kondenzátor", L"Pasívne súčiastky", true, 4, 0, L"C", L"i = C·du/dt" },
    { ET::Inductor, "L", L"Cievka", L"Pasívne súčiastky", true, 4, 0, L"L", L"u = L·di/dt" },
    { ET::Transformer, "TR", L"Transformátor", L"Pasívne súčiastky", false, 0, 0, L"T", L"Dve magneticky viazané cievky." },
    { ET::Lamp, "LAMP", L"Žiarovka", L"Pasívne súčiastky", true, 4, 0, L"Z", L"Svieti podľa príkonu." },
    { ET::DCSource, "V", L"Jednosmerný zdroj", L"Zdroje", true, 0, -4, L"U", L"Zdroj stáleho jednosmerného napätia (napr. laboratórny zdroj)." },
    { ET::Battery, "BAT", L"Batéria", L"Zdroje", true, 0, -4, L"B", L"Batéria / článok so stálym napätím." },
    { ET::ACSource, "AC", L"Striedavý zdroj", L"Zdroje", true, 0, -4, L"G", L"Generátor sínus/obdĺžnik/trojuholník/píla." },
    { ET::SquareSource, "SQ", L"Generátor obdĺžnika", L"Zdroje", true, 0, -4, L"G", L"Pravouhlé impulzy 0 – 5 V." },
    { ET::CurrentSource, "I", L"Prúdový zdroj", L"Zdroje", true, 0, -4, L"I", L"Zdroj stáleho prúdu." },
    { ET::Switch, "S", L"Spínač", L"Spínače a ochrany", true, 4, 0, L"S", L"Kliknutím zapnete / vypnete." },
    { ET::PushButton, "PB", L"Tlačidlo", L"Spínače a ochrany", true, 4, 0, L"TL", L"Zopnuté len kým držíte myš." },
    { ET::SPDT, "SPDT", L"Prepínač", L"Spínače a ochrany", false, 0, 0, L"S", L"Prepína spoločný kontakt medzi A a B." },
    { ET::Fuse, "F", L"Poistka", L"Spínače a ochrany", true, 4, 0, L"F", L"Pri nadprúde sa pretaví. Kliknutím vymeníte." },
    { ET::Diode, "D", L"Dióda", L"Polovodiče", true, 4, 0, L"D", L"Shockleyho model PN prechodu." },
    { ET::LED, "LED", L"LED dióda", L"Polovodiče", true, 0, 4, L"D", L"Svieti podľa prúdu. Pri nadprúde zhorí." },
    { ET::Zener, "ZD", L"Zenerova dióda", L"Polovodiče", true, 0, -4, L"D", L"Stabilizácia napätia v závernom smere." },
    { ET::NPN, "NPN", L"Tranzistor NPN", L"Polovodiče", false, 0, 0, L"T", L"Bipolárny tranzistor (Ebers-Moll)." },
    { ET::PNP, "PNP", L"Tranzistor PNP", L"Polovodiče", false, 0, 0, L"T", L"Bipolárny tranzistor (Ebers-Moll)." },
    { ET::NMOS, "NMOS", L"N-MOSFET", L"Polovodiče", false, 0, 0, L"Q", L"Unipolárny tranzistor s kanálom N." },
    { ET::PMOS, "PMOS", L"P-MOSFET", L"Polovodiče", false, 0, 0, L"Q", L"Unipolárny tranzistor s kanálom P." },
    { ET::OpAmp, "OA", L"Operačný zosilňovač", L"Integrované obvody", false, 0, 0, L"OZ", L"Ideálny OZ so saturáciou výstupu." },
    { ET::Timer555, "555", L"Časovač 555", L"Integrované obvody", false, 0, 0, L"IO", L"Klasický časovač – astabilný/monostabilný." },
    { ET::LogicIn, "LIN", L"Logický vstup", L"Číslicová logika", true, -3, 0, L"", L"Kliknutím prepnete 0 / 1." },
    { ET::LogicOut, "LOUT", L"Logický výstup", L"Číslicová logika", true, 3, 0, L"", L"Zobrazuje logickú úroveň." },
    { ET::Clock, "CLK", L"Hodiny", L"Číslicová logika", true, -3, 0, L"", L"Periodický hodinový signál." },
    { ET::AND, "AND", L"Hradlo AND", L"Číslicová logika", false, 0, 0, L"", L"Logický súčin." },
    { ET::OR, "OR", L"Hradlo OR", L"Číslicová logika", false, 0, 0, L"", L"Logický súčet." },
    { ET::NOT, "NOT", L"Invertor NOT", L"Číslicová logika", false, 0, 0, L"", L"Negácia." },
    { ET::NAND, "NAND", L"Hradlo NAND", L"Číslicová logika", false, 0, 0, L"", L"Negovaný logický súčin." },
    { ET::NOR, "NOR", L"Hradlo NOR", L"Číslicová logika", false, 0, 0, L"", L"Negovaný logický súčet." },
    { ET::XOR, "XOR", L"Hradlo XOR", L"Číslicová logika", false, 0, 0, L"", L"Exkluzívny súčet." },
    { ET::DFF, "DFF", L"Klopný obvod D", L"Číslicová logika", false, 0, 0, L"KO", L"Preklápa sa nábežnou hranou hodín." },
    { ET::JKFF, "JKFF", L"Klopný obvod JK", L"Číslicová logika", false, 0, 0, L"KO", L"J=K=1 → preklopenie." },
    { ET::Voltmeter, "VM", L"Voltmeter", L"Meranie a popis", true, 0, 4, L"V", L"Meria napätie (DC / RMS / priemer)." },
    { ET::Ammeter, "AM", L"Ampérmeter", L"Meranie a popis", true, 4, 0, L"A", L"Meria prúd (DC / RMS / priemer)." },
    { ET::Probe, "PROBE", L"Sonda napätia", L"Meranie a popis", true, 0, -2, L"", L"Zobrazí napätie bodu voči zemi." },
    { ET::Label, "TEXT", L"Text / popis", L"Meranie a popis", false, 0, 0, L"", L"Textová poznámka v schéme." },
};
static_assert(sizeof(kInfo) / sizeof(kInfo[0]) == (size_t)ET::COUNT, "tabulka prvkov");

static const wchar_t* enPrefix(const wchar_t* p) {
    if (!wcscmp(p, L"TL")) return L"PB";
    if (!wcscmp(p, L"OZ")) return L"OA";
    if (!wcscmp(p, L"IO")) return L"IC";
    if (!wcscmp(p, L"KO")) return L"FF";
    if (!wcscmp(p, L"Z")) return L"LP";
    return p;
}
const ElemInfo& elemInfo(ET t) {
    if (g_lang != 1) return kInfo[(int)t];
    static ElemInfo en[(int)ET::COUNT];
    static bool init = false;
    if (!init) {
        for (int i = 0; i < (int)ET::COUNT; i++) {
            en[i] = kInfo[i];
            en[i].name = tr(kInfo[i].name);
            en[i].help = tr(kInfo[i].help);
            en[i].prefix = enPrefix(kInfo[i].prefix);
        }
        init = true;
    }
    return en[(int)t];
}
// suciastky dostupne v rezime Basic (meranie elektrickych obvodov)
bool isBasicElem(ET t) {
    switch (t) {
    case ET::Wire: case ET::Ground: case ET::Rail: case ET::Resistor: case ET::Pot: case ET::Capacitor:
    case ET::Inductor: case ET::Transformer: case ET::Lamp: case ET::DCSource: case ET::Battery: case ET::ACSource:
    case ET::CurrentSource: case ET::Switch: case ET::PushButton: case ET::SPDT: case ET::Fuse:
    case ET::Diode: case ET::LED: case ET::Voltmeter: case ET::Ammeter: case ET::Probe: case ET::Label:
        return true;
    default:
        return false;
    }
}
ET typeFromKey(const std::string& key) {
    for (auto& i : kInfo) if (key == i.key) return i.type;
    return ET::COUNT;
}

// ---------------------------------------------------------------- zaklad
Pt Element::xform(Pt l) const {
    int x = l.x, y = flip ? -l.y : l.y;
    switch (rot & 3) {
    case 0: return { p1.x + x, p1.y + y };
    case 1: return { p1.x - y, p1.y + x };
    case 2: return { p1.x - x, p1.y - y };
    default: return { p1.x + y, p1.y - x };
    }
}
PtF Element::xformF(PtF l) const {
    float x = l.x, y = flip ? -l.y : l.y;
    switch (rot & 3) {
    case 0: return { p1.x + x, p1.y + y };
    case 1: return { p1.x - y, p1.y + x };
    case 2: return { p1.x - x, p1.y - y };
    default: return { p1.x + y, p1.y - x };
    }
}
Pt Element::term(int i) const {
    if (twoPt()) return i == 0 ? p1 : p2;
    return xform(localPin(i));
}
float Element::length() const { return distF(p1, p2); }

RectF Element::bounds() const {
    if (twoPt()) {
        RectF r{ (float)std::min(p1.x, p2.x), (float)std::min(p1.y, p2.y), (float)std::max(p1.x, p2.x), (float)std::max(p1.y, p2.y) };
        return r.inflate(0.9f);
    }
    RectF lb = localBounds();
    PtF a = xformF({ lb.l, lb.t });
    RectF r{ a.x, a.y, a.x, a.y };
    r.add(xformF({ lb.r, lb.t }));
    r.add(xformF({ lb.l, lb.b }));
    r.add(xformF({ lb.r, lb.b }));
    return r;
}
bool Element::hit(PtF w, float tol) const {
    if (twoPt()) return distToSeg(w, p1, p2) <= tol;
    return bounds().contains(w);
}
void Element::reset() {
    cur = 0;
    std::fill(dotPos.begin(), dotPos.end(), 0.0f);
}
std::wstring Element::title() const {
    if (name.empty()) return info().name;
    return name + L" – " + info().name;
}
void Element::infoLines(std::vector<std::wstring>& o) const {
    o.push_back(title());
    if (numTerm() == 2 && tv.size() >= 2) {
        o.push_back(L"U = " + fmtSI(tv[0] - tv[1], L"V"));
        o.push_back(L"I = " + fmtSI(cur, L"A"));
        o.push_back(L"P = " + fmtSI(power(), L"W"));
    } else if (numTerm() == 1 && !tv.empty()) {
        o.push_back(L"U = " + fmtSI(tv[0], L"V"));
    }
}
double Element::power() const {
    double p = 0;
    for (int k = 0; k < numTerm() && k < (int)tv.size(); k++) p += tv[k] * termCur(k);
    return p;
}
double Element::scopeV() const {
    if (tv.size() >= 2) return tv[0] - tv[1];
    return tv.empty() ? 0 : tv[0];
}
void Element::advance(float fdt, float scale) {
    int n = twoPt() ? 1 : numTerm();
    if ((int)dotPos.size() < n) dotPos.resize(n, 0.0f);
    for (int k = 0; k < n; k++) {
        double i = twoPt() ? cur : termCur(k);
        if (std::fabs(i) < 1e-9) continue;
        // odmocninova skala: aj male prudy su viditelne, velke sa neponahlaju
        float sp = (float)std::clamp(std::copysign(std::sqrt(std::fabs(i) * scale), i) * 5.0, -8.0, 8.0);
        float p = dotPos[k] + sp * fdt;
        p = p - std::floor(p);
        dotPos[k] = p;
    }
}
int Element::addP(const char* key, const wchar_t* label, const wchar_t* unit, double v, PK kind) {
    Param p;
    p.key = key; p.label = label; p.unit = unit; p.v = v; p.kind = kind;
    params.push_back(p);
    return (int)params.size() - 1;
}
int Element::addChoice(const char* key, const wchar_t* label, std::vector<std::wstring> ch, int v) {
    Param p;
    p.key = key; p.label = label; p.kind = PK::Choice; p.v = v; p.choices = std::move(ch);
    params.push_back(p);
    return (int)params.size() - 1;
}
Param* Element::findP(const std::string& key) {
    for (auto& p : params) if (p.key == key) return &p;
    return nullptr;
}
// farby uzlov: odtiene rozlozene zlatym uhlom, aby susedne uzly mali odlisne farby
Color nodeColor(int node) {
    if (node <= 0) return T.element;           // zem / uzol 0
    float h = std::fmod(node * 0.618034f + 0.08f, 1.0f) * 6.0f;
    float s = 0.70f, v = T.dark ? 0.98f : 0.78f;
    int i = (int)h; float f = h - i;
    float p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
    float r, g, b;
    switch (i % 6) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
    }
    return { r, g, b, 1.0f };
}
static const unsigned kWireRgb[] = { 0, 0xe53935, 0xfb8c00, 0xfdd835, 0x43a047, 0x1e88e5, 0x8e24aa, 0xec407a, 0x8d6e63, 0x9e9e9e };
const int kWireColors = (int)(sizeof(kWireRgb) / sizeof(kWireRgb[0]));
Color wireUserColor(int idx) { return (idx > 0 && idx < kWireColors) ? rgb(kWireRgb[idx]) : T.element; }

Color Element::vcol(const DrawCtx& c, int k) const {
    if (c.wireMode == 1 && !c.icon) return k < (int)nodes.size() ? nodeColor(nodes[k]) : T.element;
    if (!c.showVolt || k >= (int)tv.size()) return T.element;
    return voltColor(tv[k], c.vRange);
}
Color Element::vcolV(const DrawCtx& c, double v) const {
    if (!c.showVolt || c.wireMode == 1) return T.element;
    return voltColor(v, c.vRange);
}
void Element::drawLeads(Gfx& g, const DrawCtx& c, float body) {
    g.setLine(p1, p2);
    float L = length();
    float a = (L - body) / 2;
    if (a > 0) {
        g.line({ 0.0f, 0.0f }, { a, 0.0f }, vcol(c, 0));
        g.line({ L - a, 0.0f }, { L, 0.0f }, vcol(c, 1));
    }
}
void Element::drawDots2(Gfx& g, const DrawCtx& c) {
    if (!c.showDots || c.icon || std::fabs(cur) < 1e-9 || dotPos.empty()) return;
    float L = length();
    for (float s = dotPos[0]; s < L; s += 1.0f) g.fillCircle({ s, 0.0f }, 0.13f, T.dot);
}
void Element::drawPinLeads(Gfx& g, const DrawCtx& c) {
    for (int k = 0; k < numTerm(); k++) g.line(PtF(localPin(k)), leadInner(k), vcol(c, k));
}
void Element::drawDotsMulti(Gfx& g, const DrawCtx& c) {
    if (!c.showDots || c.icon) return;
    for (int k = 0; k < numTerm() && k < (int)dotPos.size(); k++) {
        if (std::fabs(termCur(k)) < 1e-9) continue;
        PtF a = PtF(localPin(k)), b = leadInner(k);
        float L = distF(a, b);
        if (L < 0.01f) continue;
        for (float s = dotPos[k]; s < L; s += 1.0f) g.fillCircle(lerpF(a, b, s / L), 0.13f, T.dot);
    }
}
// ---------------------------------------------------------------- popisy
static const float kValSz = 0.62f, kNameSz = 0.56f;
static float textWEst(const std::wstring& s, float sz) { return (float)s.size() * 0.56f * sz; }

void Element::drawLabel2(Gfx& g, const DrawCtx& c, float off) {
    labOff = off;
    if (!c.showValues || c.icon) return;
    std::wstring v = valueStr();
    if (name.empty() && v.empty()) return;
    float dx = (float)(p2.x - p1.x), dy = (float)(p2.y - p1.y);
    PtF m = { (p1.x + p2.x) * 0.5f, (p1.y + p2.y) * 0.5f };
    bool alt = labelPos == 1;
    if (std::fabs(dx) >= std::fabs(dy)) {
        if (!alt) {
            float y = m.y - off;
            if (!v.empty()) { g.textW({ m.x, y }, v, T.text, kValSz, AL_C | AL_B); y -= 0.72f; }
            if (!name.empty()) g.textW({ m.x, y }, name, T.textDim, kNameSz, AL_C | AL_B, true);
        } else {
            float y = m.y + off;
            if (!name.empty()) { g.textW({ m.x, y }, name, T.textDim, kNameSz, AL_C | AL_T, true); y += 0.68f; }
            if (!v.empty()) g.textW({ m.x, y }, v, T.text, kValSz, AL_C | AL_T);
        }
    } else {
        float x = alt ? m.x - off : m.x + off;
        int ah = alt ? AL_R : AL_L;
        if (!name.empty() && !v.empty()) {
            g.textW({ x, m.y - 0.38f }, name, T.textDim, kNameSz, ah | AL_M, true);
            g.textW({ x, m.y + 0.38f }, v, T.text, kValSz, ah | AL_M);
        } else if (!v.empty()) g.textW({ x, m.y }, v, T.text, kValSz, ah | AL_M);
        else g.textW({ x, m.y }, name, T.textDim, kNameSz, ah | AL_M, true);
    }
}

void Element::drawLabelAt(Gfx& g, const DrawCtx& c, PtF, int) {
    if (!c.showValues || c.icon) return;
    std::wstring v = valueStr();
    if (name.empty() && v.empty()) return;
    g.identity();
    RectF b = bounds();
    switch (labelPos) {
    case 1: {   // vlavo hore
        float x = b.l - 0.3f, y = b.t + 0.4f;
        if (!name.empty()) { g.textW({ x, y }, name, T.textDim, kNameSz, AL_R | AL_M, true); y += 0.75f; }
        if (!v.empty()) g.textW({ x, y }, v, T.text, kValSz, AL_R | AL_M);
        break;
    }
    case 2: {   // nad telesom
        float x = (b.l + b.r) / 2, y = b.t - 0.2f;
        if (!v.empty()) { g.textW({ x, y }, v, T.text, kValSz, AL_C | AL_B); y -= 0.72f; }
        if (!name.empty()) g.textW({ x, y }, name, T.textDim, kNameSz, AL_C | AL_B, true);
        break;
    }
    case 3: {   // pod telesom
        float x = (b.l + b.r) / 2, y = b.b + 0.2f;
        if (!name.empty()) { g.textW({ x, y }, name, T.textDim, kNameSz, AL_C | AL_T, true); y += 0.68f; }
        if (!v.empty()) g.textW({ x, y }, v, T.text, kValSz, AL_C | AL_T);
        break;
    }
    default: {  // vpravo hore
        float x = b.r + 0.3f, y = b.t + 0.4f;
        if (!name.empty()) { g.textW({ x, y }, name, T.textDim, kNameSz, AL_L | AL_M, true); y += 0.75f; }
        if (!v.empty()) g.textW({ x, y }, v, T.text, kValSz, AL_L | AL_M);
    }
    }
}

int Element::labelKind() const {
    if (type == ET::Wire || type == ET::Label || type == ET::Timer555) return 0;
    if (twoPt()) return numTerm() == 2 ? 1 : 0;
    return 2;
}

bool Element::labelRect(int pos, RectF& r) const {
    std::wstring v = valueStr();
    if (name.empty() && v.empty()) return false;
    float w = std::max(textWEst(v, kValSz), textWEst(name, kNameSz));
    int lines = (name.empty() ? 0 : 1) + (v.empty() ? 0 : 1);
    float h = lines * 0.72f;
    if (labelKind() == 1) {
        float dx = (float)(p2.x - p1.x), dy = (float)(p2.y - p1.y);
        PtF m = { (p1.x + p2.x) * 0.5f, (p1.y + p2.y) * 0.5f };
        float off = labOff;
        if (pos > 1) return false;
        if (std::fabs(dx) >= std::fabs(dy)) r = pos == 0 ? RectF{ m.x - w / 2, m.y - off - h, m.x + w / 2, m.y - off } : RectF{ m.x - w / 2, m.y + off, m.x + w / 2, m.y + off + h };
        else r = pos == 0 ? RectF{ m.x + off, m.y - h / 2, m.x + off + w, m.y + h / 2 } : RectF{ m.x - off - w, m.y - h / 2, m.x - off, m.y + h / 2 };
        return true;
    }
    RectF b = bounds();
    switch (pos) {
    case 0: r = { b.r + 0.3f, b.t + 0.05f, b.r + 0.3f + w, b.t + 0.05f + h }; return true;
    case 1: r = { b.l - 0.3f - w, b.t + 0.05f, b.l - 0.3f, b.t + 0.05f + h }; return true;
    case 2: { float x = (b.l + b.r) / 2; r = { x - w / 2, b.t - 0.2f - h, x + w / 2, b.t - 0.2f }; return true; }
    case 3: { float x = (b.l + b.r) / 2; r = { x - w / 2, b.b + 0.2f, x + w / 2, b.b + 0.2f + h }; return true; }
    }
    return false;
}

static float rectOverlap(const RectF& a, const RectF& b) {
    float w = std::min(a.r, b.r) - std::max(a.l, b.l), h = std::min(a.b, b.b) - std::max(a.t, b.t);
    return (w > 0 && h > 0) ? w * h : 0.0f;
}
static float segRectLen(PtF a, PtF b, const RectF& r) {
    // dlzka useku vodica (vodorovny / zvisly / sikmy) vnutri obdlznika - priblizne vzorkovanim
    float L = distF(a, b);
    int n = std::max(2, (int)(L * 4));
    float in = 0;
    for (int i = 0; i < n; i++) {
        PtF p = lerpF(a, b, (i + 0.5f) / n);
        if (r.contains(p)) in += L / n;
    }
    return in;
}

void placeLabels(const std::vector<std::unique_ptr<Element>>& el, bool showValues) {
    if (!showValues) return;
    std::vector<RectF> placed;
    std::vector<RectF> bodies(el.size());
    for (size_t i = 0; i < el.size(); i++) {
        const Element* e = el[i].get();
        if (e->type == ET::Wire) continue;
        RectF b = e->bounds();
        if (e->twoPt()) b = b.inflate(-0.35f);   // dvojbodove maju velkoryse hranice
        bodies[i] = b;
    }
    for (size_t i = 0; i < el.size(); i++) {
        Element* e = el[i].get();
        int kind = e->labelKind();
        if (!kind) continue;
        int npos = kind == 1 ? 2 : 4;
        float best = 1e30f, curScore = 1e30f; int bestPos = 0;
        RectF bestR{};
        for (int p = 0; p < npos; p++) {
            RectF r;
            if (!e->labelRect(p, r)) continue;
            RectF ri = r.inflate(0.12f);
            float s = 0;
            for (size_t j = 0; j < el.size(); j++) {
                if (j == i) continue;
                const Element* o = el[j].get();
                if (o->type == ET::Wire) s += segRectLen(PtF(o->p1), PtF(o->p2), ri) * 0.6f;
                else s += rectOverlap(ri, bodies[j]);
            }
            for (auto& q : placed) s += rectOverlap(ri, q) * 1.5f;
            s += p * 0.01f;   // pri zhode preferuj predvolene umiestnenie
            if (p == e->labelPos) curScore = s;
            if (s < best) { best = s; bestPos = p; bestR = r; }
        }
        if (best >= 1e29f) continue;
        // hystereza - popis neskace pri drobnych zmenach textu
        if (curScore < 1e29f && curScore <= best + 0.05f) bestPos = e->labelPos;
        e->labelPos = bestPos;
        RectF fr;
        if (e->labelRect(bestPos, fr)) placed.push_back(fr);
    }
}
static int alignAway(Pt a, Pt b) {
    int dx = b.x - a.x, dy = b.y - a.y;
    if (std::abs(dy) >= std::abs(dx)) return dy < 0 ? (AL_C | AL_B) : (AL_C | AL_T);
    return dx > 0 ? (AL_L | AL_M) : (AL_R | AL_M);
}

// ---------------------------------------------------------------- Vodic
class Wire : public Element {
public:
    Wire() : Element(ET::Wire) {
        addChoice("color", L"Farba vodiča", { L"Automaticky", L"Červená", L"Oranžová", L"Žltá", L"Zelená", L"Modrá", L"Fialová", L"Ružová", L"Hnedá", L"Sivá" }, 0);
    }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLine(p1, p2);
        int uc = params.empty() ? 0 : (int)P(0);
        g.line({ 0.0f, 0.0f }, { length(), 0.0f }, (uc > 0 && !c.icon) ? wireUserColor(uc) : vcol(c, 0));
        drawDots2(g, c);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        o.push_back(L"Vodič");
        o.push_back(L"U = " + fmtSI(tv.empty() ? 0 : tv[0], L"V") + L2(L"  (voči zemi)", L"  (to ground)"));
        o.push_back(L"I = " + fmtSI(cur, L"A"));
    }
    double power() const override { return 0; }
    double scopeV() const override { return tv.empty() ? 0 : tv[0]; }
};

// ---------------------------------------------------------------- Uzemnenie
class Ground : public Element {
public:
    Ground() : Element(ET::Ground) {}
    int numTerm() const override { return 1; }
    double termCur(int) const override { return 0; }
    double power() const override { return 0; }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLine(p1, p2);
        float L = length();
        g.line({ 0.0f, 0.0f }, { L, 0.0f }, vcol(c, 0));
        Color e = T.element;
        g.line({ L, -0.75f }, { L, 0.75f }, e, LW * 1.4f);
        g.line({ L + 0.28f, -0.48f }, { L + 0.28f, 0.48f }, e, LW * 1.3f);
        g.line({ L + 0.56f, -0.22f }, { L + 0.56f, 0.22f }, e, LW * 1.2f);
    }
    void infoLines(std::vector<std::wstring>& o) const override { o.push_back(L2(L"Uzemnenie (0 V)", L"Ground (0 V)")); }
};

// ---------------------------------------------------------------- Napajaci bod
class Rail : public Element {
public:
    Rail() : Element(ET::Rail) { addP("v", L"Napätie", L"V", 5); }
    int numTerm() const override { return 1; }
    int numVS() const override { return 1; }
    void stampLin(Sim& s) override { s.stampVSMat(nodes[0], 0, vsBase); }
    void stampStep(Sim& s) override { s.stampVSRhs(vsBase, P(0)); }
    void stepDone(Sim& s) override { cur = s.I(vsBase); }
    double termCur(int) const override { return cur; }
    std::wstring valueStr() const override { return (P(0) >= 0 ? L"+" : L"") + fmtSI(P(0), L"V"); }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLine(p1, p2);
        float L = length();
        g.line({ 0.0f, 0.0f }, { L, 0.0f }, vcol(c, 0));
        g.line({ L, -0.55f }, { L, 0.55f }, T.element, LW * 1.6f);
        drawDots2(g, c);
        if (!c.icon) g.text({ L + 0.3f, 0.0f }, valueStr(), T.text, 0.62f, alignAway(p1, p2), true);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        o.push_back(std::wstring(L2(L"Napájací bod ", L"Supply rail ")) + valueStr());
        o.push_back(L"I = " + fmtSI(-cur, L"A") + L2(L" (dodávaný)", L" (supplied)"));
        o.push_back(L"P = " + fmtSI(-power(), L"W") + L2(L" (dodávaný)", L" (supplied)"));
    }
};

// ---------------------------------------------------------------- Rezistor
static void drawResistorBody(Gfx& g, const DrawCtx& c, const Element* e, float x0, float x1, double v0, double v1, Color (*vc)(const DrawCtx&, double)) {
    if (g_symIEC) {
        g.fillRect({ x0, -0.42f }, { x1, 0.42f }, withA(T.canvas, 1.0f));
        g.rect({ x0, -0.42f }, { x1, 0.42f }, T.element, LW);
    } else {
        const int n = 6;
        float w = (x1 - x0);
        PtF prev = { x0, 0.0f };
        for (int i = 0; i <= n; i++) {
            PtF p = (i == n) ? PtF{ x1, 0.0f } : PtF{ x0 + w * (i + 0.5f) / n, (i % 2) ? 0.45f : -0.45f };
            double v = v0 + (v1 - v0) * (p.x - x0) / w;
            g.line(prev, p, vc(c, v), LW);
            prev = p;
        }
    }
    (void)e;
}
static Color vcStatic(const DrawCtx& c, double v) { return (c.showVolt && c.wireMode != 1) ? voltColor(v, c.vRange) : T.element; }

class Resistor : public Element {
public:
    Resistor() : Element(ET::Resistor) { addP("r", L"Odpor", L"Ω", 1000); }
    double R() const { return std::max(P(0), 1e-6); }
    void stampLin(Sim& s) override { s.stampG(nodes[0], nodes[1], 1.0 / R()); }
    void stepDone(Sim&) override { cur = (tv[0] - tv[1]) / R(); }
    std::wstring valueStr() const override { return fmtSI(P(0), L"Ω"); }
    void draw(Gfx& g, const DrawCtx& c) override {
        float L = length(), m = L / 2;
        drawLeads(g, c, 2.4f);
        double v0 = tv.size() > 1 ? tv[0] : 0, v1 = tv.size() > 1 ? tv[1] : 0;
        drawResistorBody(g, c, this, m - 1.2f, m + 1.2f, v0, v1, vcStatic);
        drawDots2(g, c);
        drawLabel2(g, c, 0.85f);
    }
};

// ---------------------------------------------------------------- Potenciometer
class Pot : public Element {
public:
    double i1 = 0, i2 = 0;
    Pot() : Element(ET::Pot) {
        addP("r", L"Celkový odpor", L"Ω", 10000);
        addP("pos", L"Poloha bežca", L"", 0.5, PK::Slider);
    }
    int numTerm() const override { return 3; }
    Pt localPin(int i) const override { static const Pt p[3] = { {0,0},{4,0},{2,-2} }; return p[i]; }
    PtF leadInner(int i) const override { static const PtF p[3] = { {0.8f,0.0f},{3.2f,0.0f},{2.0f,-1.2f} }; return p[i]; }
    RectF localBounds() const override { return { -0.2f, -2.2f, 4.2f, 0.7f }; }
    double pos() const { return std::clamp(P(1), 0.0, 1.0); }
    double R1() const { return std::max(P(0) * pos(), 0.01); }
    double R2() const { return std::max(P(0) * (1 - pos()), 0.01); }
    void stampLin(Sim& s) override { s.stampG(nodes[0], nodes[2], 1.0 / R1()); s.stampG(nodes[2], nodes[1], 1.0 / R2()); }
    void stepDone(Sim&) override { i1 = (tv[0] - tv[2]) / R1(); i2 = (tv[2] - tv[1]) / R2(); cur = i1; }
    double termCur(int k) const override { return k == 0 ? i1 : k == 1 ? -i2 : i2 - i1; }
    bool wheelAdjust(int d) override { params[1].v = std::clamp(pos() + d * 0.02, 0.0, 1.0); return true; }
    std::wstring valueStr() const override {
        wchar_t b[32]; swprintf(b, 32, L"  %.0f %%", pos() * 100);
        return fmtSI(P(0), L"Ω") + b;
    }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLocal(p1, rot, flip);
        drawPinLeads(g, c);
        double v0 = tv.size() > 2 ? tv[0] : 0, v1 = tv.size() > 2 ? tv[1] : 0;
        drawResistorBody(g, c, this, 0.8f, 3.2f, v0, v1, vcStatic);
        float xw = 0.8f + 2.4f * (float)pos();
        g.poly({ {2.0f,-1.2f}, {xw,-1.2f}, {xw,-0.75f} }, vcol(c, 2));
        g.fill({ {xw - 0.25f,-0.85f}, {xw + 0.25f,-0.85f}, {xw,-0.45f} }, T.element);
        drawDotsMulti(g, c);
        drawLabelAt(g, c, {}, 0);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        o.push_back(title());
        wchar_t b[64]; swprintf(b, 64, L2(L"Poloha bežca: %.0f %%", L"Wiper position: %.0f %%"), pos() * 100); o.push_back(b);
        o.push_back(L2(L"R(A–bežec) = ", L"R(A–wiper) = ") + fmtSI(R1(), L"Ω"));
        o.push_back(L2(L"R(bežec–B) = ", L"R(wiper–B) = ") + fmtSI(R2(), L"Ω"));
        if (tv.size() > 2) o.push_back(L2(L"U bežca = ", L"U wiper = ") + fmtSI(tv[2], L"V"));
        o.push_back(L"P = " + fmtSI(power(), L"W"));
    }
    double scopeV() const override { return tv.size() > 2 ? tv[2] : 0; }
};

// ---------------------------------------------------------------- Kondenzator
class Capacitor : public Element {
public:
    double vold = 0, iold = 0, G = 0, h = 0;
    Capacitor() : Element(ET::Capacitor) {
        addP("c", L"Kapacita", L"F", 10e-6);
        addChoice("pol", L"Typ", { L"Nepolarizovaný", L"Elektrolytický" }, 0);
    }
    double C() const { return std::max(P(0), 1e-18); }
    void reset() override { Element::reset(); vold = iold = 0; }
    void stampLin(Sim& s) override { G = 2 * C() / s.dt; s.stampG(nodes[0], nodes[1], G); }
    void stampStep(Sim& s) override { h = G * vold + iold; s.stampI(nodes[0], nodes[1], -h); }
    void stepDone(Sim&) override { double v = tv[0] - tv[1]; cur = G * v - h; vold = v; iold = cur; }
    std::wstring valueStr() const override { return fmtSI(P(0), L"F"); }
    void draw(Gfx& g, const DrawCtx& c) override {
        float L = length(), m = L / 2;
        drawLeads(g, c, 0.5f);
        g.line({ m - 0.25f, -0.95f }, { m - 0.25f, 0.95f }, T.element, LW * 1.5f);
        if (P(1) > 0.5) {
            g.rect({ m + 0.18f, -0.95f }, { m + 0.4f, 0.95f }, T.element, LW);
            g.fillRect({ m + 0.18f, -0.95f }, { m + 0.4f, 0.95f }, T.element);
            if (!c.icon) g.text({ m - 0.85f, -0.8f }, L"+", T.text, 0.6f, AL_C | AL_M, true);
        } else {
            g.line({ m + 0.25f, -0.95f }, { m + 0.25f, 0.95f }, T.element, LW * 1.5f);
        }
        drawDots2(g, c);
        drawLabel2(g, c, 1.2f);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        Element::infoLines(o);
        double v = tv.size() > 1 ? tv[0] - tv[1] : 0;
        o.push_back(L2(L"Energia = ", L"Energy = ") + fmtSI(0.5 * C() * v * v, L"J"));
    }
};

// ---------------------------------------------------------------- Cievka
class Inductor : public Element {
public:
    double vold = 0, iold = 0, G = 0, h = 0;
    Inductor() : Element(ET::Inductor) { addP("l", L"Indukčnosť", L"H", 10e-3); }
    double Lv() const { return std::max(P(0), 1e-15); }
    void reset() override { Element::reset(); vold = iold = 0; }
    void stampLin(Sim& s) override { G = s.dt / (2 * Lv()); s.stampG(nodes[0], nodes[1], G); }
    void stampStep(Sim& s) override { h = iold + G * vold; s.stampI(nodes[0], nodes[1], h); }
    void stepDone(Sim&) override { double v = tv[0] - tv[1]; cur = G * v + h; vold = v; iold = cur; }
    std::wstring valueStr() const override { return fmtSI(P(0), L"H"); }
    void draw(Gfx& g, const DrawCtx& c) override {
        float L = length(), m = L / 2;
        drawLeads(g, c, 3.2f);
        for (int i = 0; i < 4; i++) g.arc({ m - 1.2f + i * 0.8f, 0.0f }, 0.4f, (float)PI, (float)(2 * PI), T.element, LW * 1.15f, 12);
        drawDots2(g, c);
        drawLabel2(g, c, 0.85f);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        Element::infoLines(o);
        o.push_back(L2(L"Energia = ", L"Energy = ") + fmtSI(0.5 * Lv() * cur * cur, L"J"));
    }
};

// ---------------------------------------------------------------- Transformator
class Transformer : public Element {
public:
    double G11 = 0, G12 = 0, G22 = 0, i1 = 0, i2 = 0, v1o = 0, v2o = 0, h1 = 0, h2 = 0;
    Transformer() : Element(ET::Transformer) {
        addP("l1", L"Indukčnosť primáru", L"H", 1);
        addP("ratio", L"Prevod N2/N1", L"", 1);
        addP("k", L"Činiteľ väzby k", L"", 0.999);
    }
    int numTerm() const override { return 4; }
    Pt localPin(int i) const override { static const Pt p[4] = { {0,-2},{0,2},{4,-2},{4,2} }; return p[i]; }
    PtF leadInner(int i) const override { static const PtF p[4] = { {1.4f,-1.6f},{1.4f,1.6f},{2.6f,-1.6f},{2.6f,1.6f} }; return p[i]; }
    RectF localBounds() const override { return { -0.2f, -2.3f, 4.2f, 2.3f }; }
    void reset() override { Element::reset(); i1 = i2 = v1o = v2o = 0; }
    void stampLin(Sim& s) override {
        double L1 = std::max(P(0), 1e-9), n = std::max(P(1), 1e-6), k = std::clamp(P(2), 0.0, 0.99999);
        double L2 = L1 * n * n, M = k * std::sqrt(L1 * L2), det = L1 * L2 - M * M;
        double f = s.dt / 2 / det;
        G11 = f * L2; G22 = f * L1; G12 = -f * M;
        int a1 = nodes[0], b1 = nodes[1], a2 = nodes[2], b2 = nodes[3];
        s.stampVCCS(a1, b1, a1, b1, G11); s.stampVCCS(a1, b1, a2, b2, G12);
        s.stampVCCS(a2, b2, a1, b1, G12); s.stampVCCS(a2, b2, a2, b2, G22);
    }
    void stampStep(Sim& s) override {
        h1 = i1 + G11 * v1o + G12 * v2o;
        h2 = i2 + G12 * v1o + G22 * v2o;
        s.stampI(nodes[0], nodes[1], h1);
        s.stampI(nodes[2], nodes[3], h2);
    }
    void stepDone(Sim&) override {
        double v1 = tv[0] - tv[1], v2 = tv[2] - tv[3];
        i1 = G11 * v1 + G12 * v2 + h1;
        i2 = G12 * v1 + G22 * v2 + h2;
        v1o = v1; v2o = v2; cur = i1;
    }
    double termCur(int k) const override { return k == 0 ? i1 : k == 1 ? -i1 : k == 2 ? i2 : -i2; }
    std::wstring valueStr() const override { wchar_t b[48]; swprintf(b, 48, L"1 : %.3g", P(1)); return b; }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLocal(p1, rot, flip);
        g.poly({ {0.0f,-2.0f}, {1.4f,-2.0f}, {1.4f,-1.6f} }, vcol(c, 0));
        g.poly({ {0.0f,2.0f}, {1.4f,2.0f}, {1.4f,1.6f} }, vcol(c, 1));
        g.poly({ {4.0f,-2.0f}, {2.6f,-2.0f}, {2.6f,-1.6f} }, vcol(c, 2));
        g.poly({ {4.0f,2.0f}, {2.6f,2.0f}, {2.6f,1.6f} }, vcol(c, 3));
        for (int i = 0; i < 4; i++) {
            float y = -1.2f + i * 0.8f;
            g.arc({ 1.4f, y }, 0.4f, (float)(-PI / 2), (float)(PI / 2), T.element, LW, 10);
            g.arc({ 2.6f, y }, 0.4f, (float)(PI / 2), (float)(3 * PI / 2), T.element, LW, 10);
        }
        g.line({ 1.92f, -1.7f }, { 1.92f, 1.7f }, T.element, LW);
        g.line({ 2.08f, -1.7f }, { 2.08f, 1.7f }, T.element, LW);
        g.fillCircle({ 0.85f, -1.45f }, 0.13f, T.element);
        g.fillCircle({ 3.15f, -1.45f }, 0.13f, T.element);
        if (c.showDots && !c.icon) {
            // body prudu pozdlz vyvodov
            for (int k = 0; k < 4 && k < (int)dotPos.size(); k++) {
                if (std::fabs(termCur(k)) < 1e-9) continue;
                PtF a = PtF(localPin(k)), m = { leadInner(k).x, a.y }, e = leadInner(k);
                float l1 = distF(a, m), l2 = distF(m, e);
                for (float s = dotPos[k]; s < l1 + l2; s += 1.0f) {
                    PtF p = s < l1 ? lerpF(a, m, s / l1) : lerpF(m, e, (s - l1) / std::max(l2, 0.01f));
                    g.fillCircle(p, 0.13f, T.dot);
                }
            }
        }
        drawLabelAt(g, c, {}, 0);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        o.push_back(title());
        if (tv.size() < 4) return;
        o.push_back(L"U1 = " + fmtSI(tv[0] - tv[1], L"V") + L",  I1 = " + fmtSI(i1, L"A"));
        o.push_back(L"U2 = " + fmtSI(tv[2] - tv[3], L"V") + L",  I2 = " + fmtSI(i2, L"A"));
    }
    double scopeV() const override { return tv.size() >= 4 ? tv[2] - tv[3] : 0; }
};

// ---------------------------------------------------------------- Ziarovka
class Lamp : public Element {
public:
    Lamp() : Element(ET::Lamp) {
        addP("vr", L"Menovité napätie", L"V", 12);
        addP("pr", L"Menovitý výkon", L"W", 5);
    }
    double R() const { double v = std::max(std::fabs(P(0)), 1e-3), p = std::max(P(1), 1e-6); return v * v / p; }
    void stampLin(Sim& s) override { s.stampG(nodes[0], nodes[1], 1.0 / R()); }
    void stepDone(Sim&) override { cur = (tv[0] - tv[1]) / R(); }
    std::wstring valueStr() const override { return fmtSI(P(0), L"V") + L" / " + fmtSI(P(1), L"W"); }
    void draw(Gfx& g, const DrawCtx& c) override {
        float L = length(), m = L / 2;
        drawLeads(g, c, 1.8f);
        double b = std::clamp(power() / std::max(P(1), 1e-9), 0.0, 1.3);
        if (b > 0.01 && !c.icon) {
            g.fillCircle({ m, 0.0f }, 0.9f + 0.9f * (float)b, rgb(0xffd54a, 0.18f * (float)std::min(b, 1.0)));
            g.fillCircle({ m, 0.0f }, 0.9f, rgb(0xffe27a, 0.85f * (float)std::min(b, 1.0)));
        }
        g.circle({ m, 0.0f }, 0.9f, T.element);
        g.line({ m - 0.64f, -0.64f }, { m + 0.64f, 0.64f }, T.element);
        g.line({ m - 0.64f, 0.64f }, { m + 0.64f, -0.64f }, T.element);
        drawDots2(g, c);
        drawLabel2(g, c, 1.25f);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        Element::infoLines(o);
        wchar_t b[64]; swprintf(b, 64, L2(L"Jas: %.0f %%", L"Brightness: %.0f %%"), 100 * std::clamp(power() / std::max(P(1), 1e-9), 0.0, 9.99));
        o.push_back(b);
        o.push_back(L"R = " + fmtSI(R(), L"Ω"));
    }
};

// ---------------------------------------------------------------- Jednosmerny zdroj
class DCSource : public Element {
public:
    explicit DCSource(ET t) : Element(t) {
        addP("v", L"Napätie", L"V", t == ET::Battery ? 4.5 : 9);
        if (t == ET::Battery) addP("ri", L"Vnútorný odpor (pri reálnom meraní, 0 = ideálny)", L"Ω", 0);
    }
    double rIn() const { return (g_realMeas && type == ET::Battery) ? std::max(P(1), 0.0) : 0.0; }
    int numVS() const override { return 1; }
    void stampLin(Sim& s) override {
        s.stampVSMat(nodes[1], nodes[0], vsBase);
        if (double r = rIn()) s.addA(s.vsRow(vsBase), s.vsRow(vsBase), -r);   // U svoriek = E - Ri*I
    }
    void stampStep(Sim& s) override { s.stampVSRhs(vsBase, P(0)); }
    void stepDone(Sim& s) override { cur = -s.I(vsBase); }
    std::wstring valueStr() const override { return fmtSI(P(0), L"V"); }
    void draw(Gfx& g, const DrawCtx& c) override {
        float L = length(), m = L / 2;
        if (type == ET::Battery) {
            // baterka: dlha tenka ciara = +, kratka hruba = -
            drawLeads(g, c, 0.5f);
            g.line({ m - 0.25f, -0.45f }, { m - 0.25f, 0.45f }, T.element, LW * 2.6f);
            g.line({ m + 0.25f, -0.95f }, { m + 0.25f, 0.95f }, T.element, LW * 1.3f);
            if (!c.icon) g.text({ m + 0.85f, -0.85f }, L"+", T.text, 0.6f, AL_C | AL_M, true);
            drawDots2(g, c);
            drawLabel2(g, c, 1.25f);
            return;
        }
        // jednosmerny zdroj: kruzok so znakom "=" (kresleny kolmo na smer, ako vlna pri AC zdroji)
        drawLeads(g, c, 2.0f);
        g.circle({ m, 0.0f }, 1.0f, T.element);
        g.line({ m - 0.2f, -0.5f }, { m - 0.2f, 0.5f }, T.element, LW * 1.1f);
        g.line({ m + 0.2f, -0.5f }, { m + 0.2f, 0.5f }, T.element, LW * 1.1f);
        if (!c.icon) g.text({ m + 1.25f, -1.0f }, L"+", T.text, 0.6f, AL_C | AL_M, true);
        drawDots2(g, c);
        drawLabel2(g, c, 1.4f);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        o.push_back(title());
        if (rIn() > 0) {
            o.push_back(L2(L"Napätie naprázdno: ", L"Open-circuit voltage: ") + fmtSI(P(0), L"V") + L2(L", vnútorný odpor ", L", internal resistance ") + fmtSI(rIn(), L"Ω"));
            o.push_back(L2(L"Napätie na svorkách: ", L"Terminal voltage: ") + fmtSI(tv.size() > 1 ? tv[1] - tv[0] : P(0), L"V"));
        } else o.push_back(L"U = " + fmtSI(P(0), L"V"));
        o.push_back(L"I = " + fmtSI(cur, L"A"));
        o.push_back(L"P = " + fmtSI(-power(), L"W") + L2(L" (dodávaný)", L" (supplied)"));
    }
    double scopeV() const override { return tv.size() > 1 ? tv[1] - tv[0] : 0; }
};

// ---------------------------------------------------------------- Striedavy zdroj / generator
class ACSource : public Element {
public:
    ACSource(ET t) : Element(t) {
        addChoice("wave", L"Priebeh", { L"Sínus", L"Obdĺžnik", L"Trojuholník", L"Píla" }, t == ET::SquareSource ? 1 : 0);
        addP("amp", L"Amplitúda", L"V", t == ET::SquareSource ? 2.5 : 10);
        addP("freq", L"Frekvencia", L"Hz", t == ET::SquareSource ? 10 : 50);
        addP("off", L"Jednosmerná zložka", L"V", t == ET::SquareSource ? 2.5 : 0);
        addP("phase", L"Fáza", L"°", 0);
        addP("duty", L"Strieda", L"%", 50);
    }
    int numVS() const override { return 1; }
    double value(double t) const {
        double A = P(1), f = P(2), off = P(3), ph = P(4) / 360.0;
        double x = f * t + ph;
        double fr = x - std::floor(x);
        switch ((int)P(0)) {
        case 1: return off + (fr < std::clamp(P(5), 0.0, 100.0) / 100.0 ? A : -A);
        case 2: return off + A * (fr < 0.5 ? (-1 + 4 * fr) : (3 - 4 * fr));
        case 3: return off + A * (2 * fr - 1);
        default: return off + A * std::sin(2 * PI * x);
        }
    }
    void stampLin(Sim& s) override { s.stampVSMat(nodes[1], nodes[0], vsBase); }
    void stampStep(Sim& s) override { s.stampVSRhs(vsBase, value(s.t + s.dt)); }
    void stepDone(Sim& s) override { cur = -s.I(vsBase); }
    std::wstring valueStr() const override { return fmtSI(P(1), L"V") + L", " + fmtSI(P(2), L"Hz"); }
    void draw(Gfx& g, const DrawCtx& c) override {
        float L = length(), m = L / 2;
        drawLeads(g, c, 2.0f);
        g.circle({ m, 0.0f }, 1.0f, T.element);
        // symbol priebehu - kreslime kolmo na smer (vlny vzdy "lezia")
        std::vector<PtF> w;
        int wave = (int)P(0);
        for (int i = 0; i <= 24; i++) {
            float u = i / 24.0f;               // 0..1
            float y;
            if (wave == 0) y = -std::sin(u * 2 * (float)PI);
            else if (wave == 1) y = u < 0.5f ? -1.0f : 1.0f;
            else if (wave == 2) y = u < 0.25f ? -4 * u : (u < 0.75f ? -1 + 4 * (u - 0.25f) : 1 - 4 * (u - 0.75f));
            else y = 1 - 2 * u;
            w.push_back({ m + y * 0.4f, -0.6f + 1.2f * u });
        }
        if (wave == 1) { w = { {m - 0.4f,-0.6f},{m - 0.4f,0.0f},{m + 0.4f,0.0f},{m + 0.4f,0.6f} }; }
        if (wave == 3) { w = { {m + 0.4f,-0.6f},{m - 0.4f,0.3f},{m - 0.4f,-0.1f}, {m + 0.25f, 0.6f} }; }
        g.polyV(w, T.element, LW * 0.9f);
        if (!c.icon) g.text({ m + 1.25f, -1.0f }, L"+", T.text, 0.6f, AL_C | AL_M, true);
        drawDots2(g, c);
        drawLabel2(g, c, 1.4f);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        o.push_back(title());
        o.push_back(L"u(t) = " + fmtSI(tv.size() > 1 ? tv[1] - tv[0] : 0, L"V"));
        o.push_back(L2(L"Amplitúda ", L"Amplitude ") + fmtSI(P(1), L"V") + L", f = " + fmtSI(P(2), L"Hz"));
        if ((int)P(0) == 0) o.push_back(L2(L"Efektívna hodnota = ", L"RMS value = ") + fmtSI(std::fabs(P(1)) / std::sqrt(2.0), L"V"));
        o.push_back(L"I = " + fmtSI(cur, L"A"));
    }
    double scopeV() const override { return tv.size() > 1 ? tv[1] - tv[0] : 0; }
};

// ---------------------------------------------------------------- Prudovy zdroj
class CurrentSource : public Element {
public:
    CurrentSource() : Element(ET::CurrentSource) { addP("i", L"Prúd", L"A", 0.01); }
    void stampStep(Sim& s) override { s.stampI(nodes[0], nodes[1], P(0)); }
    void stepDone(Sim&) override { cur = P(0); }
    std::wstring valueStr() const override { return fmtSI(P(0), L"A"); }
    void draw(Gfx& g, const DrawCtx& c) override {
        float L = length(), m = L / 2;
        drawLeads(g, c, 2.0f);
        g.circle({ m, 0.0f }, 1.0f, T.element);
        g.line({ m - 0.55f, 0.0f }, { m + 0.35f, 0.0f }, T.element);
        g.fill({ {m + 0.6f, 0.0f}, {m + 0.15f, -0.3f}, {m + 0.15f, 0.3f} }, T.element);
        drawDots2(g, c);
        drawLabel2(g, c, 1.4f);
    }
};

// ---------------------------------------------------------------- Spinac
class Switch : public Element {
public:
    Switch() : Element(ET::Switch) { addChoice("on", L"Stav", { L"Vypnutý", L"Zapnutý" }, 0); }
    bool on() const { return P(0) > 0.5; }
    void stampLin(Sim& s) override { if (on()) s.stampG(nodes[0], nodes[1], 1.0 / RON); }
    void stepDone(Sim&) override { cur = on() ? (tv[0] - tv[1]) / RON : 0; }
    bool interactive() const override { return true; }
    void press(Sim& s) override { params[0].v = on() ? 0 : 1; s.markDirty(); }
    std::wstring valueStr() const override { return L""; }
    void draw(Gfx& g, const DrawCtx& c) override {
        float L = length(), m = L / 2;
        drawLeads(g, c, 2.0f);
        g.fillCircle({ m - 1.0f, 0.0f }, 0.16f, T.element);
        g.circle({ m + 1.0f, 0.0f }, 0.16f, T.element);
        if (on()) g.line({ m - 1.0f, 0.0f }, { m + 1.0f, -0.18f }, T.element, LW * 1.3f);
        else g.line({ m - 1.0f, 0.0f }, { m + 0.8f, -1.0f }, T.element, LW * 1.3f);
        drawDots2(g, c);
        drawLabel2(g, c, 1.15f);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        Element::infoLines(o);
        o.insert(o.begin() + 1, on() ? L2(L"Zapnutý (kliknutím vypnete)", L"On (click to switch off)") : L2(L"Vypnutý (kliknutím zapnete)", L"Off (click to switch on)"));
    }
};

// ---------------------------------------------------------------- Tlacidlo
class PushButton : public Element {
public:
    bool pressed = false;
    PushButton() : Element(ET::PushButton) { addChoice("nc", L"Typ kontaktu", { L"Spínací (NO)", L"Rozpínací (NC)" }, 0); }
    bool closed() const { return pressed != (P(0) > 0.5); }
    void stampLin(Sim& s) override { if (closed()) s.stampG(nodes[0], nodes[1], 1.0 / RON); }
    void stepDone(Sim&) override { cur = closed() ? (tv[0] - tv[1]) / RON : 0; }
    bool interactive() const override { return true; }
    void press(Sim& s) override { pressed = true; s.markDirty(); }
    void release(Sim& s) override { pressed = false; s.markDirty(); }
    void draw(Gfx& g, const DrawCtx& c) override {
        float L = length(), m = L / 2;
        drawLeads(g, c, 2.0f);
        g.fillCircle({ m - 1.0f, 0.0f }, 0.16f, T.element);
        g.fillCircle({ m + 1.0f, 0.0f }, 0.16f, T.element);
        float yb = closed() ? -0.2f : -0.75f;
        g.line({ m - 1.15f, yb }, { m + 1.15f, yb }, T.element, LW * 1.3f);
        g.line({ m, yb }, { m, yb - 0.6f }, T.element);
        g.line({ m - 0.45f, yb - 0.6f }, { m + 0.45f, yb - 0.6f }, pressed ? T.accent : T.element, LW * 1.8f);
        drawDots2(g, c);
        drawLabel2(g, c, 1.6f);
    }
};

// ---------------------------------------------------------------- Prepinac
class SPDT : public Element {
public:
    double ic = 0;
    SPDT() : Element(ET::SPDT) { addChoice("pos", L"Poloha", { L"A (hore)", L"B (dole)" }, 0); }
    int numTerm() const override { return 3; }
    Pt localPin(int i) const override { static const Pt p[3] = { {0,0},{4,-1},{4,1} }; return p[i]; }
    PtF leadInner(int i) const override { static const PtF p[3] = { {1.0f,0.0f},{3.0f,-1.0f},{3.0f,1.0f} }; return p[i]; }
    RectF localBounds() const override { return { -0.2f, -1.6f, 4.2f, 1.6f }; }
    int sel() const { return P(0) > 0.5 ? 1 : 0; }
    void stampLin(Sim& s) override { s.stampG(nodes[0], nodes[1 + sel()], 1.0 / RON); }
    void stepDone(Sim&) override { ic = (tv[0] - tv[1 + sel()]) / RON; cur = ic; }
    double termCur(int k) const override { return k == 0 ? ic : (k == 1 + sel() ? -ic : 0); }
    bool interactive() const override { return true; }
    void press(Sim& s) override { params[0].v = sel() ? 0 : 1; s.markDirty(); }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLocal(p1, rot, flip);
        drawPinLeads(g, c);
        g.fillCircle({ 1.0f, 0.0f }, 0.16f, T.element);
        g.circle({ 3.0f, -1.0f }, 0.16f, T.element);
        g.circle({ 3.0f, 1.0f }, 0.16f, T.element);
        g.line({ 1.0f, 0.0f }, { 2.85f, sel() ? 0.85f : -0.85f }, T.element, LW * 1.3f);
        if (!c.icon) {
            g.text({ 3.5f, -1.55f }, L"A", T.textDim, 0.45f, AL_C | AL_M);
            g.text({ 3.5f, 1.55f }, L"B", T.textDim, 0.45f, AL_C | AL_M);
        }
        drawDotsMulti(g, c);
        drawLabelAt(g, c, {}, 0);
    }
};

// ---------------------------------------------------------------- Poistka
class Fuse : public Element {
public:
    bool blown = false;
    double heat = 0;
    Fuse() : Element(ET::Fuse) {
        addP("imax", L"Menovitý prúd", L"A", 1);
        addP("r", L"Odpor", L"Ω", 0.05);
    }
    void reset() override { Element::reset(); blown = false; heat = 0; }
    void stampLin(Sim& s) override { if (!blown) s.stampG(nodes[0], nodes[1], 1.0 / std::max(P(1), 1e-6)); }
    void stepDone(Sim& s) override {
        cur = blown ? 0 : (tv[0] - tv[1]) / std::max(P(1), 1e-6);
        if (!blown) {
            double r = cur / std::max(P(0), 1e-9);
            heat += (r * r - 1) * s.dt;
            if (heat < 0) heat = 0;
            if (heat > 0.05) { blown = true; s.markDirty(); }
        }
    }
    bool interactive() const override { return blown; }
    void press(Sim& s) override { if (blown) { blown = false; heat = 0; s.markDirty(); } }
    std::wstring valueStr() const override { return fmtSI(P(0), L"A") + (blown ? L2(L"  PRERUŠENÁ", L"  BLOWN") : L""); }
    void draw(Gfx& g, const DrawCtx& c) override {
        float L = length(), m = L / 2;
        drawLeads(g, c, 2.4f);
        Color e = blown ? T.error : T.element;
        g.rect({ m - 1.2f, -0.38f }, { m + 1.2f, 0.38f }, e);
        if (blown) {
            g.line({ m - 1.2f, 0.0f }, { m - 0.25f, 0.0f }, e);
            g.line({ m + 0.25f, 0.0f }, { m + 1.2f, 0.0f }, e);
        } else {
            g.line({ m - 1.2f, 0.0f }, { m + 1.2f, 0.0f }, e, LW * 0.8f);
        }
        drawDots2(g, c);
        drawLabel2(g, c, 0.85f);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        Element::infoLines(o);
        if (blown) o.push_back(L2(L"Poistka je pretavená – kliknutím ju vymeníte.", L"The fuse has blown – click to replace it."));
    }
};

// ---------------------------------------------------------------- Dioda, LED, Zenerova dioda
class Diode : public Element {
public:
    double Is = 1e-14, nvt = VT, vcrit = 0.6, vz = 0, vlast = 0;
    static constexpr double ISZ = 5e-3;
    explicit Diode(ET t = ET::Diode) : Element(t) {
        if (t == ET::Diode) {
            addP("is", L"Saturačný prúd Is", L"A", 1e-14);
            addP("n", L"Emisný koeficient n", L"", 1);
        }
    }
    bool nonlinear() const override { return true; }
    virtual void calc() { Is = std::max(P(0), 1e-30); nvt = std::max(P(1), 0.1) * VT; vz = 0; }
    void refresh() override { calc(); vcrit = nvt * std::log(nvt / (std::sqrt(2.0) * Is)); }
    void reset() override { Element::reset(); vlast = 0; }
    virtual bool isOpen() const { return false; }
    double id(double v, double& g) const {
        double ex = sexp(v / nvt);
        double i = Is * (ex - 1), gd = Is * ex / nvt;
        if (vz > 0) {
            double ez = sexp(-(v + vz) / VT);
            i -= ISZ * ez;
            gd += ISZ * ez / VT;
        }
        g = gd + 1e-12;
        return i;
    }
    void stampNL(Sim& s) override {
        if (isOpen()) return;
        double v = s.V(nodes[0]) - s.V(nodes[1]);
        bool lim = false;
        if (v >= 0) v = pnjlim(v, vlast, nvt, vcrit, lim);
        else if (vz > 0) {
            double vcz = VT * std::log(VT / (std::sqrt(2.0) * ISZ));
            double w = -(v + vz), wo = -(vlast + vz);
            w = pnjlim(w, wo, VT, vcz, lim);
            v = -w - vz;
        }
        if (lim) s.nlConv = false;
        vlast = v;
        double g;
        double i = id(v, g);
        s.stampG(nodes[0], nodes[1], g);
        s.stampI(nodes[0], nodes[1], i - g * v);
    }
    void stepDone(Sim&) override {
        if (isOpen()) { cur = 0; return; }
        double g;
        cur = id(tv[0] - tv[1], g);
    }
    void drawDiode(Gfx& g, const DrawCtx& c, Color fillC) {
        float L = length(), m = L / 2;
        drawLeads(g, c, 1.2f);
        g.fill({ {m - 0.6f, -0.65f}, {m - 0.6f, 0.65f}, {m + 0.55f, 0.0f} }, fillC);
        g.poly({ {m - 0.6f, -0.65f}, {m - 0.6f, 0.65f}, {m + 0.55f, 0.0f} }, T.element, LW, true);
        g.line({ m + 0.6f, -0.65f }, { m + 0.6f, 0.65f }, T.element, LW * 1.3f);
        g.line({ m - 0.6f, 0.0f }, { m + 0.6f, 0.0f }, T.element, LW * 0.8f);
    }
    void draw(Gfx& g, const DrawCtx& c) override {
        drawDiode(g, c, T.element);
        drawDots2(g, c);
        drawLabel2(g, c, 0.95f);
    }
};

class LED : public Diode {
public:
    bool burned = false;
    double heat = 0;
    LED() : Diode(ET::LED) {
        addChoice("color", L"Farba", { L"Červená", L"Zelená", L"Žltá", L"Modrá", L"Biela", L"Oranžová" }, 0);
        addP("vf", L"Prahové napätie Uf", L"V", 1.8);
        addP("imax", L"Menovitý prúd", L"A", 0.02);
        addChoice("burn", L"Môže zhorieť", { L"Nie", L"Áno" }, 1);
    }
    void calc() override {
        nvt = 2 * VT;
        double vf = std::clamp(P(1), 0.3, 10.0), im = std::max(P(2), 1e-6);
        Is = im / (std::exp(vf / nvt) - 1);
        vz = 0;
    }
    void onParam(const std::string& k) override {
        static const double vf[] = { 1.8, 2.2, 2.0, 3.1, 3.1, 2.0 };
        if (k == "color") params[1].v = vf[std::clamp((int)P(0), 0, 5)];
    }
    bool isOpen() const override { return burned; }
    void reset() override { Diode::reset(); burned = false; heat = 0; }
    void stepDone(Sim& s) override {
        Diode::stepDone(s);
        if (!burned && P(3) > 0.5) {
            double r = cur / std::max(P(2), 1e-9);
            heat += (r * r - 4) * s.dt;
            if (heat < 0) heat = 0;
            if (heat > 0.05) burned = true;
        }
    }
    bool interactive() const override { return burned; }
    void press(Sim&) override { burned = false; heat = 0; }
    Color ledColor() const {
        static const uint32_t col[] = { 0xff3b30, 0x30d158, 0xffd60a, 0x0a84ff, 0xf2f2f7, 0xff9500 };
        return rgb(col[std::clamp((int)P(0), 0, 5)]);
    }
    std::wstring valueStr() const override { return burned ? L2(L"ZHORENÁ", L"BURNT OUT") : L""; }
    void draw(Gfx& g, const DrawCtx& c) override {
        float L = length(), m = L / 2;
        Color lc = ledColor();
        double br = std::clamp(cur / std::max(P(2), 1e-9), 0.0, 1.5);
        g.setLine(p1, p2);
        if (!burned && br > 0.005 && !c.icon) {
            float a = (float)std::min(br, 1.0);
            g.fillCircle({ m, 0.0f }, 1.0f + 1.2f * a, withA(lc, 0.16f * a));
            g.fillCircle({ m, 0.0f }, 1.0f, withA(lc, 0.35f + 0.4f * a));
        }
        drawDiode(g, c, burned ? rgb(0x333333) : mixC(T.element, lc, c.icon ? 0.8f : 0.35f + 0.65f * (float)std::min(br * 3, 1.0)));
        // sipky vyzarovania
        for (int i = 0; i < 2; i++) {
            float x = m - 0.15f + i * 0.55f;
            PtF a = { x, -0.85f }, b = { x + 0.45f, -1.35f };
            g.line(a, b, T.element, LW * 0.8f);
            g.fill({ b, {b.x - 0.3f, b.y + 0.05f}, {b.x - 0.05f, b.y + 0.3f} }, T.element);
        }
        if (burned) {
            g.line({ m - 0.8f, -0.8f }, { m + 0.8f, 0.8f }, T.error, LW * 1.4f);
            g.line({ m - 0.8f, 0.8f }, { m + 0.8f, -0.8f }, T.error, LW * 1.4f);
        }
        drawDots2(g, c);
        drawLabel2(g, c, 1.85f);   // mimo sipiek vyzarovania
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        Element::infoLines(o);
        wchar_t b[64]; swprintf(b, 64, L2(L"Jas: %.0f %%", L"Brightness: %.0f %%"), 100 * std::clamp(cur / std::max(P(2), 1e-9), 0.0, 9.99));
        o.push_back(b);
        if (burned) o.push_back(L2(L"LED zhorela (nadprúd) – kliknutím ju vymeníte.", L"The LED burnt out (overcurrent) – click to replace it."));
    }
};

class Zener : public Diode {
public:
    Zener() : Diode(ET::Zener) { addP("vz", L"Zenerovo napätie", L"V", 5.1); }
    void calc() override { Is = 1e-14; nvt = VT; vz = std::max(P(0), 1.0); }
    std::wstring valueStr() const override { return fmtSI(P(0), L"V"); }
    void draw(Gfx& g, const DrawCtx& c) override {
        float m = length() / 2;
        drawDiode(g, c, T.element);
        g.line({ m + 0.6f, -0.65f }, { m + 0.95f, -0.85f }, T.element, LW * 1.3f);
        g.line({ m + 0.6f, 0.65f }, { m + 0.25f, 0.85f }, T.element, LW * 1.3f);
        drawDots2(g, c);
        drawLabel2(g, c, 1.1f);
    }
};

// ---------------------------------------------------------------- Bipolarny tranzistor
class BJT : public Element {
public:
    int pol;
    double vbeL = 0, vbcL = 0, ib = 0, ic = 0, ie = 0, Is = 1e-14, vcrit = 0.6;
    explicit BJT(ET t) : Element(t), pol(t == ET::NPN ? 1 : -1) {
        addP("beta", L"Prúdové zosilnenie β (h21E)", L"", 100);
        addP("is", L"Saturačný prúd Is", L"A", 1e-14);
        addP("br", L"Inverzné zosilnenie βR", L"", 1);
    }
    int numTerm() const override { return 3; }
    Pt localPin(int i) const override { static const Pt p[3] = { {0,0},{3,-2},{3,2} }; return p[i]; }
    PtF leadInner(int i) const override { static const PtF p[3] = { {1.5f,0.0f},{3.0f,-1.3f},{3.0f,1.3f} }; return p[i]; }
    RectF localBounds() const override { return { -0.1f, -2.0f, 3.9f, 2.0f }; }
    bool nonlinear() const override { return true; }
    void refresh() override { Is = std::max(P(1), 1e-30); vcrit = VT * std::log(VT / (std::sqrt(2.0) * Is)); }
    void reset() override { Element::reset(); vbeL = vbcL = 0; ib = ic = ie = 0; }
    void stampNL(Sim& s) override {
        double vb = s.V(nodes[0]), vc = s.V(nodes[1]), ve = s.V(nodes[2]);
        double vbe = pol * (vb - ve), vbc = pol * (vb - vc);
        bool lim = false;
        vbe = pnjlim(vbe, vbeL, VT, vcrit, lim);
        vbc = pnjlim(vbc, vbcL, VT, vcrit, lim);
        if (lim) s.nlConv = false;
        vbeL = vbe; vbcL = vbc;
        double bf = std::max(P(0), 1e-3), br = std::max(P(2), 1e-3);
        double ef = sexp(vbe / VT), er = sexp(vbc / VT);
        double If = Is * (ef - 1), Ir = Is * (er - 1);
        double gf = Is * ef / VT + 1e-12, gr = Is * er / VT + 1e-12;
        double icm = If - Ir * (1 + 1 / br), ibm = If / bf + Ir / br;
        double dcE = gf, dcC = -gr * (1 + 1 / br), dbE = gf / bf, dbC = gr / br;
        double J[9];
        J[0] = dbE + dbC; J[1] = -dbC; J[2] = -dbE;
        J[3] = dcE + dcC; J[4] = -dcC; J[5] = -dcE;
        J[6] = -(J[0] + J[3]); J[7] = -(J[1] + J[4]); J[8] = -(J[2] + J[5]);
        double Cb = pol * (ibm - dbE * vbe - dbC * vbc);
        double Cc = pol * (icm - dcE * vbe - dcC * vbc);
        double C3[3] = { Cb, Cc, -(Cb + Cc) };
        s.stampJac(nodes.data(), 3, J, C3);
    }
    void stepDone(Sim&) override {
        double vbe = pol * (tv[0] - tv[2]), vbc = pol * (tv[0] - tv[1]);
        double bf = std::max(P(0), 1e-3), br = std::max(P(2), 1e-3);
        double If = Is * (sexp(vbe / VT) - 1), Ir = Is * (sexp(vbc / VT) - 1);
        ic = pol * (If - Ir * (1 + 1 / br));
        ib = pol * (If / bf + Ir / br);
        ie = -(ic + ib);
        cur = ic;
    }
    double termCur(int k) const override { return k == 0 ? ib : k == 1 ? ic : ie; }
    double scopeV() const override { return tv.size() > 2 ? tv[1] - tv[2] : 0; }
    double scopeI() const override { return ic; }
    std::wstring valueStr() const override { wchar_t b[32]; swprintf(b, 32, L"β = %.0f", P(0)); return b; }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLocal(p1, rot, flip);
        g.circle({ 2.25f, 0.0f }, 1.55f, withA(T.element, 0.55f), LW * 0.8f);
        g.line({ 0.0f, 0.0f }, { 1.5f, 0.0f }, vcol(c, 0));
        g.line({ 1.5f, -0.95f }, { 1.5f, 0.95f }, T.element, LW * 2.2f);
        g.line({ 1.5f, -0.45f }, { 3.0f, -1.3f }, vcol(c, 1));
        g.line({ 3.0f, -1.3f }, { 3.0f, -2.0f }, vcol(c, 1));
        g.line({ 1.5f, 0.45f }, { 3.0f, 1.3f }, vcol(c, 2));
        g.line({ 3.0f, 1.3f }, { 3.0f, 2.0f }, vcol(c, 2));
        // sipka emitora
        PtF a = { 1.5f, 0.45f }, b = { 3.0f, 1.3f };
        PtF tip = pol > 0 ? lerpF(a, b, 0.85f) : lerpF(a, b, 0.25f);
        PtF dir = pol > 0 ? (b - a) : (a - b);
        float l = std::sqrt(dir.x * dir.x + dir.y * dir.y);
        dir = dir * (1.0f / l);
        PtF n = { -dir.y, dir.x };
        PtF base = tip - dir * 0.5f;
        g.fill({ tip, base + n * 0.25f, base - n * 0.25f }, T.element);
        drawDotsMulti(g, c);
        if (!c.icon && c.showValues) {
            g.text({ 3.4f, -1.9f }, L"C", T.textDim, 0.42f, AL_L | AL_M);
            g.text({ 3.4f, 1.9f }, L"E", T.textDim, 0.42f, AL_L | AL_M);
            g.text({ 0.3f, -0.45f }, L"B", T.textDim, 0.42f, AL_C | AL_M);
        }
        drawLabelAt(g, c, {}, 0);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        o.push_back(title());
        if (tv.size() < 3) return;
        double vbe = tv[0] - tv[2], vce = tv[1] - tv[2], vbc = tv[0] - tv[1];
        o.push_back(L"Ic = " + fmtSI(ic, L"A") + L",  Ib = " + fmtSI(ib, L"A"));
        o.push_back(L"Ube = " + fmtSI(vbe, L"V") + L",  Uce = " + fmtSI(vce, L"V"));
        const wchar_t* mode;
        double fe = pol * vbe, fc = pol * vbc;
        if (fe > 0.5 && fc > 0.4) mode = L2(L"saturácia", L"saturation");
        else if (fe > 0.5) mode = L2(L"aktívny režim", L"active mode");
        else if (fc > 0.5) mode = L2(L"inverzný režim", L"reverse mode");
        else mode = L2(L"zatvorený", L"cut-off");
        o.push_back(std::wstring(L2(L"Režim: ", L"Mode: ")) + mode);
        o.push_back(L"P = " + fmtSI(power(), L"W"));
    }
};

// ---------------------------------------------------------------- MOSFET
class MOSFET : public Element {
public:
    int pol;
    double vgsL = 0, vdsL = 0, idD = 0;
    explicit MOSFET(ET t) : Element(t), pol(t == ET::NMOS ? 1 : -1) {
        addP("vt", L"Prahové napätie |Uth|", L"V", 1.5);
        addP("k", L"Strmosť K", L"A/V²", 0.05);
        addP("lambda", L"Modulácia dĺžky kanála λ", L"1/V", 0.01);
    }
    int numTerm() const override { return 3; }
    Pt localPin(int i) const override { static const Pt p[3] = { {0,0},{3,-2},{3,2} }; return p[i]; }
    PtF leadInner(int i) const override { static const PtF p[3] = { {1.3f,0.0f},{3.0f,-0.75f},{3.0f,0.75f} }; return p[i]; }
    RectF localBounds() const override { return { -0.1f, -2.0f, 3.5f, 2.0f }; }
    bool nonlinear() const override { return true; }
    void reset() override { Element::reset(); vgsL = vdsL = 0; idD = 0; }
    void calcId(double vgs, double vds, double& id, double& gm, double& gds) const {
        double vt = std::fabs(P(0)), K = std::max(P(1), 1e-12), lam = std::max(P(2), 0.0);
        double vov = vgs - vt;
        if (vov <= 0) { id = 0; gm = 0; gds = 0; }
        else if (vds < vov) {
            double f = 1 + lam * vds;
            double q = vov * vds - vds * vds / 2;
            id = K * q * f; gm = K * vds * f; gds = K * (vov - vds) * f + K * q * lam;
        } else {
            double f = 1 + lam * vds;
            id = K / 2 * vov * vov * f; gm = K * vov * f; gds = K / 2 * vov * vov * lam;
        }
        gds += 1e-9;
    }
    void stampNL(Sim& s) override {
        double vg = s.V(nodes[0]), vd = s.V(nodes[1]), vs = s.V(nodes[2]);
        int dN = nodes[1], sN = nodes[2];
        double vgs = pol * (vg - vs), vds = pol * (vd - vs);
        if (vds < 0) { std::swap(dN, sN); vds = -vds; vgs = pol * (vg - vd); }
        if (std::fabs(vgs - vgsL) > 1.0) { vgs = vgsL + (vgs > vgsL ? 1.0 : -1.0); s.nlConv = false; }
        if (std::fabs(vds - vdsL) > 3.0) { vds = std::max(0.0, vdsL + (vds > vdsL ? 3.0 : -3.0)); s.nlConv = false; }
        vgsL = vgs; vdsL = vds;
        double id, gm, gds;
        calcId(vgs, vds, id, gm, gds);
        double J[9] = { 0, 0, 0, gm, gds, -(gm + gds), -gm, -gds, gm + gds };
        double Cd = pol * (id - gm * vgs - gds * vds);
        double C3[3] = { 0, Cd, -Cd };
        int nd[3] = { nodes[0], dN, sN };
        s.stampJac(nd, 3, J, C3);
    }
    void stepDone(Sim&) override {
        double vgs = pol * (tv[0] - tv[2]), vds = pol * (tv[1] - tv[2]);
        bool sw = false;
        if (vds < 0) { sw = true; vds = -vds; vgs = pol * (tv[0] - tv[1]); }
        double id, gm, gds;
        calcId(vgs, vds, id, gm, gds);
        idD = sw ? -pol * id : pol * id;
        cur = idD;
    }
    double termCur(int k) const override { return k == 0 ? 0 : k == 1 ? idD : -idD; }
    double scopeV() const override { return tv.size() > 2 ? tv[1] - tv[2] : 0; }
    double scopeI() const override { return idD; }
    std::wstring valueStr() const override { return L"Uth = " + fmtSI(P(0), L"V"); }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLocal(p1, rot, flip);
        g.line({ 0.0f, 0.0f }, { 1.3f, 0.0f }, vcol(c, 0));
        g.line({ 1.3f, -1.0f }, { 1.3f, 1.0f }, T.element, LW * 1.3f);
        g.line({ 1.8f, -1.05f }, { 1.8f, -0.45f }, T.element, LW * 1.5f);
        g.line({ 1.8f, -0.3f }, { 1.8f, 0.3f }, T.element, LW * 1.5f);
        g.line({ 1.8f, 0.45f }, { 1.8f, 1.05f }, T.element, LW * 1.5f);
        g.poly({ {1.8f, -0.75f}, {3.0f, -0.75f}, {3.0f, -2.0f} }, vcol(c, 1));
        g.poly({ {1.8f, 0.75f}, {3.0f, 0.75f}, {3.0f, 2.0f} }, vcol(c, 2));
        g.line({ 1.8f, 0.0f }, { 3.0f, 0.0f }, T.element);
        g.line({ 3.0f, 0.0f }, { 3.0f, 0.75f }, T.element);
        if (pol > 0) g.fill({ {1.85f, 0.0f}, {2.35f, -0.25f}, {2.35f, 0.25f} }, T.element);
        else g.fill({ {2.6f, 0.0f}, {2.1f, -0.25f}, {2.1f, 0.25f} }, T.element);
        drawDotsMulti(g, c);
        if (!c.icon && c.showValues) {
            g.text({ 3.4f, -1.9f }, L"D", T.textDim, 0.42f, AL_L | AL_M);
            g.text({ 3.4f, 1.9f }, L"S", T.textDim, 0.42f, AL_L | AL_M);
            g.text({ 0.3f, -0.45f }, L"G", T.textDim, 0.42f, AL_C | AL_M);
        }
        drawLabelAt(g, c, {}, 0);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        o.push_back(title());
        if (tv.size() < 3) return;
        o.push_back(L"Id = " + fmtSI(idD, L"A"));
        o.push_back(L"Ugs = " + fmtSI(tv[0] - tv[2], L"V") + L",  Uds = " + fmtSI(tv[1] - tv[2], L"V"));
        double vgs = pol * (tv[0] - tv[2]), vds = std::fabs(tv[1] - tv[2]);
        double vov = vgs - std::fabs(P(0));
        o.push_back(vov <= 0 ? L2(L"Režim: zatvorený", L"Mode: cut-off") : (vds < vov ? L2(L"Režim: odporový (lineárny)", L"Mode: ohmic (linear)") : L2(L"Režim: saturácia", L"Mode: saturation")));
        o.push_back(L"P = " + fmtSI(power(), L"W"));
    }
};

// ---------------------------------------------------------------- Operacny zosilnovac
class OpAmp : public Element {
public:
    OpAmp() : Element(ET::OpAmp) {
        addP("a", L"Zosilnenie naprázdno A", L"", 1e5);
        addP("vmax", L"Max. výstupné napätie", L"V", 15);
        addP("vmin", L"Min. výstupné napätie", L"V", -15);
    }
    int numTerm() const override { return 3; }
    Pt localPin(int i) const override { static const Pt p[3] = { {0,-1},{0,1},{5,0} }; return p[i]; }
    PtF leadInner(int i) const override { static const PtF p[3] = { {1.0f,-1.0f},{1.0f,1.0f},{4.4f,0.0f} }; return p[i]; }
    RectF localBounds() const override { return { -0.1f, -2.2f, 5.1f, 2.2f }; }
    int numVS() const override { return 1; }
    bool nonlinear() const override { return true; }
    void stampLin(Sim& s) override {
        int r = s.vsRow(vsBase);
        s.addA(nodes[2] - 1, r, 1);
        s.addA(r, nodes[2] - 1, 1);
    }
    void stampNL(Sim& s) override {
        int r = s.vsRow(vsBase);
        double vd = s.V(nodes[1]) - s.V(nodes[0]);
        double vmax = P(1), vmin = std::min(P(2), vmax - 1e-3);
        double half = (vmax - vmin) / 2, mid = (vmax + vmin) / 2;
        double A = std::max(P(0), 1.0);
        double th = std::tanh(A * vd / half);
        double f = mid + half * th;
        double gg = A * (1 - th * th);
        s.addA(r, nodes[1] - 1, -gg);
        s.addA(r, nodes[0] - 1, gg);
        s.addB(r, f - gg * vd);
    }
    void stepDone(Sim& s) override { cur = s.I(vsBase); }
    double termCur(int k) const override { return k == 2 ? cur : 0; }
    double scopeV() const override { return tv.size() > 2 ? tv[2] : 0; }
    double power() const override { return 0; }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLocal(p1, rot, flip);
        drawPinLeads(g, c);
        g.fill({ {1.0f, -2.1f}, {1.0f, 2.1f}, {4.4f, 0.0f} }, withA(T.element, 0.06f));
        g.poly({ {1.0f, -2.1f}, {1.0f, 2.1f}, {4.4f, 0.0f} }, T.element, LW, true);
        g.line({ 1.3f, -1.0f }, { 1.85f, -1.0f }, T.element);
        g.line({ 1.3f, 1.0f }, { 1.85f, 1.0f }, T.element);
        g.line({ 1.575f, 0.72f }, { 1.575f, 1.28f }, T.element);
        drawDotsMulti(g, c);
        drawLabelAt(g, c, {}, 0);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        o.push_back(title());
        if (tv.size() < 3) return;
        o.push_back(L"U+ = " + fmtSI(tv[1], L"V") + L",  U− = " + fmtSI(tv[0], L"V"));
        o.push_back(L2(L"Uvýst = ", L"Uout = ") + fmtSI(tv[2], L"V"));
        o.push_back(L2(L"Ivýst = ", L"Iout = ") + fmtSI(-cur, L"A"));
    }
};

// ---------------------------------------------------------------- Casovac 555
class Timer555 : public Element {
public:
    bool q = false;
    double ic[8] = {};
    enum { P_VCC, P_GND, P_TRIG, P_THR, P_DIS, P_OUT, P_RST, P_CTRL };
    Timer555() : Element(ET::Timer555) {}
    int numTerm() const override { return 8; }
    Pt localPin(int i) const override {
        static const Pt p[8] = { {5,-4},{3,4},{0,2},{0,0},{0,-2},{7,-1},{2,-4},{7,1} };
        return p[i];
    }
    PtF leadInner(int i) const override {
        static const PtF p[8] = { {5.0f,-3.0f},{3.0f,3.0f},{1.0f,2.0f},{1.0f,0.0f},{1.0f,-2.0f},{6.0f,-1.0f},{2.0f,-3.0f},{6.0f,1.0f} };
        return p[i];
    }
    RectF localBounds() const override { return { -0.1f, -4.0f, 7.1f, 4.0f }; }
    int numInternal() const override { return 2; }   // 1/3 delica, vystupny zdroj
    int numVS() const override { return 1; }
    void reset() override { Element::reset(); q = false; std::fill(ic, ic + 8, 0.0); }
    void stampLin(Sim& s) override {
        int nx = nodes[8], ny = nodes[9];
        s.stampG(nodes[P_VCC], nodes[P_CTRL], 1.0 / 5000);
        s.stampG(nodes[P_CTRL], nx, 1.0 / 5000);
        s.stampG(nx, nodes[P_GND], 1.0 / 5000);
        s.stampG(nodes[P_RST], nodes[P_VCC], 1.0 / 100000);
        s.stampVSMat(ny, nodes[P_GND], vsBase);
        s.stampG(ny, nodes[P_OUT], 1.0 / 10);
        if (!q) s.stampG(nodes[P_DIS], nodes[P_GND], 1.0 / 10);
    }
    void stampStep(Sim& s) override {
        double vcc = std::max(0.0, s.V(nodes[P_VCC]) - s.V(nodes[P_GND]));
        s.stampVSRhs(vsBase, q ? vcc : 0.0);
    }
    void stepDone(Sim& s) override {
        double g0 = tv[P_GND];
        double vctrl = tv[P_CTRL] - g0;
        bool trig = (tv[P_TRIG] - g0) < vctrl / 2;
        bool thr = (tv[P_THR] - g0) > vctrl;
        bool rst = (tv[P_RST] - g0) < 0.7;
        bool nq = q;
        if (rst) nq = false;
        else if (trig) nq = true;
        else if (thr) nq = false;
        double vx = s.V(nodes[8]), vy = s.V(nodes[9]);
        ic[P_VCC] = (tv[P_VCC] - tv[P_CTRL]) / 5000 + (tv[P_VCC] - tv[P_RST]) / 100000;
        ic[P_RST] = (tv[P_RST] - tv[P_VCC]) / 100000;
        ic[P_CTRL] = (tv[P_CTRL] - tv[P_VCC]) / 5000 + (tv[P_CTRL] - vx) / 5000;
        ic[P_OUT] = (tv[P_OUT] - vy) / 10;
        ic[P_DIS] = q ? 0 : (tv[P_DIS] - tv[P_GND]) / 10;
        ic[P_TRIG] = ic[P_THR] = 0;
        ic[P_GND] = -(ic[P_VCC] + ic[P_RST] + ic[P_CTRL] + ic[P_OUT] + ic[P_DIS]);
        cur = ic[P_OUT];
        if (nq != q) { q = nq; s.markDirty(); }
    }
    double termCur(int k) const override { return ic[k]; }
    double scopeV() const override { return tv.size() > 5 ? tv[P_OUT] - tv[P_GND] : 0; }
    double scopeI() const override { return -ic[P_OUT]; }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLocal(p1, rot, flip);
        drawPinLeads(g, c);
        g.fillRect({ 1.0f, -3.0f }, { 6.0f, 3.0f }, withA(T.element, 0.06f));
        g.rect({ 1.0f, -3.0f }, { 6.0f, 3.0f }, T.element);
        if (!c.icon) {
            Color d = T.textDim;
            float s = 0.42f;
            g.text({ 1.2f, -2.0f }, L"DIS", d, s, AL_L | AL_M);
            g.text({ 1.2f, 0.0f }, L"THR", d, s, AL_L | AL_M);
            g.text({ 1.2f, 2.0f }, L"TRIG", d, s, AL_L | AL_M);
            g.text({ 5.0f, -2.85f }, L"VCC", d, s, AL_C | AL_T);
            g.text({ 2.0f, -2.85f }, L"RST", d, s, AL_C | AL_T);
            g.text({ 3.0f, 2.85f }, L"GND", d, s, AL_C | AL_B);
            g.text({ 5.8f, -1.0f }, L"OUT", d, s, AL_R | AL_M);
            g.text({ 5.8f, 1.0f }, L"CTRL", d, s, AL_R | AL_M);
            bool nm = c.showValues && !name.empty();
            g.text({ 3.5f, nm ? -0.3f : 0.0f }, L"555", T.text, 0.75f, AL_C | AL_M, true);
            if (nm) g.textW(xformF({ 3.5f, 0.55f }), name, T.textDim, 0.5f, AL_C | AL_M, true);
        }
        drawDotsMulti(g, c);
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        o.push_back(title());
        if (tv.size() < 8) return;
        o.push_back(std::wstring(L2(L"Výstup: ", L"Output: ")) + (q ? L"H (1)" : L"L (0)") + L",  " + fmtSI(tv[P_OUT] - tv[P_GND], L"V"));
        o.push_back(L"THR = " + fmtSI(tv[P_THR] - tv[P_GND], L"V") + L",  TRIG = " + fmtSI(tv[P_TRIG] - tv[P_GND], L"V"));
        o.push_back(L2(L"Prahy: ", L"Thresholds: ") + fmtSI((tv[P_CTRL] - tv[P_GND]) / 2, L"V") + L" / " + fmtSI(tv[P_CTRL] - tv[P_GND], L"V"));
    }
};

// ---------------------------------------------------------------- Cislicova logika
class LogicBase : public Element {
public:
    int nin = 0, nout = 1, pVH = 0;
    std::vector<char> outS;
    std::vector<double> iout;
    explicit LogicBase(ET t) : Element(t) {}
    void initLogic(int ni, int no) { nin = ni; nout = no; outS.assign(no, 0); iout.assign(no, 0.0); }
    double vh() const { return P(pVH); }
    int numTerm() const override { return nin + nout; }
    int numInternal() const override { return nout; }
    int numVS() const override { return nout; }
    void stampLin(Sim& s) override {
        for (int j = 0; j < nout; j++) {
            int in = nodes[numTerm() + j];
            s.stampVSMat(in, 0, vsBase + j);
            s.stampG(in, nodes[nin + j], 1.0 / ROUT_LOGIC);
        }
    }
    void stampStep(Sim& s) override {
        for (int j = 0; j < nout; j++) s.stampVSRhs(vsBase + j, outS[j] ? vh() : 0.0);
    }
    void stepDone(Sim& s) override {
        std::vector<char> in(nin);
        for (int k = 0; k < nin; k++) in[k] = tv[k] > vh() * 0.5;
        for (int j = 0; j < nout; j++) iout[j] = (tv[nin + j] - s.V(nodes[numTerm() + j])) / ROUT_LOGIC;
        evaluate(in, s.t + s.dt);
        cur = nout > 0 ? iout[0] : 0;
    }
    double termCur(int k) const override { return k < nin ? 0 : iout[k - nin]; }
    virtual void evaluate(const std::vector<char>& in, double t) = 0;
    virtual void resetState() {}
    void reset() override {
        Element::reset();
        std::fill(iout.begin(), iout.end(), 0.0);
        resetState();
        std::vector<char> z(nin, 0);
        evaluate(z, 0);
    }
    double scopeV() const override { return (int)tv.size() > nin ? tv[nin] : 0; }
    void infoLines(std::vector<std::wstring>& o) const override {
        o.push_back(title());
        std::wstring s = L2(L"Vstupy: ", L"Inputs: ");
        for (int k = 0; k < nin && k < (int)tv.size(); k++) s += (tv[k] > vh() * 0.5) ? L"1 " : L"0 ";
        if (nin) o.push_back(s);
        s = L2(L"Výstupy: ", L"Outputs: ");
        for (int j = 0; j < nout; j++) s += outS[j] ? L"1 " : L"0 ";
        o.push_back(s);
    }
};

class Gate : public LogicBase {
public:
    explicit Gate(ET t) : LogicBase(t) {
        if (t != ET::NOT) addChoice("inputs", L"Počet vstupov", { L"2", L"3", L"4" }, 0);
        pVH = addP("vh", L"Napätie log. 1", L"V", 5);
    }
    void refresh() override { initLogic(type == ET::NOT ? 1 : 2 + std::clamp((int)P(0), 0, 2), 1); }
    float half() const { return type == ET::NOT ? 1.2f : (nin == 4 ? 2.6f : 1.6f); }
    float outX() const { return type == ET::NOT ? 4.0f : 5.0f; }
    int inY(int k) const {
        static const int y1[] = { 0 }, y2[] = { -1, 1 }, y3[] = { -1, 0, 1 }, y4[] = { -2, -1, 1, 2 };
        switch (nin) { case 1: return y1[k]; case 2: return y2[k]; case 3: return y3[k]; default: return y4[k]; }
    }
    bool inverted() const { return type == ET::NOT || type == ET::NAND || type == ET::NOR; }
    bool orShape() const { return type == ET::OR || type == ET::NOR || type == ET::XOR; }
    Pt localPin(int i) const override { if (i < nin) return { 0, inY(i) }; return { (int)outX(), 0 }; }
    float backX(float y) const {
        if (g_symIEC || !orShape()) return 1.0f;
        float h = half();
        float t = (y + h) / (2 * h);
        return 1.0f + 1.8f * t * (1 - t);
    }
    float bodyRight() const {
        if (type == ET::NOT) return g_symIEC ? 3.2f : 3.4f;
        if (g_symIEC) return 4.0f;
        return orShape() ? 4.2f : 4.0f;
    }
    PtF leadInner(int i) const override {
        if (i < nin) return { backX((float)inY(i)), (float)inY(i) };
        return { bodyRight() + (inverted() ? 0.4f : 0.0f), 0.0f };
    }
    RectF localBounds() const override { float h = half(); return { -0.1f, -h - 0.1f, outX() + 0.1f, h + 0.1f }; }
    void evaluate(const std::vector<char>& in, double) override {
        bool r = false;
        int cnt = 0;
        for (char v : in) cnt += v ? 1 : 0;
        switch (type) {
        case ET::AND: case ET::NAND: r = cnt == nin; break;
        case ET::OR: case ET::NOR: r = cnt > 0; break;
        case ET::XOR: r = (cnt & 1) != 0; break;
        case ET::NOT: r = cnt > 0; break;
        default: break;
        }
        if (inverted()) r = !r;
        outS[0] = r;
    }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLocal(p1, rot, flip);
        drawPinLeads(g, c);
        float h = half(), br = bodyRight();
        Color fc = withA(T.element, 0.06f);
        if (g_symIEC) {
            g.fillRect({ 1.0f, -h }, { br, h }, fc);
            g.rect({ 1.0f, -h }, { br, h }, T.element);
            const wchar_t* sym = L"&";
            if (orShape()) sym = type == ET::XOR ? L"=1" : L"≥1";
            if (type == ET::NOT) sym = L"1";
            if (!c.icon) g.text({ (1.0f + br) / 2, -h + 0.55f }, sym, T.text, 0.7f, AL_C | AL_M, true);
        } else if (type == ET::NOT) {
            g.fill({ {1.0f, -h}, {1.0f, h}, {br, 0.0f} }, fc);
            g.poly({ {1.0f, -h}, {1.0f, h}, {br, 0.0f} }, T.element, LW, true);
        } else if (!orShape()) {
            std::vector<PtF> p;
            float cx = std::max(1.0f, 4.0f - h);
            p.push_back({ 1.0f, h });
            p.push_back({ 1.0f, -h });
            p.push_back({ cx, -h });
            for (int i = 1; i <= 16; i++) {
                float a = (float)(-PI / 2 + PI * i / 16);
                p.push_back({ cx + h * std::cos(a) * (4.0f - cx) / h, h * std::sin(a) });
            }
            g.fill(p, fc);
            g.polyV(p, T.element, LW, true);
        } else {
            std::vector<PtF> p;
            Gfx::bezier2({ 1.0f, -h }, { 2.9f, -h }, { 4.2f, 0.0f }, p, 12);
            Gfx::bezier2({ 4.2f, 0.0f }, { 2.9f, h }, { 1.0f, h }, p, 12);
            Gfx::bezier2({ 1.0f, h }, { 1.9f, 0.0f }, { 1.0f, -h }, p, 12);
            g.fill(p, fc);
            g.polyV(p, T.element, LW, true);
            if (type == ET::XOR) {
                std::vector<PtF> q;
                Gfx::bezier2({ 0.6f, h }, { 1.5f, 0.0f }, { 0.6f, -h }, q, 12);
                g.polyV(q, T.element);
            }
        }
        if (inverted()) g.circle({ br + 0.2f, 0.0f }, 0.2f, T.element);
        drawDotsMulti(g, c);
    }
};

class FlipFlop : public LogicBase {
public:
    bool q = false, clkPrev = false;
    explicit FlipFlop(ET t) : LogicBase(t) { pVH = addP("vh", L"Napätie log. 1", L"V", 5); }
    void refresh() override { initLogic(type == ET::DFF ? 2 : 3, 2); }
    Pt localPin(int i) const override {
        if (type == ET::DFF) { static const Pt p[4] = { {0,-1},{0,1},{5,-1},{5,1} }; return p[i]; }
        static const Pt p[5] = { {0,-1},{0,0},{0,1},{5,-1},{5,1} };
        return p[i];
    }
    PtF leadInner(int i) const override { Pt p = localPin(i); return { p.x == 0 ? 1.0f : 4.0f, (float)p.y }; }
    RectF localBounds() const override { return { -0.1f, -2.1f, 5.1f, 2.1f }; }
    void resetState() override { q = false; clkPrev = false; }
    void evaluate(const std::vector<char>& in, double) override {
        bool clk = type == ET::DFF ? in[1] : in[1];
        if (clk && !clkPrev) {
            if (type == ET::DFF) q = in[0];
            else {
                bool j = in[0], k = in[2];
                if (j && k) q = !q;
                else if (j) q = true;
                else if (k) q = false;
            }
        }
        clkPrev = clk;
        outS[0] = q;
        outS[1] = !q;
    }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLocal(p1, rot, flip);
        drawPinLeads(g, c);
        g.fillRect({ 1.0f, -2.0f }, { 4.0f, 2.0f }, withA(T.element, 0.06f));
        g.rect({ 1.0f, -2.0f }, { 4.0f, 2.0f }, T.element);
        float cy = type == ET::DFF ? 1.0f : 0.0f;
        g.poly({ {1.0f, cy - 0.3f}, {1.4f, cy}, {1.0f, cy + 0.3f} }, T.element);
        if (!c.icon) {
            float s = 0.5f;
            if (type == ET::DFF) g.text({ 1.25f, -1.0f }, L"D", T.text, s, AL_L | AL_M, true);
            else {
                g.text({ 1.25f, -1.0f }, L"J", T.text, s, AL_L | AL_M, true);
                g.text({ 1.25f, 1.0f }, L"K", T.text, s, AL_L | AL_M, true);
            }
            g.text({ 3.8f, -1.0f }, L"Q", T.text, s, AL_R | AL_M, true);
            g.text({ 3.8f, 1.0f }, L"Q̅", T.text, s, AL_R | AL_M, true);
        }
        drawDotsMulti(g, c);
        drawLabelAt(g, c, {}, 0);
    }
};

class LogicIn : public LogicBase {
public:
    explicit LogicIn(ET t) : LogicBase(t) {
        if (t == ET::Clock) addP("freq", L"Frekvencia", L"Hz", 2);
        else addChoice("state", L"Stav", { L"0 (L)", L"1 (H)" }, 0);
        pVH = addP("vh", L"Napätie log. 1", L"V", 5);
        initLogic(0, 1);
    }
    void refresh() override { initLogic(0, 1); }
    void evaluate(const std::vector<char>&, double t) override {
        if (type == ET::Clock) {
            double x = t * std::max(P(0), 1e-9);
            outS[0] = (x - std::floor(x)) < 0.5;
        } else outS[0] = P(0) > 0.5;
    }
    bool interactive() const override { return type == ET::LogicIn; }
    void press(Sim&) override { params[0].v = P(0) > 0.5 ? 0 : 1; outS[0] = P(0) > 0.5; }
    std::wstring valueStr() const override { return type == ET::Clock ? fmtSI(P(0), L"Hz") : L""; }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLine(p1, p2);
        float L = length();
        float bx = std::max(0.0f, L - 1.3f);
        g.line({ 0.0f, 0.0f }, { bx, 0.0f }, vcol(c, 0));
        bool on = outS.empty() ? false : outS[0] != 0;
        PtF ctr = { L - 0.65f, 0.0f };
        PtF w = g.W(ctr);
        g.identity();
        Color f = on ? T.accent : withA(T.element, 0.08f);
        g.fillRect({ w.x - 0.65f, w.y - 0.65f }, { w.x + 0.65f, w.y + 0.65f }, f);
        g.rect({ w.x - 0.65f, w.y - 0.65f }, { w.x + 0.65f, w.y + 0.65f }, on ? T.accent : T.element);
        if (type == ET::Clock) {
            Color wc = on ? T.accentText : T.element;
            g.poly({ {w.x - 0.4f, w.y + 0.25f}, {w.x - 0.15f, w.y + 0.25f}, {w.x - 0.15f, w.y - 0.25f}, {w.x + 0.15f, w.y - 0.25f}, {w.x + 0.15f, w.y + 0.25f}, {w.x + 0.4f, w.y + 0.25f} }, wc, LW * 0.8f);
        } else if (!c.icon || true) {
            g.textW(w, on ? L"1" : L"0", on ? T.accentText : T.text, 0.8f, AL_C | AL_M, true);
        }
        g.setLine(p1, p2);
        drawDots2(g, c);
        if (!c.icon && (c.showValues || !name.empty())) {
            std::wstring s = name;
            if (type == ET::Clock && c.showValues) s += (s.empty() ? L"" : L"  ") + valueStr();
            if (!s.empty()) {
                float L2 = std::max(length(), 0.01f);
                PtF d = { (p2.x - p1.x) / L2, (p2.y - p1.y) / L2 };
                g.textW({ w.x + d.x * 0.95f, w.y + d.y * 0.95f }, s, T.textDim, 0.58f, alignAway(p1, p2), true);
            }
        }
    }
};

class LogicOut : public Element {
public:
    LogicOut() : Element(ET::LogicOut) { addP("th", L"Prahové napätie", L"V", 2.5); }
    int numTerm() const override { return 1; }
    double termCur(int) const override { return 0; }
    double power() const override { return 0; }
    bool on() const { return !tv.empty() && tv[0] > P(0); }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLine(p1, p2);
        float L = length();
        g.line({ 0.0f, 0.0f }, { std::max(0.0f, L - 1.3f), 0.0f }, vcol(c, 0));
        PtF w = g.W({ L - 0.65f, 0.0f });
        bool o = on() && !c.icon;
        if (o) g.dCircle(g.D(w), 1.2f * g.vs, rgb(0x3ddc84, 0.18f), 0, true);
        g.dCircle(g.D(w), 0.65f * g.vs, o ? rgb(0x2ecc71) : withA(T.element, 0.08f), 0, true);
        g.dCircle(g.D(w), 0.65f * g.vs, o ? rgb(0x2ecc71) : T.element, LW * g.vs, false);
        g.textW(w, o ? L"1" : L"0", o ? rgb(0x0b2e1a) : T.text, 0.8f, AL_C | AL_M, true);
        if (!c.icon && !name.empty()) {
            float L2 = std::max(L, 0.01f);
            PtF d = { (p2.x - p1.x) / L2, (p2.y - p1.y) / L2 };
            g.textW({ w.x + d.x * 0.95f, w.y + d.y * 0.95f }, name, T.textDim, 0.58f, alignAway(p1, p2), true);
        }
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        o.push_back(title());
        o.push_back(std::wstring(L2(L"Úroveň: ", L"Level: ")) + (on() ? L"1 (H)" : L"0 (L)"));
        o.push_back(L"U = " + fmtSI(tv.empty() ? 0 : tv[0], L"V"));
    }
};

// ---------------------------------------------------------------- Meracie pristroje
class Meter : public Element {
public:
    double avg = 0, rms2 = 0, last = 0;
    explicit Meter(ET t) : Element(t) {
        addChoice("mode", L"Režim merania", { L"DC – okamžitá hodnota", L"AC – efektívna hodnota (RMS)", L"Stredná hodnota" }, 0);
        // 0 = idealny pristroj; realny napr. voltmeter 10 MOhm, amperemeter 1 Ohm
        addP("rin", L"Vnútorný odpor (pri reálnom meraní, 0 = ideálny)", L"Ω", 0);
    }
    bool amm() const { return type == ET::Ammeter; }
    double rIn() const { return (g_realMeas && P(1) > 0) ? P(1) : 0.0; }
    int numVS() const override { return amm() ? 1 : 0; }
    void reset() override { Element::reset(); avg = rms2 = last = 0; }
    void stampLin(Sim& s) override {
        if (amm()) {
            s.stampVSMat(nodes[0], nodes[1], vsBase);
            if (double r = rIn()) s.addA(s.vsRow(vsBase), s.vsRow(vsBase), -r);   // ubytok napatia na amperemetri
        } else if (double r = rIn()) s.stampG(nodes[0], nodes[1], 1.0 / r);     // prud cez voltmeter
    }
    void stepDone(Sim& s) override {
        if (amm()) cur = s.I(vsBase);
        double qv = amm() ? cur : tv[0] - tv[1];
        double a = std::min(1.0, s.dt / 0.1);
        avg += (qv - avg) * a;
        rms2 += (qv * qv - rms2) * a;
        last = qv;
    }
    double reading() const {
        switch ((int)P(0)) {
        case 1: return std::sqrt(std::max(rms2, 0.0));
        case 2: return avg;
        default: return last;
        }
    }
    double power() const override {
        double r = rIn();
        if (r <= 0) return 0;
        if (amm()) return cur * cur * r;
        double u = tv.size() > 1 ? tv[0] - tv[1] : 0;
        return u * u / r;
    }
    std::wstring valueStr() const override {
        std::wstring s = fmtSI(reading(), amm() ? L"A" : L"V");
        if ((int)P(0) == 1) s += L" RMS";
        if ((int)P(0) == 2) s += L2(L" stred.", L" avg.");
        return s;
    }
    void draw(Gfx& g, const DrawCtx& c) override {
        float L = length(), m = L / 2;
        drawLeads(g, c, 1.8f);
        g.fillCircle({ m, 0.0f }, 0.9f, withA(T.element, 0.06f));
        g.circle({ m, 0.0f }, 0.9f, T.element);
        g.text({ m, 0.0f }, amm() ? L"A" : L"V", T.text, 0.85f, AL_C | AL_M, true);
        if (!c.icon) g.text({ m - 1.35f, -0.65f }, L"+", T.textDim, 0.5f, AL_C | AL_M, true);
        drawDots2(g, c);
        if (!c.icon) {
            DrawCtx c2 = c;
            c2.showValues = true;
            drawLabel2(g, c2, 1.2f);
        }
    }
    void infoLines(std::vector<std::wstring>& o) const override {
        o.push_back(title());
        o.push_back(L2(L"Údaj: ", L"Reading: ") + valueStr());
        o.push_back(L2(L"Okamžitá: ", L"Instantaneous: ") + fmtSI(last, amm() ? L"A" : L"V"));
        o.push_back(L"RMS: " + fmtSI(std::sqrt(std::max(rms2, 0.0)), amm() ? L"A" : L"V") + L2(L", stredná: ", L", average: ") + fmtSI(avg, amm() ? L"A" : L"V"));
        o.push_back(rIn() > 0 ? L2(L"Reálny prístroj, vnútorný odpor ", L"Real instrument, internal resistance ") + fmtSI(rIn(), L"Ω")
                              : std::wstring(L2(L"Ideálny prístroj", L"Ideal instrument")));
    }
};

class Probe : public Element {
public:
    Probe() : Element(ET::Probe) {}
    int numTerm() const override { return 1; }
    double termCur(int) const override { return 0; }
    double power() const override { return 0; }
    std::wstring valueStr() const override { return fmtSI(tv.empty() ? 0 : tv[0], L"V"); }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.setLine(p1, p2);
        float L = length();
        g.line({ 0.0f, 0.0f }, { L, 0.0f }, vcol(c, 0));
        g.fillCircle({ L, 0.0f }, 0.3f, c.showVolt && !c.icon ? vcol(c, 0) : T.element);
        g.circle({ L, 0.0f }, 0.3f, T.element, LW * 0.7f);
        if (!c.icon) {
            std::wstring s = name.empty() ? valueStr() : name + L": " + valueStr();
            g.text({ L + 0.55f, 0.0f }, s, T.text, 0.6f, alignAway(p1, p2), true);
        }
    }
};

class Label : public Element {
public:
    Label() : Element(ET::Label) {
        int i = addP("text", L"Text", L"", 0, PK::Text);
        params[i].s = L2(L"Popis", L"Label");
        addP("size", L"Veľkosť písma", L"", 1);
    }
    int numTerm() const override { return 0; }
    float sz() const { return (float)std::clamp(P(1), 0.3, 6.0); }
    RectF bounds() const override {
        const std::wstring& t = params[0].s;
        int lines = 1, cols = 0, cc = 0;
        for (wchar_t ch : t) { if (ch == L'\n') { lines++; cc = 0; } else { cc++; cols = std::max(cols, cc); } }
        float s = sz();
        return { (float)p1.x - 0.2f, (float)p1.y - 0.2f, p1.x + std::max(1.0f, cols * 0.5f * s) + 0.2f, p1.y + lines * 0.95f * s + 0.2f };
    }
    bool hit(PtF w, float) const override { return bounds().contains(w); }
    void draw(Gfx& g, const DrawCtx& c) override {
        g.identity();
        if (c.icon) {
            g.text({ (float)p1.x + 1.0f, (float)p1.y + 0.5f }, L"Aa", T.element, 1.3f, AL_C | AL_M, true);
            return;
        }
        g.textW(PtF(p1), params[0].s, T.text, 0.8f * sz(), AL_L | AL_T);
    }
    void infoLines(std::vector<std::wstring>& o) const override { o.push_back(L"Text / popis"); }
};

// ---------------------------------------------------------------- vytvaranie
std::unique_ptr<Element> createElement(ET t) {
    std::unique_ptr<Element> e;
    switch (t) {
    case ET::Wire: e = std::make_unique<Wire>(); break;
    case ET::Ground: e = std::make_unique<Ground>(); break;
    case ET::Rail: e = std::make_unique<Rail>(); break;
    case ET::Resistor: e = std::make_unique<Resistor>(); break;
    case ET::Pot: e = std::make_unique<Pot>(); break;
    case ET::Capacitor: e = std::make_unique<Capacitor>(); break;
    case ET::Inductor: e = std::make_unique<Inductor>(); break;
    case ET::Transformer: e = std::make_unique<Transformer>(); break;
    case ET::Lamp: e = std::make_unique<Lamp>(); break;
    case ET::DCSource: case ET::Battery: e = std::make_unique<DCSource>(t); break;
    case ET::ACSource: case ET::SquareSource: e = std::make_unique<ACSource>(t); break;
    case ET::CurrentSource: e = std::make_unique<CurrentSource>(); break;
    case ET::Switch: e = std::make_unique<Switch>(); break;
    case ET::PushButton: e = std::make_unique<PushButton>(); break;
    case ET::SPDT: e = std::make_unique<SPDT>(); break;
    case ET::Fuse: e = std::make_unique<Fuse>(); break;
    case ET::Diode: e = std::make_unique<Diode>(); break;
    case ET::LED: e = std::make_unique<LED>(); break;
    case ET::Zener: e = std::make_unique<Zener>(); break;
    case ET::NPN: case ET::PNP: e = std::make_unique<BJT>(t); break;
    case ET::NMOS: case ET::PMOS: e = std::make_unique<MOSFET>(t); break;
    case ET::OpAmp: e = std::make_unique<OpAmp>(); break;
    case ET::Timer555: e = std::make_unique<Timer555>(); break;
    case ET::LogicIn: case ET::Clock: e = std::make_unique<LogicIn>(t); break;
    case ET::LogicOut: e = std::make_unique<LogicOut>(); break;
    case ET::AND: case ET::OR: case ET::NOT: case ET::NAND: case ET::NOR: case ET::XOR: e = std::make_unique<Gate>(t); break;
    case ET::DFF: case ET::JKFF: e = std::make_unique<FlipFlop>(t); break;
    case ET::Voltmeter: case ET::Ammeter: e = std::make_unique<Meter>(t); break;
    case ET::Probe: e = std::make_unique<Probe>(); break;
    case ET::Label: e = std::make_unique<Label>(); break;
    default: return nullptr;
    }
    e->refresh();
    e->reset();
    return e;
}

std::unique_ptr<Element> cloneElement(const Element& src) {
    auto e = createElement(src.type);
    e->p1 = src.p1; e->p2 = src.p2; e->rot = src.rot; e->flip = src.flip;
    e->name = src.name; e->uid = src.uid;
    for (size_t i = 0; i < e->params.size() && i < src.params.size(); i++) {
        e->params[i].v = src.params[i].v;
        e->params[i].s = src.params[i].s;
    }
    e->refresh();
    e->reset();
    return e;
}

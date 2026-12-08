// EleCircuit - obvodove prvky
#pragma once
#include "core.h"
#include <string>

class Sim;

enum class ET : int {
    Wire, Ground, Rail, Resistor, Pot, Capacitor, Inductor, Transformer, Lamp,
    DCSource, Battery, ACSource, SquareSource, CurrentSource,
    Switch, PushButton, SPDT, Fuse,
    Diode, LED, Zener, NPN, PNP, NMOS, PMOS, OpAmp, Timer555,
    LogicIn, LogicOut, Clock, AND, OR, NOT, NAND, NOR, XOR, DFF, JKFF,
    Voltmeter, Ammeter, Probe, Label,
    COUNT
};

enum class PK { Num, Choice, Slider, Text };

struct Param {
    std::string key;
    std::wstring label, unit;
    PK kind = PK::Num;
    double v = 0;
    std::wstring s;
    std::vector<std::wstring> choices;
    double lo = 0, hi = 1;
};

struct DrawCtx {
    double vRange = 5;
    bool showValues = true, showDots = true, showVolt = true, icon = false;
    int wireMode = 0;     // 0 = farba podla napatia, 1 = kazdy uzol ina farba, 2 = jednotna farba
};
Color nodeColor(int node);                 // farba uzla pri farbeni podla uzlov
Color wireUserColor(int idx);              // vlastna farba vodica (1..), 0 = automaticky
extern const int kWireColors;              // pocet volieb farby vodica vratane "Automaticky"

struct ElemInfo {
    ET type;
    const char* key;
    const wchar_t* name;
    const wchar_t* cat;
    bool twoPt;
    int dx, dy;           // predvoleny smer/dlzka pre 2-bodove prvky
    const wchar_t* prefix; // oznacenie (R, C, ...)
    const wchar_t* help;   // kratky popis
};
const ElemInfo& elemInfo(ET t);
ET typeFromKey(const std::string& key);
bool isBasicElem(ET t);   // patri do rezimu Basic

class Element {
public:
    ET type;
    Pt p1, p2;
    int rot = 0;
    bool flip = false;
    int uid = 0;
    bool sel = false;
    std::wstring name;
    std::vector<Param> params;

    // simulacia
    std::vector<int> nodes;
    int vsBase = 0;
    std::vector<double> tv;     // napatia na svorkach
    double cur = 0;             // prud p1 -> p2 (2-svorkove)
    std::vector<float> dotPos;

    // umiestnenie popisu (vyberie placeLabels, aby sa neprekryval s okolim)
    int labelPos = 0;
    mutable float labOff = 1.2f;
    int labelKind() const;                 // 0 = bez popisu, 1 = dvojbodovy, 2 = viacvyvodovy
    bool labelRect(int pos, RectF& r) const;

    explicit Element(ET t) : type(t) {}
    virtual ~Element() = default;
    const ElemInfo& info() const { return elemInfo(type); }
    bool twoPt() const { return info().twoPt; }

    // geometria
    virtual int numTerm() const { return 2; }
    virtual Pt localPin(int) const { return { 0, 0 }; }
    virtual PtF leadInner(int) const { return { 0, 0 }; }
    virtual RectF localBounds() const { return { 0, 0, 1, 1 }; }
    Pt xform(Pt l) const;
    PtF xformF(PtF l) const;
    Pt term(int i) const;
    float length() const;
    virtual RectF bounds() const;
    virtual bool hit(PtF w, float tol) const;

    // simulacia
    virtual int numInternal() const { return 0; }
    virtual int numVS() const { return 0; }
    virtual bool nonlinear() const { return false; }
    virtual void reset();
    virtual void stampLin(Sim&) {}
    virtual void stampStep(Sim&) {}
    virtual void stampNL(Sim&) {}
    virtual void stepDone(Sim&) {}
    virtual double termCur(int k) const { return k == 0 ? cur : -cur; }

    // interakcia
    virtual bool interactive() const { return false; }
    virtual void press(Sim&) {}
    virtual void release(Sim&) {}
    virtual bool wheelAdjust(int) { return false; }

    // zobrazenie
    virtual void draw(Gfx& g, const DrawCtx& c) = 0;
    virtual std::wstring valueStr() const { return L""; }
    virtual void infoLines(std::vector<std::wstring>& out) const;
    virtual double power() const;
    virtual double scopeV() const;
    virtual double scopeI() const { return cur; }
    virtual void advance(float fdt, float scale);

    // parametre
    virtual void onParam(const std::string&) {}
    virtual void refresh() {}
    int addP(const char* key, const wchar_t* label, const wchar_t* unit, double v, PK kind = PK::Num);
    int addChoice(const char* key, const wchar_t* label, std::vector<std::wstring> ch, int v);
    Param* findP(const std::string& key);
    double P(int i) const { return params[i].v; }
    std::wstring title() const;

protected:
    Color vcol(const DrawCtx& c, int k) const;
    Color vcolV(const DrawCtx& c, double v) const;
    void drawLeads(Gfx& g, const DrawCtx& c, float body);
    void drawDots2(Gfx& g, const DrawCtx& c);
    void drawPinLeads(Gfx& g, const DrawCtx& c);
    void drawDotsMulti(Gfx& g, const DrawCtx& c);
    void drawLabel2(Gfx& g, const DrawCtx& c, float off = 1.0f);
    void drawLabelAt(Gfx& g, const DrawCtx& c, PtF localPos, int align);
};

std::unique_ptr<Element> createElement(ET t);
void placeLabels(const std::vector<std::unique_ptr<Element>>& el, bool showValues);
std::unique_ptr<Element> cloneElement(const Element& e);

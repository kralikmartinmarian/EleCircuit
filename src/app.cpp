// EleCircuit - hlavne okno, editor schemy, panely, osciloskop
#include "core.h"
#include "sim.h"
#include "gfx_d2d.h"
#include "examples.h"
#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <wincodec.h>
#include <shellapi.h>
#include <shlobj.h>
#include <appmodel.h>
#include <fstream>
#include <sstream>
#include <map>
#include <set>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

static const wchar_t* APPNAME = L"EleCircuit";

// ================================================================ identifikatory prikazov
enum {
    IDM_NEW = 100, IDM_OPEN, IDM_SAVE, IDM_SAVEAS, IDM_EXPORT, IDM_EXIT,
    IDM_UNDO = 200, IDM_REDO, IDM_CUT, IDM_COPY, IDM_PASTE, IDM_DUP, IDM_DEL, IDM_SELALL, IDM_ROT, IDM_FLIP, IDM_ROTL,
    IDM_FIT = 300, IDM_ZOOMIN, IDM_ZOOMOUT, IDM_SCOPE, IDM_VALUES, IDM_DOTS, IDM_VOLT, IDM_METERS, IDM_THEME, IDM_SYM,
    IDM_RUN = 400, IDM_STEP, IDM_RESET, IDM_FASTER, IDM_SLOWER,
    IDM_SETTINGS = 600, IDM_MODE_BASIC, IDM_MODE_EXT, IDM_LANG_SK, IDM_LANG_EN, IDM_THEME_SYS, IDM_THEME_DARK, IDM_THEME_LIGHT, IDM_MEAS_IDEAL, IDM_MEAS_REAL, IDM_WIRE_VOLT, IDM_WIRE_NODES, IDM_WIRE_PLAIN, IDM_TRAN, IDM_VIEW_SCH, IDM_TRAN_RUN, IDM_TRAN_FIT, IDM_TRAN_CSV,
    IDM_HELP = 700, IDM_ABOUT,
    CM_PROPS = 800, CM_TOGGLE, CM_SCOPE_V, CM_SCOPE_I, CM_SCOPE_P, CM_WCOL = 850,   // CM_WCOL + farba (0..9)
    MENU_FILE = 900, MENU_EDIT, MENU_VIEW, MENU_SIM, MENU_HELP,
};

// ================================================================ globalny stav
static HWND g_hwnd;
static bool g_ready = false;
static HINSTANCE g_inst;
static ID2D1Factory* g_fac;
static IDWriteFactory* g_dw;
static ID2D1HwndRenderTarget* g_rt;
static D2DGfx g_g;
static float S = 1.0f;          // DPI mierka
static bool g_dirty = true;
static Sim sim;

static float vScale = 22, vOffX = 0, vOffY = 0;
static RectF rcTool, rcPal, rcProps, rcCanvas, rcScope, rcStatus;
static bool showScope = false;   // osciloskop sa otvori az tlacidlom alebo pridanim priebehu

static bool optValues = true, optDots = true, optVolt = true, optMeters = true;
static int optWireMode = 0;      // farby vodicov: 0 = podla napatia, 1 = podla uzlov, 2 = jednotna (optVolt = optWireMode == 0)
// predvolby pouzivatela (ulozene v registri HKCU\Software\EleCircuit)
static int prefTheme = 0;    // 0 = podla systemu, 1 = tmava, 2 = svetla
static int prefAccent = 0;   // 0 = farba zvyraznenia podla systemu, 1 = predvolena modra
static int prefMode = 0;     // 0 = Basic, 1 = Extended
static bool testMode = false;
static bool basicMode() { return prefMode == 0; }
static double optVRange = 0, vRangeAuto = 5, iMaxAuto = 1e-3;
static bool running = false;      // simulaciu spusta az pouzivatel (medzernik / tlacidlo)
static float speedS = 0.55f;
static std::wstring statusMsg;
static bool statusErr = false;
static DWORD statusTime = 0;

static ET tool = ET::COUNT;     // COUNT = rezim vyberu
static int ghostRot = 0;
static bool ghostFlip = false;
static std::unique_ptr<Element> ghost;

enum class Drag { None, Pan, Move, EndPt, Rubber, Place, Slider };
static Drag drag = Drag::None;
static POINT mouse{}, prevMouse{}, btnDownPt{};
static bool mouseIn = false;
static Pt mouseSnap, lastSnap, placeP1, placeP2;
static bool moved = false;
static Element* dragElem = nullptr;
static int dragEnd = 0;
static Element* pressedElem = nullptr;
static std::vector<std::pair<Element*, int>> attached;
static PtF rubberA, rubberB;
static int hoverUid = -1;
static DWORD hoverTime = 0;
static bool rDown = false, mDown = false;

static std::vector<std::string> undoStack, redoStack;
static std::string clipData;
static std::wstring curFile;
static bool modified = false;

// paleta
struct PalRow { bool header; std::wstring cat; ET type; RectF r; };
static std::vector<PalRow> palRows;
static float palScroll = 0, palContentH = 0;
static std::set<std::wstring> palCollapsed;
static std::map<int, std::unique_ptr<Element>> palProto;
static const wchar_t* kCats[] = { L"Základné", L"Zdroje", L"Pasívne súčiastky", L"Spínače a ochrany", L"Polovodiče", L"Integrované obvody", L"Číslicová logika", L"Meranie a popis" };
static RectF rcModeBasic, rcModeExt;        // prepinac Basic / Extended v hlavicke palety
static float palTop();                      // zaciatok zoznamu suciastok

// panel nastrojov
struct TBtn { int id; const wchar_t* glyph; const wchar_t* text; const wchar_t* tip; int kind; RectF r; };
static std::vector<TBtn> tbtns;
static int tbHover = -1;
static DWORD tbHoverTime = 0;
static RectF rcSpeed;

// vlastnosti
struct PropCtl { HWND h = nullptr; int kind = 0; int pi = 0; std::wstring label; float y = 0, hgt = 0; };
static std::vector<PropCtl> pctl;
static int propSigCount = -2, propSigUid = -2;
static bool propSettings = false, g_inBuild = false;
static float propMeasY = 0;
static std::vector<std::pair<RectF, int>> propBtns;
static HFONT hUiFont = nullptr;
static HBRUSH hbrEdit = nullptr, hbrPanel = nullptr;
static std::vector<Param> settingsP;

// osciloskop
struct Trace { int uid; int qty; Color col; std::vector<float> v, t; int head = 0, count = 0; Element* el = nullptr; RectF legend; };
static std::vector<Trace> traces;
static const int SCOPE_N = 1200;
static const double kTdiv[] = { 1e-6, 2e-6, 5e-6, 1e-5, 2e-5, 5e-5, 1e-4, 2e-4, 5e-4, 1e-3, 2e-3, 5e-3, 1e-2, 2e-2, 5e-2, 0.1, 0.2, 0.5, 1, 2, 5 };
static const int kNTdiv = (int)(sizeof(kTdiv) / sizeof(kTdiv[0]));
static int tdivIdx = 12;
static double scopeNext = 0;
static RectF scMinus, scPlus, scClear, scClose, scPlot;
// prechodovy dej (transient) - samostatna zalozka "Priebehy"
struct TranSer {
    std::wstring name; int uid = 0, qty = 0; Color col; std::vector<float> v;
    double offset = 0, mult = 1; bool visible = true;
};
static struct TranRes {
    bool active = false;          // su vypocitane vysledky
    double tStop = 0, dt = 0;
    std::vector<float> t;
    std::vector<TranSer> ser;
} tran;
static bool viewTran = false;                 // zobrazena zalozka Priebehy
static double tranStepSet = 0, tranScreenSet = 0;   // 0 = automaticky (krok simulacie, 10 dielikov osciloskopu)
static double tranX0 = 0, tranX1 = 0;         // zobrazeny casovy usek
static bool tranYManual = false; static double tranY0 = 0, tranY1 = 1;
static double tranCurT = -1;                  // kurzor (cas), -1 = koniec
static int tranSel = 0;                       // vybrany priebeh (posun / nasobok)
static std::string tranKey;                   // obvod, pre ktory su vysledky
static RectF rcTranTop, rcTranPlot, trBtnRun, trBtnFit, trBtnCsv, trBtnBack;
static std::vector<RectF> trRows, trEyes;
static HWND hTrEdit[4] = {};                  // krok, cas zobrazenia, posun, nasobok
enum { TR_EDIT = 5000 };
static bool tranDragCursor = false;
static void setView(bool tranView);
static void tranCompute();
static void tranLayout();
static LARGE_INTEGER qpf, lastFrame;

// ================================================================ pomocne funkcie
static COLORREF CR(Color c) { return RGB((int)(c.r * 255), (int)(c.g * 255), (int)(c.b * 255)); }
static PtF s2w(float x, float y) { return { (x - vOffX) / vScale, (y - vOffY) / vScale }; }
static PtF w2s(PtF w) { return { w.x * vScale + vOffX, w.y * vScale + vOffY }; }
static Pt snapP(PtF w) { return { (int)std::lround(w.x), (int)std::lround(w.y) }; }
static void markDirty() { g_dirty = true; }
static double tdiv() { return kTdiv[tdivIdx]; }
static int stepsPerFrame() { return std::max(1, (int)std::lround(std::pow(10.0, speedS * 3.6))); }
static RectF rcOf(float l, float t, float r, float b) { return { l, t, r, b }; }

static void setStatus(const std::wstring& m, bool err = false) {
    statusMsg = m; statusErr = err; statusTime = GetTickCount();
    SetTimer(g_hwnd, 2, 5000, nullptr);
    markDirty();
}

static float palTop() { return rcPal.t + 80 * S; }

static void updateTitle() {
    std::wstring t = APPNAME;
    t += L" – ";
    if (curFile.empty()) t += L2(L"Nový obvod", L"New circuit");
    else {
        size_t p = curFile.find_last_of(L"\\/");
        t += p == std::wstring::npos ? curFile : curFile.substr(p + 1);
    }
    if (modified) t += L" •";
    SetWindowTextW(g_hwnd, t.c_str());
}

static Element* singleSel() {
    Element* r = nullptr; int n = 0;
    for (auto& e : sim.elems) if (e->sel) { r = e.get(); n++; }
    return n == 1 ? r : nullptr;
}
static int selCount() { int n = 0; for (auto& e : sim.elems) if (e->sel) n++; return n; }
static void clearSel() { for (auto& e : sim.elems) e->sel = false; }

static Element* hitTest(PtF w) {
    float tol = std::max(0.45f, 7 * S / vScale);
    for (int pass = 0; pass < 2; pass++) {
        for (int i = (int)sim.elems.size() - 1; i >= 0; i--) {
            Element* e = sim.elems[i].get();
            bool isW = e->type == ET::Wire;
            if ((pass == 0) == isW) continue;
            if (e->hit(w, tol)) return e;
        }
    }
    return nullptr;
}

// svorka / koniec vodica pod mysou (na zaciatok kreslenia vodica)
static bool pinAt(PtF w, Pt& out) {
    if (sim.needRebuild) sim.build();
    float r = std::clamp(6 * S / vScale, 0.25f, 0.45f);
    float best = r * r; bool found = false;
    for (auto& p : sim.pinfo) {
        float dx = p.p.x - w.x, dy = p.p.y - w.y, d = dx * dx + dy * dy;
        if (d <= best) { best = d; out = p.p; found = true; }
    }
    return found;
}
static bool wireFromPin = false;

static void buildProps(bool force);
static bool testPropSet(Element* e, int pi, const wchar_t* txt);
static void refreshPropTexts(bool all);

// ================================================================ undo / redo
static void setModified() { if (!modified) { modified = true; updateTitle(); } }
static void pushUndo() {
    undoStack.push_back(sim.serialize(false));
    if (undoStack.size() > 300) undoStack.erase(undoStack.begin());
    redoStack.clear();
    setModified();
}
static void fixNextUid() {
    int m = 0;
    for (auto& e : sim.elems) m = std::max(m, e->uid);
    sim.nextUid = std::max(sim.nextUid, m + 1);
}
static void restoreState(const std::string& s) {
    std::vector<std::unique_ptr<Element>> el;
    std::vector<std::string> st;
    Sim::parse(s, el, st);
    sim.elems = std::move(el);
    fixNextUid();
    sim.needRebuild = true;
    pressedElem = dragElem = nullptr;
    attached.clear();
    drag = Drag::None;
    buildProps(true);
    setModified();
    markDirty();
}
static void doUndo() {
    if (undoStack.empty()) { setStatus(L2(L"Nie je čo vrátiť.", L"Nothing to undo.")); return; }
    redoStack.push_back(sim.serialize(false));
    std::string s = undoStack.back(); undoStack.pop_back();
    restoreState(s);
}
static void doRedo() {
    if (redoStack.empty()) { setStatus(L2(L"Nie je čo zopakovať.", L"Nothing to redo.")); return; }
    undoStack.push_back(sim.serialize(false));
    std::string s = redoStack.back(); redoStack.pop_back();
    restoreState(s);
}

// ================================================================ upravy obvodu
static void assignName(Element* e) {
    std::wstring pre = e->info().prefix;
    if (pre.empty()) { e->name.clear(); return; }
    int mx = 0;
    for (auto& o : sim.elems) {
        if (o.get() == e || o->name.size() <= pre.size() || o->name.compare(0, pre.size(), pre) != 0) continue;
        std::wstring rest = o->name.substr(pre.size());
        bool dig = !rest.empty() && std::all_of(rest.begin(), rest.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; });
        if (dig) mx = std::max(mx, _wtoi(rest.c_str()));
    }
    e->name = pre + std::to_wstring(mx + 1);
}

static Element* addElement(std::unique_ptr<Element> e, bool select = true) {
    e->uid = sim.nextUid++;
    assignName(e.get());
    Element* p = e.get();
    if (select) { clearSel(); p->sel = true; }
    sim.elems.push_back(std::move(e));
    sim.needRebuild = true;
    setModified();
    markDirty();
    return p;
}

static bool onSegInterior(Pt p, Pt a, Pt b) {
    long long cx = (long long)(b.x - a.x) * (p.y - a.y) - (long long)(b.y - a.y) * (p.x - a.x);
    if (cx != 0) return false;
    long long d = (long long)(p.x - a.x) * (b.x - a.x) + (long long)(p.y - a.y) * (b.y - a.y);
    long long l2 = (long long)(b.x - a.x) * (b.x - a.x) + (long long)(b.y - a.y) * (b.y - a.y);
    return d > 0 && d < l2;
}

// rozdeli vodice, na ktorych vnutri lezi svorka, a zmaze nulove vodice
static void normalizeWires() {
    sim.elems.erase(std::remove_if(sim.elems.begin(), sim.elems.end(), [](const std::unique_ptr<Element>& e) {
        return e->type == ET::Wire && e->p1 == e->p2; }), sim.elems.end());
    bool changed = true;
    int guard = 0;
    while (changed && guard++ < 50) {
        changed = false;
        std::vector<Pt> pts;
        for (auto& e : sim.elems) for (int k = 0; k < e->numTerm(); k++) pts.push_back(e->term(k));
        size_t n = sim.elems.size();
        for (size_t i = 0; i < n && !changed; i++) {
            Element* w = sim.elems[i].get();
            if (w->type != ET::Wire) continue;
            for (Pt p : pts) {
                if (onSegInterior(p, w->p1, w->p2)) {
                    auto nw = createElement(ET::Wire);
                    nw->p1 = p; nw->p2 = w->p2; nw->uid = sim.nextUid++; nw->sel = w->sel; nw->params = w->params;
                    w->p2 = p;
                    sim.elems.push_back(std::move(nw));
                    changed = true;
                    break;
                }
            }
        }
    }
    sim.needRebuild = true;
}

static void deleteSelected() {
    if (!selCount()) return;
    pushUndo();
    sim.elems.erase(std::remove_if(sim.elems.begin(), sim.elems.end(), [](const std::unique_ptr<Element>& e) { return e->sel; }), sim.elems.end());
    pressedElem = dragElem = nullptr;
    drag = Drag::None;
    sim.needRebuild = true;
    buildProps(true);
    markDirty();
}

static Pt selPivot() {
    RectF r{ 1e9f, 1e9f, -1e9f, -1e9f };
    for (auto& e : sim.elems) {
        if (!e->sel) continue;
        r.add(PtF(e->p1));
        if (e->twoPt()) r.add(PtF(e->p2));
        for (int k = 0; k < e->numTerm(); k++) r.add(PtF(e->term(k)));
    }
    return { (int)std::lround((r.l + r.r) / 2), (int)std::lround((r.t + r.b) / 2) };
}

// otocenie o 90 stupnov: doprava (v smere hodinovych ruciciek) alebo dolava
static void rotateSelected(bool left = false) {
    int dr = left ? 3 : 1;
    if (tool != ET::COUNT && drag == Drag::None) { ghostRot = (ghostRot + dr) & 3; markDirty(); return; }
    if (!selCount()) return;
    pushUndo();
    Pt c = selPivot();
    auto rot = [&](Pt p) { return left ? Pt{ c.x + (p.y - c.y), c.y - (p.x - c.x) } : Pt{ c.x - (p.y - c.y), c.y + (p.x - c.x) }; };
    for (auto& e : sim.elems) {
        if (!e->sel) continue;
        e->p1 = rot(e->p1);
        if (e->twoPt()) e->p2 = rot(e->p2);
        else if (e->type != ET::Label) e->rot = (e->rot + dr) & 3;
    }
    normalizeWires();
    markDirty();
}

static void flipSelected() {
    if (tool != ET::COUNT && drag == Drag::None) { ghostFlip = !ghostFlip; markDirty(); return; }
    if (!selCount()) return;
    pushUndo();
    for (auto& e : sim.elems) {
        if (!e->sel) continue;
        if (e->twoPt()) { if (e->numTerm() == 2) std::swap(e->p1, e->p2); }
        else if (e->type != ET::Label) e->flip = !e->flip;
    }
    sim.needRebuild = true;
    markDirty();
}

static void startMove(Pt at);
static void squareAttachedWires();
static void moveSelected(int dx, int dy) {
    if (!selCount()) return;
    pushUndo();
    Pt d = { dx, dy };
    startMove({ 0, 0 });
    drag = Drag::None;
    for (auto& e : sim.elems) if (e->sel) { e->p1 = e->p1 + d; e->p2 = e->p2 + d; }
    for (auto& [w, k] : attached) { if (k == 0) w->p1 = w->p1 + d; else w->p2 = w->p2 + d; }
    lastSnap = d;
    squareAttachedWires();
    attached.clear();
    normalizeWires();
    markDirty();
}

static void doCopy() {
    if (!selCount()) return;
    clipData = sim.serialize(true);
    setStatus(L2(L"Skopírované prvky: ", L"Copied items: ") + std::to_wstring(selCount()));
}

static void doPaste(bool atMouse, Pt offset = { 2, 2 }) {
    if (clipData.empty()) return;
    std::vector<std::unique_ptr<Element>> el;
    std::vector<std::string> st;
    Sim::parse(clipData, el, st);
    if (el.empty()) return;
    pushUndo();
    int mnx = INT_MAX, mny = INT_MAX;
    for (auto& e : el) { mnx = std::min(mnx, std::min(e->p1.x, e->twoPt() ? e->p2.x : e->p1.x)); mny = std::min(mny, std::min(e->p1.y, e->twoPt() ? e->p2.y : e->p1.y)); }
    Pt d = offset;
    if (atMouse && mouseIn) d = { mouseSnap.x - mnx, mouseSnap.y - mny };
    clearSel();
    for (auto& e : el) {
        e->p1 = e->p1 + d; e->p2 = e->p2 + d;
        e->uid = sim.nextUid++;
        if (!e->name.empty() && *e->info().prefix) assignName(e.get());
        e->sel = true;
        Element* p = e.get();
        sim.elems.push_back(std::move(e));
        if (!p->name.empty() && *p->info().prefix) assignName(p);
    }
    normalizeWires();
    buildProps(true);
    markDirty();
}

static void selectAll() { for (auto& e : sim.elems) e->sel = true; buildProps(true); markDirty(); }

// ================================================================ osciloskop
static const Color kTraceCol[] = { rgb(0x3ddc84), rgb(0xffd24a), rgb(0x4fc3ff), rgb(0xff6bd6), rgb(0xff8a3d), rgb(0xa98bff) };

static void scopeClear() { for (auto& t : traces) { t.head = 0; t.count = 0; } scopeNext = 0; }

static void scopeAdd(int uid, int qty) {
    for (auto& t : traces) if (t.uid == uid && t.qty == qty) return;
    if (traces.size() >= 6) { setStatus(L2(L"Osciloskop zobrazí najviac 6 priebehov.", L"The oscilloscope shows at most 6 traces."), true); return; }
    std::set<int> used;
    for (auto& t : traces) for (int i = 0; i < 6; i++) if (t.col.r == kTraceCol[i].r && t.col.g == kTraceCol[i].g && t.col.b == kTraceCol[i].b) used.insert(i);
    int ci = 0; while (used.count(ci)) ci++;
    Trace t; t.uid = uid; t.qty = qty; t.col = kTraceCol[ci % 6]; t.el = sim.findUid(uid);
    t.v.assign(SCOPE_N, 0); t.t.assign(SCOPE_N, 0);
    traces.push_back(t);
    if (!showScope) { showScope = true; }
    markDirty();
}

static void scopeBind() {
    for (auto& t : traces) t.el = sim.findUid(t.uid);
    traces.erase(std::remove_if(traces.begin(), traces.end(), [](const Trace& t) { return !t.el; }), traces.end());
}

static double traceValue(const Trace& t) {
    if (!t.el) return 0;
    return t.qty == 0 ? t.el->scopeV() : t.qty == 1 ? t.el->scopeI() : t.el->power();
}

static void scopeSample() {
    if (traces.empty()) return;
    if (sim.t + 1e-15 < scopeNext) return;
    double interval = tdiv() * 10 / SCOPE_N;
    scopeNext = sim.t + interval * 0.999;
    for (auto& t : traces) {
        t.v[t.head] = (float)traceValue(t);
        t.t[t.head] = (float)sim.t;
        t.head = (t.head + 1) % SCOPE_N;
        t.count = std::min(t.count + 1, SCOPE_N);
    }
}

static std::wstring traceName(const Trace& t) {
    std::wstring n = t.el ? (t.el->name.empty() ? std::wstring(t.el->info().name) : t.el->name) : L"?";
    return n + (t.qty == 0 ? L": U" : t.qty == 1 ? L": I" : L": P");
}
static const wchar_t* traceUnit(int q) { return q == 0 ? L"V" : q == 1 ? L"A" : L"W"; }

// ================================================================ subory
static std::vector<std::string> extraSettings() {
    std::vector<std::string> x;
    char b[64];
    snprintf(b, sizeof b, "speed %.4g", speedS); x.push_back(b);
    snprintf(b, sizeof b, "tdiv %.6g", tdiv()); x.push_back(b);
    for (auto& t : traces) { snprintf(b, sizeof b, "scope %d %d", t.uid, t.qty); x.push_back(b); }
    return x;
}

static void fitView();

static bool loadCircuitText(const std::string& text, const std::wstring& path) {
    std::vector<std::unique_ptr<Element>> el;
    std::vector<std::string> st;
    if (!Sim::parse(text, el, st)) {
        MessageBoxW(g_hwnd, L2(L"Súbor nie je platný obvod EleCircuit.", L"The file is not a valid EleCircuit circuit."), APPNAME, MB_ICONERROR);
        return false;
    }
    sim.elems = std::move(el);
    sim.nextUid = 1;
    fixNextUid();
    sim.needRebuild = true;
    sim.dt = 5e-6;
    traces.clear();
    speedS = 0.55f;
    std::vector<std::pair<int, int>> sc;
    for (auto& line : st) {
        std::istringstream is(line);
        std::string k; is >> k;
        if (k == "dt") { double v; if (is >> v && v > 0) sim.dt = std::clamp(v, 1e-9, 1.0); }
        else if (k == "speed") { float v; if (is >> v) speedS = std::clamp(v, 0.0f, 1.0f); }
        else if (k == "tdiv") {
            double v; if (is >> v) { int best = 0; for (int i = 0; i < kNTdiv; i++) if (std::fabs(std::log(kTdiv[i] / v)) < std::fabs(std::log(kTdiv[best] / v))) best = i; tdivIdx = best; }
        } else if (k == "scope") { int u, q; if (is >> u >> q) sc.push_back({ u, q }); }
    }
    sim.build();
    sim.reset();
    vRangeAuto = 5; iMaxAuto = 1e-3;
    for (auto& [u, q] : sc) scopeAdd(u, q);
    scopeClear();
    undoStack.clear(); redoStack.clear();
    curFile = path;
    modified = false;
    tool = ET::COUNT;
    updateTitle();
    fitView();
    buildProps(true);
    running = false;
    tran.active = false; tran.t.clear(); tran.ser.clear(); tranCurT = -1;
    if (viewTran) { tranCompute(); tranLayout(); }
    markDirty();
    return true;
}

static bool readFile(const std::wstring& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss; ss << f.rdbuf();
    out = ss.str();
    if (out.size() >= 3 && (unsigned char)out[0] == 0xEF && (unsigned char)out[1] == 0xBB && (unsigned char)out[2] == 0xBF) out.erase(0, 3);
    return true;
}

static bool saveTo(const std::wstring& path) {
    std::ofstream f(path, std::ios::binary);
    if (!f) { MessageBoxW(g_hwnd, L2(L"Súbor sa nepodarilo uložiť.", L"The file could not be saved."), APPNAME, MB_ICONERROR); return false; }
    std::string s = sim.serialize(false, extraSettings());
    f.write(s.data(), (std::streamsize)s.size());
    curFile = path;
    modified = false;
    updateTitle();
    setStatus(L2(L"Uložené: ", L"Saved: ") + path);
    return true;
}

static bool fileDialog(bool save, std::wstring& path, const wchar_t* filter, const wchar_t* ext) {
    wchar_t buf[MAX_PATH] = {};
    if (!path.empty()) wcsncpy_s(buf, path.c_str(), _TRUNCATE);
    OPENFILENAMEW of{};
    of.lStructSize = sizeof of;
    of.hwndOwner = g_hwnd;
    of.lpstrFilter = filter;
    of.lpstrFile = buf;
    of.nMaxFile = MAX_PATH;
    of.lpstrDefExt = ext;
    of.Flags = save ? (OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST) : (OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST);
    BOOL ok = save ? GetSaveFileNameW(&of) : GetOpenFileNameW(&of);
    if (!ok) return false;
    path = buf;
    return true;
}

static const wchar_t* kFilter() { return L2(L"Obvody EleCircuit (*.ecir)\0*.ecir\0Všetky súbory (*.*)\0*.*\0", L"EleCircuit circuits (*.ecir)\0*.ecir\0All files (*.*)\0*.*\0"); }

static bool saveFile(bool as) {
    std::wstring p = curFile;
    if (as || p.empty()) {
        if (p.empty()) p = L2(L"obvod.ecir", L"circuit.ecir");
        if (!fileDialog(true, p, kFilter(), L"ecir")) return false;
    }
    return saveTo(p);
}

static bool confirmDiscard() {
    if (!modified) return true;
    int r = MessageBoxW(g_hwnd, L2(L"Obvod bol zmenený. Chcete uložiť zmeny?", L"The circuit has been changed. Do you want to save the changes?"), APPNAME, MB_YESNOCANCEL | MB_ICONQUESTION);
    if (r == IDCANCEL) return false;
    if (r == IDYES) return saveFile(false);
    return true;
}

static void openPath(const std::wstring& p) {
    std::string s;
    if (!readFile(p, s)) { MessageBoxW(g_hwnd, (std::wstring(L2(L"Súbor sa nepodarilo otvoriť:\n", L"The file could not be opened:\n")) + p).c_str(), APPNAME, MB_ICONERROR); return; }
    loadCircuitText(s, p);
}

static void openFile() {
    if (!confirmDiscard()) return;
    std::wstring p;
    if (fileDialog(false, p, kFilter(), L"ecir")) openPath(p);
}

static void newCircuit() {
    if (!confirmDiscard()) return;
    loadCircuitText("EleCircuit 1\n", L"");
    vScale = 22 * S;
    vOffX = rcCanvas.l + rcCanvas.w() / 2;
    vOffY = rcCanvas.t + rcCanvas.h() / 2;
}

// interne testovacie obvody (examples.cpp) - pouziva ich iba --test
static void loadExample(int i) {
    if (i < 0 || i >= kNumExamples) return;
    loadCircuitText(kExamples[i].data, L"");
}

static RectF circuitBounds() {
    RectF r{ 1e9f, 1e9f, -1e9f, -1e9f };
    placeLabels(sim.elems, optValues);
    for (auto& e : sim.elems) {
        RectF b = e->bounds(); r.add({ b.l, b.t }); r.add({ b.r, b.b });
        RectF lr;
        if (optValues && e->labelKind() && e->labelRect(e->labelPos, lr)) { r.add({ lr.l, lr.t }); r.add({ lr.r, lr.b }); }
    }
    if (r.l > r.r) return { -10, -8, 10, 8 };
    return r;
}

static void drawCircuit(Gfx& g, const DrawCtx& dc);

static void exportPng() {
    if (sim.elems.empty()) return;
    std::wstring p = curFile.empty() ? std::wstring(L2(L"obvod.png", L"circuit.png")) : curFile.substr(0, curFile.find_last_of(L'.')) + L".png";
    if (!fileDialog(true, p, L2(L"Obrázok PNG (*.png)\0*.png\0", L"PNG image (*.png)\0*.png\0"), L"png")) return;
    RectF b = circuitBounds().inflate(1.5f);
    float sc = 40;
    UINT w = (UINT)std::clamp(b.w() * sc, 16.0f, 8000.0f), h = (UINT)std::clamp(b.h() * sc, 16.0f, 8000.0f);
    IWICImagingFactory* wic = nullptr;
    IWICBitmap* bmp = nullptr;
    ID2D1RenderTarget* rt = nullptr;
    bool ok = false;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) &&
        SUCCEEDED(wic->CreateBitmap(w, h, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bmp))) {
        D2D1_RENDER_TARGET_PROPERTIES rp = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
        if (SUCCEEDED(g_fac->CreateWicBitmapRenderTarget(bmp, rp, &rt))) {
            D2DGfx eg;
            eg.init(g_fac, g_dw);
            eg.bind(rt);
            eg.vs = sc; eg.vx = -b.l * sc; eg.vy = -b.t * sc;
            rt->BeginDraw();
            rt->Clear(D2D1::ColorF(T.canvas.r, T.canvas.g, T.canvas.b, 1));
            DrawCtx dc; dc.vRange = optVRange > 0 ? optVRange : vRangeAuto; dc.showDots = false; dc.showValues = optValues; dc.showVolt = optVolt; dc.wireMode = optWireMode;
            drawCircuit(eg, dc);
            ok = SUCCEEDED(rt->EndDraw());
            eg.release();
        }
    }
    if (ok) {
        ok = false;
        IWICStream* st = nullptr; IWICBitmapEncoder* enc = nullptr; IWICBitmapFrameEncode* fr = nullptr;
        if (SUCCEEDED(wic->CreateStream(&st)) && SUCCEEDED(st->InitializeFromFilename(p.c_str(), GENERIC_WRITE)) &&
            SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
            SUCCEEDED(enc->Initialize(st, WICBitmapEncoderNoCache)) &&
            SUCCEEDED(enc->CreateNewFrame(&fr, nullptr)) && SUCCEEDED(fr->Initialize(nullptr)) &&
            SUCCEEDED(fr->WriteSource(bmp, nullptr)) && SUCCEEDED(fr->Commit()) && SUCCEEDED(enc->Commit())) ok = true;
        if (fr) fr->Release();
        if (enc) enc->Release();
        if (st) st->Release();
    }
    if (rt) rt->Release();
    if (bmp) bmp->Release();
    if (wic) wic->Release();
    if (ok) setStatus(L2(L"Obrázok uložený: ", L"Image saved: ") + p);
    else MessageBoxW(g_hwnd, L2(L"Export obrázka zlyhal.", L"Image export failed."), APPNAME, MB_ICONERROR);
}

// ================================================================ zobrazenie
static void fitView() {
    RectF b = circuitBounds().inflate(2.0f);
    float cw = std::max(50.0f, rcCanvas.w()), ch = std::max(50.0f, rcCanvas.h());
    vScale = std::clamp(std::min(cw / b.w(), ch / b.h()), 8 * S, 34 * S);
    vOffX = rcCanvas.l + cw / 2 - (b.l + b.r) / 2 * vScale;
    vOffY = rcCanvas.t + ch / 2 - (b.t + b.b) / 2 * vScale;
    markDirty();
}

static void zoomAt(float px, float py, float f) {
    PtF w = s2w(px, py);
    vScale = std::clamp(vScale * f, 5 * S, 120 * S);
    vOffX = px - w.x * vScale;
    vOffY = py - w.y * vScale;
    markDirty();
}

// ================================================================ nastavenia
static void initSettings() {
    auto add = [](const char* k, const wchar_t* l, const wchar_t* u, double v, PK kind, std::vector<std::wstring> ch = {}) {
        Param p; p.key = k; p.label = l; p.unit = u; p.v = v; p.kind = kind; p.choices = std::move(ch);
        settingsP.push_back(p);
    };
    // nastavenia obvodu; vzhlad, jazyk a rezim su v okne Nastavenia
    add("dt", L"Časový krok simulácie", L"s", sim.dt, PK::Num);
    add("vrange", L"Rozsah farieb napätia (0 = automaticky)", L"V", 0, PK::Num);
}
static void syncSettings() {
    settingsP[0].v = sim.dt;
    settingsP[1].v = optVRange;
}

static void applyThemeToWindow();

static void applySetting(int i) {
    double v = settingsP[i].v;
    switch (i) {
    case 0: sim.dt = std::clamp(v, 1e-9, 0.1); sim.markDirty(); scopeClear(); break;
    case 1: optVRange = std::max(0.0, v); break;
    }
    syncSettings();
    markDirty();
}

// ================================================================ predvolby (register) a tema podla systemu
static const wchar_t* kRegKey = L"Software\\EleCircuit";

static DWORD regDword(HKEY root, const wchar_t* key, const wchar_t* name, DWORD def) {
    DWORD v = 0, sz = sizeof v;
    if (RegGetValueW(root, key, name, RRF_RT_REG_DWORD, nullptr, &v, &sz) == ERROR_SUCCESS) return v;
    return def;
}

static void loadPrefs() {
    LANGID ui = PRIMARYLANGID(GetUserDefaultUILanguage());
    DWORD defLang = (ui == LANG_SLOVAK || ui == LANG_CZECH) ? 0 : 1;
    HKEY H = HKEY_CURRENT_USER;
    g_lang = (int)std::min<DWORD>(regDword(H, kRegKey, L"Language", defLang), 1);
    prefMode = (int)std::min<DWORD>(regDword(H, kRegKey, L"Mode", 0), 1);
    prefTheme = (int)std::min<DWORD>(regDword(H, kRegKey, L"Theme", 0), 2);
    prefAccent = (int)std::min<DWORD>(regDword(H, kRegKey, L"Accent", 0), 1);
    g_symIEC = regDword(H, kRegKey, L"SymbolsANSI", 0) ? 0 : 1;
    optValues = regDword(H, kRegKey, L"ShowValues", 1) != 0;
    optDots = regDword(H, kRegKey, L"CurrentDots", 1) != 0;
    optMeters = regDword(H, kRegKey, L"MeterPanel", 1) != 0;
    g_realMeas = regDword(H, kRegKey, L"RealMeasure", 0) != 0;
    g_baseUnits = regDword(H, kRegKey, L"BaseUnits", 0) != 0;
    optVolt = regDword(H, kRegKey, L"VoltageColors", 1) != 0;
    optWireMode = (int)std::min<DWORD>(2, regDword(H, kRegKey, L"WireColors", optVolt ? 0 : 2));
    optVolt = optWireMode == 0;
}

static void savePrefs() {
    if (testMode) return;
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS) return;
    auto put = [&](const wchar_t* n, DWORD v) { RegSetValueExW(k, n, 0, REG_DWORD, (const BYTE*)&v, sizeof v); };
    put(L"Language", (DWORD)g_lang);
    put(L"Mode", (DWORD)prefMode);
    put(L"Theme", (DWORD)prefTheme);
    put(L"Accent", (DWORD)prefAccent);
    put(L"SymbolsANSI", g_symIEC ? 0 : 1);
    put(L"ShowValues", optValues);
    put(L"CurrentDots", optDots);
    put(L"MeterPanel", optMeters);
    put(L"RealMeasure", g_realMeas);
    put(L"BaseUnits", g_baseUnits);
    put(L"VoltageColors", optVolt);
    put(L"WireColors", (DWORD)optWireMode);
    RegCloseKey(k);
}

// Windows: Nastavenia > Prisposobenie > Farby > Rezim aplikacii
static bool systemIsDark() {
    return regDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", 1) == 0;
}

// farba zvyraznenia Windows (svetlejsi odtien na tmavom pozadi, tmavsi na svetlom)
static bool systemAccent(bool dark, Color& out) {
    BYTE pal[32]; DWORD sz = sizeof pal;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentPalette",
            RRF_RT_REG_BINARY, nullptr, pal, &sz) == ERROR_SUCCESS && sz >= 28) {
        int i = dark ? 1 : 4;
        out = { pal[i * 4] / 255.0f, pal[i * 4 + 1] / 255.0f, pal[i * 4 + 2] / 255.0f, 1 };
        return true;
    }
    DWORD c = 0; sz = sizeof c;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", L"AccentColor", RRF_RT_REG_DWORD, nullptr, &c, &sz) == ERROR_SUCCESS) {
        out = { (c & 255) / 255.0f, ((c >> 8) & 255) / 255.0f, ((c >> 16) & 255) / 255.0f, 1 };
        return true;
    }
    return false;
}

static void setAppDarkMode(bool dark);

// nastavi farby podla predvolieb (pred vytvorenim okna aj pocas behu)
static void computeTheme() {
    bool dark = prefTheme == 0 ? systemIsDark() : prefTheme == 1;
    setTheme(dark);
    Color a;
    if (prefAccent == 0 && systemAccent(dark, a)) {
        T.accent = a;
        float lum = 0.2126f * a.r + 0.7152f * a.g + 0.0722f * a.b;
        T.accentText = lum > 0.55f ? rgb(0x111318) : rgb(0xffffff);
        T.selFill = withA(a, dark ? 0.10f : 0.08f);
        T.selBorder = withA(a, 0.85f);
    }
    setAppDarkMode(dark);
}

// ================================================================ panel vlastnosti (nativne ovladacie prvky)
static LRESULT CALLBACK EditSub(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR);
static void applyCtl(int idx);

static std::wstring paramText(const Param& p) {
    if (p.kind == PK::Text) return p.s;
    return fmtEdit(p.v);
}

static void destroyProps() {
    g_inBuild = true;
    HWND f = GetFocus();
    for (auto& c : pctl) if (c.h == f) { SetFocus(g_hwnd); break; }
    for (auto& c : pctl) if (c.h) DestroyWindow(c.h);
    pctl.clear();
    g_inBuild = false;
}

static void themeCtl(HWND h, bool combo) {
    if (T.dark) SetWindowTheme(h, combo ? L"DarkMode_CFD" : L"DarkMode_Explorer", nullptr);
    else SetWindowTheme(h, L"Explorer", nullptr);
}

static void buildProps(bool force) {
    Element* e = singleSel();
    int cnt = selCount();
    int sigU = e ? e->uid : -1;
    if (!force && cnt == propSigCount && sigU == propSigUid) return;
    propSigCount = cnt; propSigUid = sigU;
    destroyProps();
    if (rcProps.w() < 1) return;      // bez praveho panela
    g_inBuild = true;
    float x = rcProps.l + 16 * S, w = rcProps.w() - 32 * S;
    float y = rcProps.t + 64 * S;
    std::vector<Param>* ps = nullptr;
    propSettings = false;
    auto mkEdit = [&](int idx, const std::wstring& txt, bool multi, float hh) {
        DWORD st = WS_CHILD | WS_VISIBLE | WS_TABSTOP | (multi ? (ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | WS_VSCROLL) : ES_AUTOHSCROLL);
        HWND h = CreateWindowExW(0, L"EDIT", txt.c_str(), st, (int)(x + 8 * S), (int)(y + 22 * S + 5 * S), (int)(w - 16 * S), (int)(hh - 10 * S),
            g_hwnd, (HMENU)(INT_PTR)(2000 + idx), g_inst, nullptr);
        SendMessageW(h, WM_SETFONT, (WPARAM)hUiFont, TRUE);
        SendMessageW(h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(2, 2));
        SetWindowSubclass(h, EditSub, idx, 0);
        themeCtl(h, false);
        return h;
    };
    if (e) {
        // hodnoty sa upravuju v okne Vlastnosti (dvojklik / tlacidlo), panel ukazuje len merania
        y = rcProps.t + 78 * S;
        if (*e->info().prefix || !e->params.empty()) y += 44 * S;
    } else if (cnt == 0) {
        syncSettings();
        ps = &settingsP;
        propSettings = true;
    }
    if (ps) {
        for (int i = 0; i < (int)ps->size(); i++) {
            Param& p = (*ps)[i];
            PropCtl pc; pc.pi = i; pc.y = y;
            pc.label = tr(p.label) + (p.unit.empty() ? L"" : L"  [" + p.unit + L"]");
            int idx = (int)pctl.size();
            if (p.kind == PK::Num || p.kind == PK::Text) {
                pc.kind = p.kind == PK::Num ? 1 : 4;
                pc.hgt = p.kind == PK::Text ? 84 * S : 30 * S;
                pc.h = mkEdit(idx, paramText(p), p.kind == PK::Text, pc.hgt);
            } else if (p.kind == PK::Choice) {
                pc.kind = 2; pc.hgt = 30 * S;
                pc.h = CreateWindowExW(0, WC_COMBOBOXW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                    (int)x, (int)(y + 22 * S), (int)w, (int)(300 * S), g_hwnd, (HMENU)(INT_PTR)(2000 + idx), g_inst, nullptr);
                SendMessageW(pc.h, WM_SETFONT, (WPARAM)hUiFont, TRUE);
                for (auto& c : p.choices) SendMessageW(pc.h, CB_ADDSTRING, 0, (LPARAM)tr(c).c_str());
                SendMessageW(pc.h, CB_SETCURSEL, (WPARAM)std::clamp((int)p.v, 0, (int)p.choices.size() - 1), 0);
                themeCtl(pc.h, true);
            } else {
                pc.kind = 3; pc.hgt = 30 * S;
                pc.h = CreateWindowExW(0, TRACKBAR_CLASSW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_NOTICKS | TBS_HORZ,
                    (int)x, (int)(y + 22 * S), (int)w, (int)pc.hgt, g_hwnd, (HMENU)(INT_PTR)(2000 + idx), g_inst, nullptr);
                SendMessageW(pc.h, TBM_SETRANGE, TRUE, MAKELPARAM(0, 1000));
                SendMessageW(pc.h, TBM_SETPOS, TRUE, (LPARAM)std::lround((p.v - p.lo) / (p.hi - p.lo) * 1000));
                themeCtl(pc.h, false);
            }
            pctl.push_back(pc);
            y += 22 * S + pc.hgt + 12 * S;
        }
    }
    propMeasY = y + 4 * S;
    g_inBuild = false;
    markDirty();
}

static void refreshPropTexts(bool all) {
    Element* e = propSettings ? nullptr : singleSel();
    if (!propSettings && !e) return;
    if (propSettings) syncSettings();
    HWND f = GetFocus();
    g_inBuild = true;
    for (auto& c : pctl) {
        if (!all && c.h == f) continue;
        if (c.kind == 0) { if (e) SetWindowTextW(c.h, e->name.c_str()); continue; }
        Param& p = propSettings ? settingsP[c.pi] : e->params[c.pi];
        if (c.kind == 1 || c.kind == 4) {
            wchar_t buf[1024]; GetWindowTextW(c.h, buf, 1024);
            std::wstring t = paramText(p);
            if (t != buf) SetWindowTextW(c.h, t.c_str());
        } else if (c.kind == 2) {
            if ((int)SendMessageW(c.h, CB_GETCURSEL, 0, 0) != (int)p.v) SendMessageW(c.h, CB_SETCURSEL, (WPARAM)(int)p.v, 0);
        } else if (c.kind == 3) {
            SendMessageW(c.h, TBM_SETPOS, TRUE, (LPARAM)std::lround((p.v - p.lo) / (p.hi - p.lo) * 1000));
        }
    }
    g_inBuild = false;
}

static void applyCtl(int idx) {
    if (g_inBuild || idx < 0 || idx >= (int)pctl.size()) return;
    PropCtl& c = pctl[idx];
    Element* e = propSettings ? nullptr : singleSel();
    if (!propSettings && !e) return;
    wchar_t buf[2048];
    if (c.kind == 0) {
        GetWindowTextW(c.h, buf, 2048);
        if (e->name != buf) { pushUndo(); e->name = buf; markDirty(); }
        return;
    }
    Param& p = propSettings ? settingsP[c.pi] : e->params[c.pi];
    bool changed = false;
    if (c.kind == 1) {
        GetWindowTextW(c.h, buf, 2048);
        double v;
        if (!parseSI(buf, v)) {
            MessageBeep(MB_ICONWARNING);
            setStatus(L2(L"Neplatná hodnota. Príklady: 4.7k, 100n, 2,2M, 10u, 4k7", L"Invalid value. Examples: 4.7k, 100n, 2.2M, 10u, 4k7"), true);
            SetWindowTextW(c.h, paramText(p).c_str());
            return;
        }
        if (v != p.v) { if (!propSettings) pushUndo(); p.v = v; changed = true; }
    } else if (c.kind == 4) {
        GetWindowTextW(c.h, buf, 2048);
        std::wstring s;
        for (const wchar_t* q = buf; *q; q++) if (*q != L'\r') s += *q;
        if (s != p.s) { pushUndo(); p.s = s; changed = true; }
    } else if (c.kind == 2) {
        int sel = (int)SendMessageW(c.h, CB_GETCURSEL, 0, 0);
        if (sel >= 0 && sel != (int)p.v) { if (!propSettings) pushUndo(); p.v = sel; changed = true; }
    } else if (c.kind == 3) {
        double v = p.lo + (p.hi - p.lo) * SendMessageW(c.h, TBM_GETPOS, 0, 0) / 1000.0;
        if (v != p.v) { p.v = v; changed = true; if (!propSettings) setModified(); }
    }
    if (!changed) return;
    if (propSettings) applySetting(c.pi);
    else {
        e->onParam(p.key);
        e->refresh();
        sim.needRebuild = true;
        sim.markDirty();
    }
    refreshPropTexts(false);
    markDirty();
}

static LRESULT CALLBACK EditSub(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR) {
    bool multi = (GetWindowLongW(h, GWL_STYLE) & ES_MULTILINE) != 0;
    if (m == WM_KEYDOWN) {
        if (w == VK_RETURN && !multi) { applyCtl((int)id); SendMessageW(h, EM_SETSEL, 0, -1); return 0; }
        if (w == VK_ESCAPE) { refreshPropTexts(true); SetFocus(g_hwnd); return 0; }
        if (w == VK_TAB) {
            int n = (int)pctl.size();
            if (n > 0) {
                int nx = ((int)id + (GetKeyState(VK_SHIFT) < 0 ? n - 1 : 1)) % n;
                SetFocus(pctl[nx].h);
                if (pctl[nx].kind == 1 || pctl[nx].kind == 0) SendMessageW(pctl[nx].h, EM_SETSEL, 0, -1);
            }
            return 0;
        }
    }
    if (m == WM_CHAR && ((w == VK_RETURN && !multi) || w == VK_ESCAPE || w == VK_TAB)) return 0;
    if (m == WM_NCDESTROY) RemoveWindowSubclass(h, EditSub, id);
    return DefSubclassProc(h, m, w, l);
}

// ================================================================ tema
static void setAppDarkMode(bool dark) {
    using FnSetMode = int(WINAPI*)(int);
    using FnFlush = void(WINAPI*)();
    static HMODULE ux = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!ux) return;
    auto setMode = (FnSetMode)GetProcAddress(ux, MAKEINTRESOURCEA(135));
    auto flush = (FnFlush)GetProcAddress(ux, MAKEINTRESOURCEA(136));
    if (setMode) setMode(dark ? 2 : 3);
    if (flush) flush();
}

static HWND g_setWnd = nullptr;     // okno Nastavenia (ak je otvorene)
static const UINT WM_SET_REBUILD = WM_APP + 1;

static void applyThemeToWindow() {
    BOOL dark = T.dark ? TRUE : FALSE;
    DwmSetWindowAttribute(g_hwnd, 20, &dark, sizeof dark);
    setAppDarkMode(T.dark);
    if (hbrEdit) DeleteObject(hbrEdit);
    if (hbrPanel) DeleteObject(hbrPanel);
    hbrEdit = CreateSolidBrush(CR(T.editBg));
    hbrPanel = CreateSolidBrush(CR(T.panel));
    buildProps(true);
    if (g_setWnd) {
        DwmSetWindowAttribute(g_setWnd, 20, &dark, sizeof dark);
        PostMessageW(g_setWnd, WM_SET_REBUILD, 0, 0);
    }
    markDirty();
}

static void applyTheme() { computeTheme(); applyThemeToWindow(); }

static void makeFont() {
    if (hUiFont) DeleteObject(hUiFont);
    hUiFont = CreateFontW(-(int)std::lround(14 * S), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

// ================================================================ rozlozenie
static void layoutToolbar();

static void layout() {
    RECT rc; GetClientRect(g_hwnd, &rc);
    float W = (float)rc.right, H = (float)rc.bottom;
    float th = 48 * S, sh = 28 * S, pw = 236 * S, rw = 0;   // pravy panel vlastnosti je vypnuty
    float sch = showScope ? std::clamp(H * 0.3f, 160 * S, 300 * S) : 0;
    rcTool = { 0, 0, W, th };
    rcStatus = { 0, H - sh, W, H };
    rcPal = { 0, th, pw, H - sh };
    rcProps = { W - rw, th, W, H - sh };
    rcCanvas = { pw, th, W - rw, H - sh - sch };
    rcScope = { pw, H - sh - sch, W - rw, H - sh };
    if (viewTran) {                  // zalozka Priebehy zaberie cele okno pod listou
        RectF none = { -9, -9, -9, -9 };
        rcPal = rcCanvas = rcScope = none;
    }
    layoutToolbar();
    if (viewTran) tranLayout();
}

static void layoutToolbar() {
    tbtns.clear();
    auto menu = [&](int id, const wchar_t* t) { tbtns.push_back({ id, nullptr, t, nullptr, 1, {} }); };
    auto btn = [&](int id, const wchar_t* g, const wchar_t* tip) { tbtns.push_back({ id, g, nullptr, tip, 0, {} }); };
    auto sep = [&]() { tbtns.push_back({ 0, nullptr, nullptr, nullptr, 2, {} }); };
    menu(MENU_FILE, L2(L"Súbor", L"File")); menu(MENU_EDIT, L2(L"Úpravy", L"Edit")); menu(MENU_VIEW, L2(L"Zobraziť", L"View"));
    menu(MENU_SIM, L2(L"Simulácia", L"Simulation")); menu(MENU_HELP, L2(L"Pomocník", L"Help"));
    sep();
    tbtns.push_back({ IDM_VIEW_SCH, nullptr, L2(L"Schéma", L"Schematic"), nullptr, 4, {} });
    tbtns.push_back({ IDM_TRAN, nullptr, L2(L"Priebehy", L"Waveforms"), nullptr, 4, {} });
    sep();
    btn(IDM_UNDO, L"", L2(L"Späť (Ctrl+Z)", L"Undo (Ctrl+Z)"));
    btn(IDM_REDO, L"", L2(L"Znova (Ctrl+Y)", L"Redo (Ctrl+Y)"));
    btn(IDM_ROT, L"", L2(L"Otočiť (R)", L"Rotate (R)"));
    btn(IDM_DEL, L"", L2(L"Zmazať (Del)", L"Delete (Del)"));
    sep();
    btn(IDM_RUN, L"", L2(L"Spustiť / pozastaviť (medzerník)", L"Run / pause (Space)"));
    btn(IDM_STEP, L"", L2(L"Jeden krok (.)", L"Single step (.)"));
    btn(IDM_RESET, L"", L2(L"Reset simulácie (Ctrl+R)", L"Reset simulation (Ctrl+R)"));
    sep();
    btn(IDM_FIT, L"", L2(L"Prispôsobiť zobrazenie (Home)", L"Fit view (Home)"));
    btn(IDM_SCOPE, L"", L2(L"Osciloskop", L"Oscilloscope"));
    sep();
    btn(IDM_SETTINGS, L"\xE713", L2(L"Nastavenia (Ctrl+,)", L"Settings (Ctrl+,)"));   // ozubene koliesko
    float x = 10 * S, cy = rcTool.h() / 2;
    for (auto& b : tbtns) {
        float w;
        if (b.kind == 1) w = g_g.dMeasure(b.text, 14 * S).x + 22 * S;
        else if (b.kind == 4) w = g_g.dMeasure(b.text, 14 * S, true).x + 30 * S;
        else if (b.kind == 2) w = 13 * S;
        else if (b.kind == 3) w = 200 * S;
        else w = 36 * S;
        b.r = { x, cy - 17 * S, x + w, cy + 17 * S };
        if (b.kind == 3) rcSpeed = { x + 70 * S, cy - 3 * S, x + w - 8 * S, cy + 3 * S };
        x += w + 2 * S;
    }
}

// ================================================================ kreslenie
static void drawCircuit(Gfx& g, const DrawCtx& dc) {
    for (auto& e : sim.elems) if (e->type == ET::Wire) { g.identity(); e->draw(g, dc); }
    for (auto& e : sim.elems) if (e->type != ET::Wire) { g.identity(); e->draw(g, dc); }
    g.identity();
    if (!sim.needRebuild) {
        for (auto& p : sim.pinfo) {
            if (p.count >= 3) g.fillCircle(PtF(p.p), 0.2f, dc.wireMode == 1 ? nodeColor(p.node) : dc.showVolt ? voltColor(sim.V(p.node), dc.vRange) : T.element);
            else if (p.count == 1 && !p.ground) g.circle(PtF(p.p), 0.2f, T.open, 0.07f);
        }
    }
}

static void drawIconBtn(const TBtn& b, bool hover, bool active) {
    if (active) g_g.dRound(b.r, 6 * S, withA(T.accent, 0.22f), 0, true);
    else if (hover) g_g.dRound(b.r, 6 * S, T.panel3, 0, true);
    PtF c = { (b.r.l + b.r.r) / 2, (b.r.t + b.r.b) / 2 };
    Color col = active ? T.accent : T.text;
    if (g_g.hasIcons()) g_g.dText(c, b.glyph, col, 16 * S, AL_C | AL_M, false, true);
    else g_g.dText(c, std::wstring(1, b.tip[0]), col, 14 * S, AL_C | AL_M, true);
}

static void drawToolbar() {
    g_g.dRound(rcTool, 0, T.panel, 0, true);
    g_g.dLine({ rcTool.l, rcTool.b - 0.5f }, { rcTool.r, rcTool.b - 0.5f }, T.border, 1);
    for (int i = 0; i < (int)tbtns.size(); i++) {
        TBtn& b = tbtns[i];
        bool hov = i == tbHover;
        if (b.kind == 4) {             // zalozka Schema / Priebehy
            bool act = (b.id == IDM_TRAN) == viewTran;
            if (act) g_g.dRound(b.r, 6 * S, withA(T.accent, 0.18f), 0, true);
            else if (hov) g_g.dRound(b.r, 6 * S, T.panel3, 0, true);
            if (act) g_g.dRound({ b.r.l + 8 * S, b.r.b - 3 * S, b.r.r - 8 * S, b.r.b }, 1.5f * S, T.accent, 0, true);
            g_g.dText({ (b.r.l + b.r.r) / 2, (b.r.t + b.r.b) / 2 }, b.text, act ? T.accent : T.text, 14 * S, AL_C | AL_M, true);
        } else if (b.kind == 1) {
            if (hov) g_g.dRound(b.r, 6 * S, T.panel3, 0, true);
            g_g.dText({ (b.r.l + b.r.r) / 2, (b.r.t + b.r.b) / 2 }, b.text, T.text, 14 * S, AL_C | AL_M);
        } else if (b.kind == 2) {
            float x = (b.r.l + b.r.r) / 2;
            g_g.dLine({ x, b.r.t + 6 * S }, { x, b.r.b - 6 * S }, T.border, 1);
        } else if (b.kind == 3) {
            g_g.dText({ b.r.l + 4 * S, (b.r.t + b.r.b) / 2 }, L2(L"Rýchlosť", L"Speed"), T.textDim, 13 * S, AL_L | AL_M);
            RectF tr = rcSpeed;
            g_g.dRound(tr, 3 * S, T.panel3, 0, true);
            float kx = tr.l + tr.w() * speedS;
            g_g.dRound({ tr.l, tr.t, kx, tr.b }, 3 * S, T.accent, 0, true);
            g_g.dCircle({ kx, (tr.t + tr.b) / 2 }, 7 * S, T.accent, 0, true);
            g_g.dCircle({ kx, (tr.t + tr.b) / 2 }, 3 * S, T.accentText, 0, true);
        } else {
            bool act = (b.id == IDM_RUN && running) || (b.id == IDM_SCOPE && showScope);
            TBtn bb = b;
            if (b.id == IDM_RUN) bb.glyph = running ? L"" : L"";
            drawIconBtn(bb, hov, act);
        }
    }
}

static void buildPalRows() {
    palRows.clear();
    float y = palTop() - palScroll;
    float x = rcPal.l + 8 * S, r = rcPal.r - 8 * S;
    for (auto cat : kCats) {
        std::vector<ET> items;
        for (int t = 0; t < (int)ET::COUNT; t++) {
            const ElemInfo& in = elemInfo((ET)t);
            if (wcscmp(in.cat, cat) != 0) continue;
            if (basicMode() && !isBasicElem((ET)t)) continue;
            items.push_back((ET)t);
        }
        if (items.empty()) continue;          // v rezime Basic sa cela kategoria skryje
        palRows.push_back({ true, cat, ET::COUNT, { x, y, r, y + 30 * S } });
        y += 30 * S;
        if (palCollapsed.count(cat)) continue;
        for (ET t : items) {
            palRows.push_back({ false, cat, t, { x, y, r, y + 32 * S } });
            y += 32 * S;
        }
        y += 4 * S;
    }
    palContentH = y + palScroll - palTop();
}

static Element* protoFor(ET t) {
    auto it = palProto.find((int)t);
    if (it != palProto.end()) return it->second.get();
    auto e = createElement(t);
    const ElemInfo& in = elemInfo(t);
    e->p1 = { 0, 0 };
    e->p2 = in.twoPt ? Pt{ in.dx, in.dy } : Pt{ 0, 0 };
    if (t == ET::Wire) e->p2 = { 3, 0 };
    if (t == ET::Ground || t == ET::Rail) e->p2 = { 0, t == ET::Ground ? 1 : -1 };
    Element* p = e.get();
    palProto[(int)t] = std::move(e);
    return p;
}

static void drawElemIcon(ET t, RectF box) {
    Element* e = protoFor(t);
    RectF b = e->bounds();
    if (t == ET::Ground) b = { -0.9f, -0.2f, 0.9f, 1.8f };
    float sc = std::min(box.w() / std::max(b.w(), 0.5f), box.h() / std::max(b.h(), 0.5f));
    sc = std::min(sc, 9 * S);
    g_g.vs = sc;
    g_g.vx = (box.l + box.r) / 2 - (b.l + b.r) / 2 * sc;
    g_g.vy = (box.t + box.b) / 2 - (b.t + b.b) / 2 * sc;
    DrawCtx dc; dc.icon = true; dc.showVolt = false; dc.showDots = false; dc.showValues = false;
    g_g.identity();
    e->draw(g_g, dc);
    g_g.identity();
}

static void drawPalette() {
    g_g.dRound(rcPal, 0, T.panel, 0, true);
    g_g.dLine({ rcPal.r - 0.5f, rcPal.t }, { rcPal.r - 0.5f, rcPal.b }, T.border, 1);
    g_g.dText({ rcPal.l + 16 * S, rcPal.t + 23 * S }, L2(L"Súčiastky", L"Components"), T.text, 15 * S, AL_L | AL_M, true);
    if (tool != ET::COUNT) g_g.dText({ rcPal.r - 14 * S, rcPal.t + 23 * S }, L2(L"Esc = koniec", L"Esc = done"), T.textDim, 11 * S, AL_R | AL_M);
    // prepinac rezimu Basic / Extended
    {
        PtF mp = { (float)mouse.x, (float)mouse.y };
        RectF box = { rcPal.l + 12 * S, rcPal.t + 42 * S, rcPal.r - 12 * S, rcPal.t + 70 * S };
        float half = (box.l + box.r) / 2;
        rcModeBasic = { box.l + 3 * S, box.t + 3 * S, half, box.b - 3 * S };
        rcModeExt = { half, box.t + 3 * S, box.r - 3 * S, box.b - 3 * S };
        g_g.dRound(box, 7 * S, T.panel2, 0, true);
        g_g.dRound(box, 7 * S, T.border, 1, false);
        for (int i = 0; i < 2; i++) {
            RectF rr = i == 0 ? rcModeBasic : rcModeExt;
            bool act = (i == 0) == basicMode();
            if (act) g_g.dRound(rr, 5 * S, T.accent, 0, true);
            else if (rr.contains(mp)) g_g.dRound(rr, 5 * S, T.panel3, 0, true);
            g_g.dText({ (rr.l + rr.r) / 2, (rr.t + rr.b) / 2 }, i == 0 ? L"Basic" : L"Extended",
                act ? T.accentText : T.text, 12.5f * S, AL_C | AL_M, act);
        }
    }
    buildPalRows();
    RectF clip = { rcPal.l, palTop() - 4 * S, rcPal.r - 1, rcPal.b };
    g_g.dPushClip(clip);
    for (auto& r : palRows) {
        if (r.r.b < clip.t || r.r.t > clip.b) continue;
        bool hov = mouseIn == false && r.r.contains({ (float)mouse.x, (float)mouse.y }) && clip.contains({ (float)mouse.x, (float)mouse.y });
        if (r.header) {
            bool col = palCollapsed.count(r.cat) > 0;
            g_g.dText({ r.r.l + 8 * S, (r.r.t + r.r.b) / 2 + 2 * S }, col ? L"›" : L"⌄", T.textDim, 14 * S, AL_C | AL_M, true);
            g_g.dText({ r.r.l + 20 * S, (r.r.t + r.r.b) / 2 + 2 * S }, tr(r.cat), hov ? T.text : T.textDim, 12.5f * S, AL_L | AL_M, true);
        } else {
            bool active = tool == r.type;
            if (active) g_g.dRound(r.r, 6 * S, withA(T.accent, 0.20f), 0, true);
            else if (hov) g_g.dRound(r.r, 6 * S, T.panel3, 0, true);
            RectF ib = { r.r.l + 8 * S, r.r.t + 4 * S, r.r.l + 38 * S, r.r.b - 4 * S };
            drawElemIcon(r.type, ib);
            g_g.dText({ r.r.l + 48 * S, (r.r.t + r.r.b) / 2 }, elemInfo(r.type).name, active ? T.accent : T.text, 13.5f * S, AL_L | AL_M, active);
        }
    }
    g_g.dPopClip();
}

// ================================================================ prechodovy dej (transient) - zalozka Priebehy
// Obvod sa vypocita od t = 0 po zadany cas (nie v realnom case) a priebehy vsetkych voltmetrov,
// amperetrov a priebehov z osciloskopu sa nakreslia do spolocneho grafu s osami a kurzorom.
static double tranStep() { return tranStepSet > 0 ? tranStepSet : sim.dt; }
static double tranScreen() { return tranScreenSet > 0 ? tranScreenSet : tdiv() * 10; }

static bool runTransient(double tStop, double dt, std::wstring& err) {
    scopeBind();
    struct Src { Element* el; int qty; Color col; };
    std::vector<Src> src;
    int ci = 0;
    for (auto& e : sim.elems)                      // vsetky voltmetre a amperetre
        if (e->type == ET::Voltmeter || e->type == ET::Ammeter) src.push_back({ e.get(), e->type == ET::Ammeter ? 1 : 0, kTraceCol[ci++ % 6] });
    for (auto& t : traces) {                       // + priebehy pridane do osciloskopu
        if (!t.el) continue;
        bool dup = false;
        for (auto& s : src) if (s.el == t.el && s.qty == t.qty) dup = true;
        if (!dup) src.push_back({ t.el, t.qty, kTraceCol[ci++ % 6] });
    }
    if (src.empty()) {
        err = L2(L"Nie je čo zobraziť. Pridajte do obvodu voltmeter alebo ampérmeter, alebo pravým tlačidlom na súčiastke pridajte priebeh do osciloskopu.",
                 L"Nothing to plot. Add a voltmeter or ammeter, or right-click a component and add a trace to the oscilloscope.");
        return false;
    }
    if (!(tStop > 0) || !(dt > 0)) { err = L2(L"Čas aj krok musia byť kladné.", L"Time and step must be positive."); return false; }
    if (tStop / dt > 2e7) { err = L2(L"Príliš veľa krokov (viac ako 20 miliónov). Zväčšite krok výpočtu alebo skráťte čas.", L"Too many steps (over 20 million). Increase the calculation step or shorten the time."); return false; }
    // nastavenia priebehov (posun, nasobok, viditelnost) sa zachovaju
    std::vector<TranSer> old = tran.ser;
    running = false;
    double oldDt = sim.dt;
    sim.dt = std::clamp(dt, 1e-9, 0.1);
    sim.error.clear();
    sim.reset();
    scopeClear();
    tran.t.clear(); tran.ser.clear();
    tran.tStop = tStop; tran.dt = sim.dt;
    for (auto& s : src) {
        TranSer ts; ts.uid = s.el->uid; ts.qty = s.qty; ts.col = s.col;
        std::wstring n = s.el->name.empty() ? std::wstring(s.el->info().name) : s.el->name;
        bool meter = (s.el->type == ET::Voltmeter && s.qty == 0) || (s.el->type == ET::Ammeter && s.qty == 1);
        ts.name = meter ? n : n + (s.qty == 0 ? L": U" : s.qty == 1 ? L": I" : L": P");
        for (auto& o : old) if (o.uid == ts.uid && o.qty == ts.qty) { ts.offset = o.offset; ts.mult = o.mult; ts.visible = o.visible; ts.col = o.col; }
        tran.ser.push_back(ts);
    }
    auto value = [](const Src& s) { return s.qty == 0 ? s.el->scopeV() : s.qty == 1 ? s.el->scopeI() : s.el->power(); };
    const int NS = 20000;
    double iv = tStop / NS, next = 0;
    HCURSOR oldCur = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    bool ok = true;
    while (sim.t < tStop - sim.dt * 0.5) {
        if (!sim.step()) { ok = false; break; }
        if (sim.t + 1e-15 >= next) {
            tran.t.push_back((float)sim.t);
            for (size_t i = 0; i < src.size(); i++) tran.ser[i].v.push_back((float)value(src[i]));
            next = sim.t + iv * 0.999;
        }
    }
    SetCursor(oldCur);
    sim.syncDisplay();
    sim.dt = oldDt;                    // krok bezneho behu sa nemeni
    sim.markDirty();
    if (!ok && tran.t.size() < 2) { err = tr(sim.error); tran.active = false; return false; }
    tran.active = true;
    tranKey = sim.serialize(false);
    if (tranSel >= (int)tran.ser.size()) tranSel = 0;
    tranX0 = 0; tranX1 = tStop; tranYManual = false;
    if (tranCurT > tStop) tranCurT = -1;
    setStatus(L2(L"Priebehy vypočítané: 0 … ", L"Waveforms computed: 0 … ") + fmtSI(sim.t, L"s") + L2(L"  (krokov: ", L"  (steps: ") +
        std::to_wstring((long long)std::llround(sim.t / tran.dt)) + L")");
    markDirty();
    return true;
}

static void tranSyncEdits();
static void tranCompute() {
    std::wstring err;
    if (!runTransient(tranScreen(), tranStep(), err)) { tran.active = false; tran.t.clear(); tran.ser.clear(); setStatus(err, true); }
    tranSyncEdits();
    markDirty();
}

static void saveTranCsv() {
    if (!tran.active) return;
    std::wstring path;
    if (!fileDialog(true, path, L2(L"CSV tabuľka (*.csv)\0*.csv\0", L"CSV table (*.csv)\0*.csv\0"), L"csv")) return;
    std::ofstream f(path, std::ios::binary);
    if (!f) { setStatus(L2(L"Súbor sa nepodarilo uložiť.", L"Could not save the file."), true); return; }
    auto num = [](double v) {
        char b[64]; snprintf(b, sizeof b, "%.6g", v);
        std::string s = b;
        if (g_lang == 0) for (auto& c : s) if (c == '.') c = ',';      // slovensky Excel: desatinna ciarka
        return s;
    };
    f << "\xEF\xBB\xBF" << "t [s]";
    for (auto& s : tran.ser) f << ";" << toUtf8(s.name) << " [" << (s.qty == 0 ? "V" : s.qty == 1 ? "A" : "W") << "]";
    f << "\r\n";
    for (size_t i = 0; i < tran.t.size(); i++) {
        f << num(tran.t[i]);
        for (auto& s : tran.ser) f << ";" << num(i < s.v.size() ? s.v[i] : 0);
        f << "\r\n";
    }
    setStatus(L2(L"Uložené: ", L"Saved: ") + path);
}

// hodnota priebehu v case t (linearna interpolacia)
static double tranValueAt(const TranSer& s, double t) {
    if (tran.t.empty() || s.v.empty()) return 0;
    size_t i = std::lower_bound(tran.t.begin(), tran.t.end(), (float)t) - tran.t.begin();
    if (i == 0) return s.v[0];
    if (i >= tran.t.size() || i >= s.v.size()) return s.v[std::min(s.v.size(), tran.t.size()) - 1];
    double t0 = tran.t[i - 1], t1 = tran.t[i];
    double a = t1 > t0 ? (t - t0) / (t1 - t0) : 0;
    return s.v[i - 1] + (s.v[i] - s.v[i - 1]) * a;
}

static double niceStep(double range, int n) {
    if (!(range > 0)) return 1;
    double raw = range / n, p = std::pow(10.0, std::floor(std::log10(raw))), m = raw / p;
    return (m < 1.5 ? 1 : m < 3.5 ? 2 : m < 7.5 ? 5 : 10) * p;
}

static void tranAutoY(double& lo, double& hi) {
    lo = 1e300; hi = -1e300;
    for (auto& s : tran.ser) {
        if (!s.visible) continue;
        for (float v : s.v) { double y = v * s.mult + s.offset; lo = std::min(lo, y); hi = std::max(hi, y); }
    }
    if (lo > hi) { lo = -1; hi = 1; }
    double span = hi - lo, mag = std::max(std::fabs(lo), std::fabs(hi));
    if (span < mag * 0.02 + 1e-12) { double c = (lo + hi) / 2, h = std::max(mag * 0.1, 1e-6); lo = c - h; hi = c + h; span = hi - lo; }
    lo -= span * 0.08; hi += span * 0.08;
}

// ---------------------------------------------------------------- nativne polia (krok, cas, posun, nasobok)
static LRESULT CALLBACK TranEditSub(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    if (m == WM_KEYDOWN && w == VK_RETURN) { SetFocus(g_hwnd); return 0; }     // potvrdenie = strata fokusu
    if (m == WM_KEYDOWN && w == VK_ESCAPE) { tranSyncEdits(); SetFocus(g_hwnd); return 0; }
    if (m == WM_CHAR && (w == L'\r' || w == 27)) return 0;
    return DefSubclassProc(h, m, w, l);
}

static void tranSyncEdits() {
    if (!hTrEdit[0]) return;
    auto set = [](HWND h, const std::wstring& s) { if (GetFocus() != h) SetWindowTextW(h, s.c_str()); };
    set(hTrEdit[0], fmtSI(tranStep(), L"s"));
    set(hTrEdit[1], fmtSI(tranScreen(), L"s"));
    bool has = tranSel < (int)tran.ser.size();
    set(hTrEdit[2], has ? fmtSI(tran.ser[tranSel].offset, L"") : L"");
    set(hTrEdit[3], has ? fmtSI(tran.ser[tranSel].mult, L"") : L"");
    EnableWindow(hTrEdit[2], has); EnableWindow(hTrEdit[3], has);
}

static void tranApplyEdit(int i) {
    if (!hTrEdit[i]) return;
    wchar_t buf[128]; GetWindowTextW(hTrEdit[i], buf, 128);
    double v;
    if (!parseSI(buf, v)) { MessageBeep(MB_ICONWARNING); tranSyncEdits(); return; }
    if (i == 0 && v > 0 && std::fabs(v - tranStep()) > 1e-15) { tranStepSet = v; tranCompute(); }
    else if (i == 1 && v > 0 && std::fabs(v - tranScreen()) > 1e-15) { tranScreenSet = v; tranCompute(); }
    else if (i >= 2 && tranSel < (int)tran.ser.size()) {
        if (i == 2) tran.ser[tranSel].offset = v; else tran.ser[tranSel].mult = v;
        tranYManual = false;
    }
    tranSyncEdits();
    markDirty();
}

static void tranDestroyEdits() {
    for (HWND& h : hTrEdit) if (h) { if (GetFocus() == h) SetFocus(g_hwnd); DestroyWindow(h); h = nullptr; }
}

static void tranLayout() {
    RECT rc; GetClientRect(g_hwnd, &rc);
    float W = (float)rc.right, H = (float)rc.bottom;
    RectF v = { 0, rcTool.b, W, H - 28 * S };
    float rows = (float)std::max<size_t>(1, tran.ser.size());
    rcTranTop = { v.l, v.t, v.r, v.t + 10 * S + 24 * S + 2 * S + rows * 22 * S + 10 * S };
    rcTranPlot = { v.l + 64 * S, rcTranTop.b + 14 * S, v.r - 18 * S, v.b - 30 * S };
}

static void setView(bool tv) {
    if (tv == viewTran) return;
    viewTran = tv;
    if (tv) {
        running = false;
        destroyProps();
        layout();
        if (!tran.active || tranKey != sim.serialize(false)) tranCompute();
        tranLayout();
    } else {
        tranDestroyEdits();
        layout();
        buildProps(true);
    }
    markDirty();
}

// ---------------------------------------------------------------- kreslenie zalozky Priebehy
static void drawTranView() {
    PtF mp = { (float)mouse.x, (float)mouse.y };
    RectF top = rcTranTop;
    g_g.dRound(top, 0, T.panel, 0, true);
    g_g.dLine({ top.l, top.b - 0.5f }, { top.r, top.b - 0.5f }, T.border, 1);
    float x0 = top.l + 16 * S, y0 = top.t + 10 * S;
    // tabulka hodnot pri kurzore
    float tx = x0, tw = 380 * S;
    double tc = tranCurT >= 0 ? tranCurT : (tran.t.empty() ? 0 : tran.t.back());
    RectF hdr = { tx, y0, tx + tw, y0 + 24 * S };
    g_g.dRound(hdr, 5 * S, T.panel3, 0, true);
    g_g.dText({ tx + 10 * S, (hdr.t + hdr.b) / 2 }, L2(L"Priebeh", L"Trace"), T.textDim, 12 * S, AL_L | AL_M, true);
    g_g.dText({ tx + tw - 10 * S, (hdr.t + hdr.b) / 2 }, L"t = " + fmtSI(tc, L"s", 4), T.text, 12 * S, AL_R | AL_M, true);
    trRows.clear(); trEyes.clear();
    float ry = hdr.b + 2 * S;
    for (int i = 0; i < (int)tran.ser.size(); i++) {
        auto& s = tran.ser[i];
        RectF rr = { tx, ry, tx + tw, ry + 22 * S };
        bool sel = i == tranSel;
        if (sel) g_g.dRound(rr, 4 * S, withA(T.accent, 0.20f), 0, true);
        else if (rr.contains(mp)) g_g.dRound(rr, 4 * S, withA(T.accent, 0.08f), 0, true);
        RectF eye = { rr.l + 6 * S, rr.t + 4 * S, rr.l + 34 * S, rr.b - 4 * S };
        g_g.dRound(eye, 3 * S, s.visible ? s.col : withA(s.col, 0.0f), 0, true);
        g_g.dRound(eye, 3 * S, s.col, 1.5f * S, false);
        g_g.dText({ rr.l + 44 * S, (rr.t + rr.b) / 2 }, s.name, s.visible ? T.text : T.textDim, 12.5f * S, AL_L | AL_M, true);
        g_g.dText({ rr.r - 10 * S, (rr.t + rr.b) / 2 }, fmtSI(tranValueAt(s, tc), traceUnit(s.qty), 4), s.visible ? T.text : T.textDim, 12.5f * S, AL_R | AL_M);
        trRows.push_back(rr); trEyes.push_back(eye);
        ry += 22 * S;
    }
    if (tran.ser.empty())
        g_g.dText({ tx + 10 * S, ry + 11 * S }, L2(L"Pridajte voltmeter alebo ampérmeter.", L"Add a voltmeter or ammeter."), T.textDim, 12 * S, AL_L | AL_M);

    // graf
    RectF pl = rcTranPlot;
    g_g.dRound({ top.l, top.b, top.r, rcStatus.t }, 0, T.canvas, 0, true);
    g_g.dRound(pl, 0, T.scopeBg, 0, true);
    if (!tran.active || tran.t.empty()) {
        g_g.dText({ (pl.l + pl.r) / 2, (pl.t + pl.b) / 2 }, L2(L"Žiadne priebehy – pridajte do obvodu voltmeter alebo ampérmeter a stlačte F5.",
            L"No waveforms – add a voltmeter or ammeter to the circuit and press F5."), T.textDim, 14 * S, AL_C | AL_M);
        return;
    }
    double x0t = tranX0, x1t = std::max(tranX1, tranX0 + 1e-15);
    double ylo, yhi;
    if (tranYManual) { ylo = tranY0; yhi = tranY1; } else tranAutoY(ylo, yhi);
    auto X = [&](double t) { return pl.l + (float)((t - x0t) / (x1t - x0t)) * pl.w(); };
    auto Y = [&](double v) { return pl.b - (float)((v - ylo) / (yhi - ylo)) * pl.h(); };
    // mriezka a osi
    double ys = niceStep(yhi - ylo, 8);
    for (double yv = std::ceil(ylo / ys) * ys; yv <= yhi + ys * 1e-6; yv += ys) {
        float yy = Y(yv);
        bool zero = std::fabs(yv) < ys * 1e-6;
        g_g.dLine({ pl.l, yy }, { pl.r, yy }, zero ? withA(T.text, 0.45f) : T.scopeGrid, zero ? 1.5f : 1);
        g_g.dText({ pl.l - 8 * S, yy }, fmtSI(zero ? 0.0 : yv, L"", 3), T.textDim, 11.5f * S, AL_R | AL_M);
    }
    double xs = niceStep(x1t - x0t, 10);
    for (double xv = std::ceil(x0t / xs) * xs; xv <= x1t + xs * 1e-6; xv += xs) {
        float xx = X(xv);
        g_g.dLine({ xx, pl.t }, { xx, pl.b }, T.scopeGrid, 1);
        g_g.dText({ xx, pl.b + 14 * S }, fmtSI(std::fabs(xv) < xs * 1e-6 ? 0.0 : xv, L"s", 3), T.textDim, 11.5f * S, AL_C | AL_M);
    }
    g_g.dRound(pl, 0, T.border, 1, false);
    g_g.dPushClip(pl);
    // priebehy (len body vo viditelnom useku)
    size_t i0 = std::lower_bound(tran.t.begin(), tran.t.end(), (float)x0t) - tran.t.begin();
    size_t i1 = std::upper_bound(tran.t.begin(), tran.t.end(), (float)x1t) - tran.t.begin();
    if (i0 > 0) i0--;
    if (i1 < tran.t.size()) i1++;
    for (int k = 0; k < (int)tran.ser.size(); k++) {
        auto& s = tran.ser[k];
        if (!s.visible) continue;
        std::vector<PtF> pts; pts.reserve(i1 - i0);
        for (size_t i = i0; i < i1 && i < s.v.size(); i++) pts.push_back({ X(tran.t[i]), Y(s.v[i] * s.mult + s.offset) });
        if (pts.size() >= 2) g_g.dPolyline(pts.data(), (int)pts.size(), s.col, (k == tranSel ? 2.4f : 1.8f) * S, false);
    }
    // kurzor
    if (tranCurT >= x0t && tranCurT <= x1t) {
        float cx = X(tranCurT);
        g_g.dLine({ cx, pl.t }, { cx, pl.b }, withA(T.text, 0.55f), 1);
        PtF d[5] = { { cx, pl.t + 2 * S }, { cx + 6 * S, pl.t + 8 * S }, { cx, pl.t + 14 * S }, { cx - 6 * S, pl.t + 8 * S }, { cx, pl.t + 2 * S } };
        g_g.dPolyline(d, 5, T.text, 1.5f * S, false);
        for (auto& s : tran.ser) {
            if (!s.visible) continue;
            float cy = Y(tranValueAt(s, tranCurT) * s.mult + s.offset);
            g_g.dCircle({ cx, cy }, 3.5f * S, s.col, 0, true);
        }
    }
    // pomocna ciara pod mysou
    if (pl.contains(mp) && !tranDragCursor) g_g.dLine({ mp.x, pl.t }, { mp.x, pl.b }, withA(T.text, 0.18f), 1);
    g_g.dPopClip();
}

// ---------------------------------------------------------------- mys a klavesy v zalozke Priebehy
static double tranTimeAtX(float x) {
    RectF pl = rcTranPlot;
    double t = tranX0 + (x - pl.l) / pl.w() * (tranX1 - tranX0);
    return std::clamp(t, 0.0, tran.tStop);
}
static void tranFit() { tranX0 = 0; tranX1 = tran.tStop > 0 ? tran.tStop : tranScreen(); tranYManual = false; markDirty(); }

static void tranLDown(PtF mp, bool dbl) {
    if (trBtnRun.contains(mp)) { tranCompute(); return; }
    if (trBtnFit.contains(mp)) { tranFit(); return; }
    if (trBtnCsv.contains(mp)) { saveTranCsv(); return; }
    if (trBtnBack.contains(mp)) { setView(false); return; }
    for (size_t i = 0; i < trRows.size(); i++) {
        if (trEyes[i].contains(mp)) { tran.ser[i].visible = !tran.ser[i].visible; tranYManual = false; markDirty(); return; }
        if (trRows[i].contains(mp)) { tranSel = (int)i; tranSyncEdits(); markDirty(); return; }
    }
    if (rcTranPlot.contains(mp) && tran.active) {
        if (dbl) { tranFit(); return; }
        tranCurT = tranTimeAtX(mp.x);
        tranDragCursor = true;
        SetCapture(g_hwnd);
        markDirty();
    }
}

static void tranWheel(PtF mp, int d, bool ctrl) {
    if (!tran.active || !rcTranPlot.contains(mp)) return;
    double f = d > 0 ? 1 / 1.25 : 1.25;
    if (ctrl) {                        // Ctrl + koliesko = zvacsenie zvislej osi
        double lo, hi;
        if (tranYManual) { lo = tranY0; hi = tranY1; } else tranAutoY(lo, hi);
        double yc = lo + (rcTranPlot.b - mp.y) / rcTranPlot.h() * (hi - lo);
        tranY0 = yc - (yc - lo) * f; tranY1 = yc + (hi - yc) * f; tranYManual = true;
    } else {                           // koliesko = zvacsenie casovej osi okolo mysi
        double tc = tranX0 + (mp.x - rcTranPlot.l) / rcTranPlot.w() * (tranX1 - tranX0);
        double a = tc - (tc - tranX0) * f, b = tc + (tranX1 - tc) * f;
        if (b - a < tran.dt * 4) return;
        if (b - a > tran.tStop) { a = 0; b = tran.tStop; }
        if (a < 0) { b -= a; a = 0; }
        if (b > tran.tStop) { a -= b - tran.tStop; b = tran.tStop; }
        tranX0 = std::max(0.0, a); tranX1 = b;
    }
    markDirty();
}

static void tranPan(float dx, float dy) {
    if (!tran.active) return;
    double span = tranX1 - tranX0;
    double sh = -dx / rcTranPlot.w() * span;
    sh = std::clamp(sh, -tranX0, tran.tStop - tranX1);
    tranX0 += sh; tranX1 += sh;
    if (dy != 0) {
        double lo, hi;
        if (tranYManual) { lo = tranY0; hi = tranY1; } else tranAutoY(lo, hi);
        double v = dy / rcTranPlot.h() * (hi - lo);
        tranY0 = lo + v; tranY1 = hi + v; tranYManual = true;
    }
    markDirty();
}

static void drawScope() {
    if (!showScope) return;
    RectF r = rcScope;
    g_g.dRound(r, 0, T.panel, 0, true);
    g_g.dLine({ r.l, r.t + 0.5f }, { r.r, r.t + 0.5f }, T.border, 1);
    float hy = r.t + 16 * S;
    g_g.dText({ r.l + 14 * S, hy }, L2(L"Osciloskop", L"Oscilloscope"), T.text, 14 * S, AL_L | AL_M, true);
    float x = r.l + 120 * S;
    scMinus = { x, hy - 11 * S, x + 24 * S, hy + 11 * S };
    std::wstring td = fmtSI(tdiv(), L"s") + L2(L" / dielik", L" / div");
    float tw = 120 * S;
    scPlus = { x + 28 * S + tw, hy - 11 * S, x + 52 * S + tw, hy + 11 * S };
    PtF mp = { (float)mouse.x, (float)mouse.y };
    for (RectF* b : { &scMinus, &scPlus }) g_g.dRound(*b, 5 * S, b->contains(mp) ? T.panel3 : T.panel2, 0, true);
    g_g.dText({ (scMinus.l + scMinus.r) / 2, hy }, L"−", T.text, 15 * S, AL_C | AL_M, true);
    g_g.dText({ (scPlus.l + scPlus.r) / 2, hy }, L"+", T.text, 15 * S, AL_C | AL_M, true);
    g_g.dText({ scMinus.r + 4 * S + tw / 2, hy }, td, T.text, 13 * S, AL_C | AL_M);
    scClear = { scPlus.r + 12 * S, hy - 11 * S, scPlus.r + 90 * S, hy + 11 * S };
    g_g.dRound(scClear, 5 * S, scClear.contains(mp) ? T.panel3 : T.panel2, 0, true);
    g_g.dText({ (scClear.l + scClear.r) / 2, hy }, L2(L"Vymazať", L"Clear"), T.text, 12.5f * S, AL_C | AL_M);
    scClose = { r.r - 34 * S, hy - 11 * S, r.r - 10 * S, hy + 11 * S };
    g_g.dRound(scClose, 5 * S, scClose.contains(mp) ? T.panel3 : T.panel, 0, true);
    g_g.dText({ (scClose.l + scClose.r) / 2, hy }, L"✕", T.textDim, 12 * S, AL_C | AL_M);

    RectF pl = { r.l + 12 * S, r.t + 34 * S, r.r - 12 * S, r.b - 10 * S };
    scPlot = pl;
    if (pl.h() < 20 || pl.w() < 40) return;
    g_g.dRound(pl, 6 * S, T.scopeBg, 0, true);
    for (int i = 1; i < 10; i++) { float gx = pl.l + pl.w() * i / 10; g_g.dLine({ gx, pl.t }, { gx, pl.b }, T.scopeGrid, i == 5 ? 1.5f : 1); }
    for (int i = 1; i < 8; i++) { float gy = pl.t + pl.h() * i / 8; g_g.dLine({ pl.l, gy }, { pl.r, gy }, T.scopeGrid, i == 4 ? 1.5f : 1); }
    g_g.dRound(pl, 6 * S, T.border, 1, false);
    if (traces.empty()) {
        g_g.dText({ (pl.l + pl.r) / 2, (pl.t + pl.b) / 2 - 9 * S }, L2(L"Žiadne priebehy", L"No traces"), T.textDim, 14 * S, AL_C | AL_M, true);
        g_g.dText({ (pl.l + pl.r) / 2, (pl.t + pl.b) / 2 + 12 * S }, L2(L"Pravým tlačidlom na súčiastku → „Osciloskop: napätie / prúd / výkon“", L"Right-click a component → “Oscilloscope: voltage / current / power”"), T.textDim, 12.5f * S, AL_C | AL_M);
        return;
    }
    double window = tdiv() * 10, tEnd = std::max(sim.t, window);
    g_g.dPushClip(pl);
    bool cursor = pl.contains(mp);
    double tCur = tEnd - (pl.r - mp.x) / pl.w() * window;
    float ly = pl.t + 8 * S;
    struct Leg { std::wstring s; Color col; RectF lr; bool cur; float cy, v; int q; };
    std::vector<Leg> legs;
    for (auto& tr : traces) {
        float lo = 1e30f, hi = -1e30f;
        int n = tr.count;
        std::vector<PtF> pts;
        pts.reserve(n);
        for (int i = 0; i < n; i++) {
            int k = (tr.head - n + i + SCOPE_N) % SCOPE_N;
            if (tr.t[k] < tEnd - window) continue;
            lo = std::min(lo, tr.v[k]); hi = std::max(hi, tr.v[k]);
        }
        if (lo > hi) { lo = hi = 0; }
        float span = hi - lo;
        float mag = std::max(std::fabs(hi), std::fabs(lo));
        if (span < mag * 0.02f + 1e-9f) { float c = (hi + lo) / 2; float h2 = std::max(mag * 0.05f, 1e-6f); lo = c - h2; hi = c + h2; span = hi - lo; }
        float pad = span * 0.08f;
        lo -= pad; hi += pad;
        auto Y = [&](float v) { return pl.b - (v - lo) / (hi - lo) * pl.h(); };
        float curV = 0; bool haveCur = false; double bestDt = 1e30;
        for (int i = 0; i < n; i++) {
            int k = (tr.head - n + i + SCOPE_N) % SCOPE_N;
            double tt = tr.t[k];
            if (tt < tEnd - window) continue;
            float px = pl.r - (float)((tEnd - tt) / window) * pl.w();
            pts.push_back({ px, Y(tr.v[k]) });
            if (cursor && std::fabs(tt - tCur) < bestDt) { bestDt = std::fabs(tt - tCur); curV = tr.v[k]; haveCur = true; }
        }
        if (lo < 0 && hi > 0) {
            float zy = Y(0);
            g_g.dLine({ pl.l, zy }, { pl.l + 10 * S, zy }, tr.col, 2 * S);
        }
        if (pts.size() >= 2) g_g.dPolyline(pts.data(), (int)pts.size(), tr.col, 1.8f * S, false);
        // legenda
        double now = traceValue(tr);
        std::wstring s = traceName(tr) + L" = " + fmtSI(now, traceUnit(tr.qty)) + L"    [" + fmtSI(lo + pad, traceUnit(tr.qty)) + L" … " + fmtSI(hi - pad, traceUnit(tr.qty)) + L"]";
        PtF ms = g_g.dMeasure(s, 12.5f * S);
        RectF lr = { pl.l + 8 * S, ly, pl.l + 8 * S + ms.x + 42 * S, ly + 20 * S };
        tr.legend = lr;
        legs.push_back({ s, tr.col, lr, haveCur, haveCur ? Y(curV) : 0.0f, curV, tr.qty });
        ly += 22 * S;
    }
    // legenda a kurzor az nad vsetkymi priebehmi
    for (auto& L : legs) {
        RectF lr = L.lr;
        g_g.dRound(lr, 4 * S, withA(T.scopeBg, 0.88f), 0, true);
        g_g.dRound({ lr.l + 6 * S, lr.t + 6 * S, lr.l + 16 * S, lr.t + 14 * S }, 2 * S, L.col, 0, true);
        g_g.dText({ lr.l + 22 * S, lr.t + 10 * S }, L.s, T.text, 12.5f * S, AL_L | AL_M);
        g_g.dText({ lr.r - 10 * S, lr.t + 10 * S }, L"✕", lr.contains(mp) ? T.error : T.textDim, 11 * S, AL_C | AL_M);
    }
    for (auto& L : legs) {
        if (!L.cur) continue;
        g_g.dCircle({ (float)mp.x, L.cy }, 3.5f * S, L.col, 0, true);
        g_g.dText({ (float)mp.x + 8 * S, L.cy - 9 * S }, fmtSI(L.v, traceUnit(L.q)), L.col, 12 * S, AL_L | AL_M, true);
    }
    if (cursor) {
        g_g.dLine({ (float)mp.x, pl.t }, { (float)mp.x, pl.b }, withA(T.text, 0.35f), 1);
        g_g.dText({ (float)mp.x + 6 * S, pl.b - 10 * S }, L"t = " + fmtSI(tCur, L"s", 4), T.textDim, 12 * S, AL_L | AL_M);
    }
    g_g.dPopClip();
}

static void drawProps() {
    RectF r = rcProps;
    g_g.dRound(r, 0, T.panel, 0, true);
    g_g.dLine({ r.l + 0.5f, r.t }, { r.l + 0.5f, r.b }, T.border, 1);
    float x = r.l + 16 * S, w = r.w() - 32 * S;
    Element* e = singleSel();
    int cnt = selCount();
    std::wstring title, sub;
    if (e) { title = e->title(); sub = e->info().help; }
    else if (cnt == 0) { title = L2(L"Nastavenia simulácie", L"Simulation settings"); sub = L2(L"Kliknutím na súčiastku zobrazíte jej vlastnosti.", L"Click a component to see its properties."); }
    else { title = L2(L"Vybraných prvkov: ", L"Selected items: ") + std::to_wstring(cnt); sub = L2(L"R = otočiť, Del = zmazať, Ctrl+C = kopírovať", L"R = rotate, Del = delete, Ctrl+C = copy"); }
    g_g.dTextBox({ x, r.t + 12 * S, x + w, r.t + 34 * S }, title, T.text, 15 * S, AL_L | AL_T, true);
    g_g.dTextBox({ x, r.t + 34 * S, x + w, r.t + (e ? 74 : 62) * S }, sub, T.textDim, 12 * S, AL_L | AL_T);
    propBtns.clear();
    if (e && (*e->info().prefix || !e->params.empty())) {
        RectF b = { x, r.t + 78 * S, x + w, r.t + 110 * S };
        PtF mp = { (float)mouse.x, (float)mouse.y };
        bool hv = b.contains(mp);
        g_g.dRound(b, 6 * S, hv ? T.accent : T.panel2, 0, true);
        g_g.dText({ (b.l + b.r) / 2, (b.t + b.b) / 2 }, L2(L"✎  Upraviť hodnoty…   (dvojklik)", L"✎  Edit values…   (double-click)"),
            hv ? T.accentText : T.text, 12.5f * S, AL_C | AL_M);
        propBtns.push_back({ b, 11 });
    }
    for (auto& c : pctl) {
        g_g.dText({ x, c.y + 10 * S }, c.label, T.textDim, 12.5f * S, AL_L | AL_M);
        if (c.kind == 0 || c.kind == 1 || c.kind == 4) {
            RectF b = { x, c.y + 22 * S, x + w, c.y + 22 * S + c.hgt };
            bool foc = GetFocus() == c.h;
            g_g.dRound(b, 5 * S, T.editBg, 0, true);
            g_g.dRound(b, 5 * S, foc ? T.accent : T.border, foc ? 1.5f * S : 1, false);
        }
    }
    float y = propMeasY;
    if (e) {
        std::vector<std::wstring> lines;
        e->infoLines(lines);
        if (lines.size() > 1) {
            g_g.dLine({ x, y }, { x + w, y }, T.border, 1);
            y += 10 * S;
            g_g.dText({ x, y + 8 * S }, L2(L"Merania", L"Measurements"), T.text, 13 * S, AL_L | AL_M, true);
            y += 22 * S;
            for (size_t i = 1; i < lines.size(); i++) {
                g_g.dTextBox({ x, y, x + w, y + 38 * S }, lines[i], T.text, 13 * S, AL_L | AL_T);
                y += (g_g.dMeasure(lines[i], 13 * S).x > w ? 36 : 19) * S;
            }
            y += 8 * S;
        }
        if (e->type != ET::Label && e->type != ET::Ground) {
            g_g.dText({ x, y + 8 * S }, L2(L"Pridať do osciloskopu:", L"Add to oscilloscope:"), T.textDim, 12.5f * S, AL_L | AL_M);
            y += 20 * S;
            const wchar_t* lab[3] = { L2(L"Napätie", L"Voltage"), L2(L"Prúd", L"Current"), L2(L"Výkon", L"Power") };
            float bw = (w - 12 * S) / 3;
            PtF mp = { (float)mouse.x, (float)mouse.y };
            for (int i = 0; i < 3; i++) {
                RectF b = { x + i * (bw + 6 * S), y, x + i * (bw + 6 * S) + bw, y + 28 * S };
                g_g.dRound(b, 6 * S, b.contains(mp) ? T.accent : T.panel2, 0, true);
                g_g.dText({ (b.l + b.r) / 2, (b.t + b.b) / 2 }, lab[i], b.contains(mp) ? T.accentText : T.text, 12.5f * S, AL_C | AL_M);
                propBtns.push_back({ b, i });
            }
        }
    } else if (cnt == 0 && pctl.size() > 0) {
        g_g.dLine({ x, y }, { x + w, y }, T.border, 1);
        y += 12 * S;
        std::wstring info = L2(L"Prvkov v obvode: ", L"Items in circuit: ") + std::to_wstring(sim.elems.size()) +
            L2(L"\nUzlov: ", L"\nNodes: ") + std::to_wstring(std::max(0, sim.nNodes - 1)) + L2(L",  rovníc: ", L",  equations: ") + std::to_wstring(sim.N) +
            (sim.isNonlinear ? L2(L"\nNelineárny obvod (Newton-Raphson)", L"\nNon-linear circuit (Newton-Raphson)") : L2(L"\nLineárny obvod", L"\nLinear circuit"));
        g_g.dTextBox({ x, y, x + w, y + 80 * S }, info, T.textDim, 12.5f * S, AL_L | AL_T);
    }
}

static void drawStatus() {
    RectF r = rcStatus;
    g_g.dRound(r, 0, T.panel, 0, true);
    g_g.dLine({ r.l, r.t + 0.5f }, { r.r, r.t + 0.5f }, T.border, 1);
    float cy = (r.t + r.b) / 2;
    std::wstring msg;
    Color col = T.textDim;
    if (!sim.error.empty()) { msg = L"⚠ " + tr(sim.error); col = T.error; }
    else if (!statusMsg.empty() && GetTickCount() - statusTime < 5000) { msg = statusMsg; col = statusErr ? T.error : T.text; }
    else if (tool == ET::Wire) msg = L2(L"Vodič: ťahajte z bodu do bodu (vytvorí aj zalomenie). Pravé tlačidlo / Esc = koniec.",
        L"Wire: drag from point to point (a corner is added automatically). Right button / Esc = done.");
    else if (tool != ET::COUNT) {
        msg = std::wstring(elemInfo(tool).name) + L": " +
            (elemInfo(tool).twoPt ? L2(L"kliknite alebo ťahajte pre umiestnenie.", L"click or drag to place.") : L2(L"kliknite pre umiestnenie.", L"click to place.")) +
            L2(L"  R = otočiť, F = zrkadliť, Esc = koniec.  ", L"  R = rotate, F = mirror, Esc = done.  ") + elemInfo(tool).help;
    } else msg = L2(L"Ťahaním presúvate, klik na spínač ho prepne, pravé tlačidlo = menu, koliesko = zoom, pravé ťahanie = posun.",
        L"Drag to move, click a switch to toggle it, right button = menu, wheel = zoom, right drag = pan.");
    if (sim.convFail > 0 && sim.error.empty() && msg.empty()) msg = L2(L"Upozornenie: Newtonova iterácia nekonvergovala – skúste menší časový krok.",
        L"Warning: Newton iteration did not converge – try a smaller time step.");
    g_g.dPushClip({ r.l, r.t, r.r - (viewTran ? 840 : 600) * S, r.b });
    g_g.dText({ r.l + 12 * S, cy }, msg, col, 12.5f * S, AL_L | AL_M);
    g_g.dPopClip();
    if (viewTran) {
        g_g.dText({ r.r - 12 * S, cy }, L2(L"Klik = kurzor · koliesko = zoom času · Ctrl+koliesko = zoom zvislej osi · pravé ťahanie = posun · pravý klik = menu · Esc = schéma",
            L"Click = cursor · wheel = zoom time · Ctrl+wheel = zoom vertical · right drag = pan · right click = menu · Esc = schematic"), T.textDim, 12.5f * S, AL_R | AL_M);
        return;
    }
    wchar_t buf[128];
    swprintf(buf, 128, L"Zoom: %.0f %%", vScale / (22 * S) * 100);
    g_g.dText({ r.r - 12 * S, cy }, buf, T.textDim, 12.5f * S, AL_R | AL_M);
    float zx = r.r - 24 * S - g_g.dMeasure(buf, 12.5f * S).x;
    std::wstring st = std::wstring(g_realMeas ? L2(L"Reálne meranie", L"Real measurement") : L2(L"Ideálne meranie", L"Ideal measurement")) + L"    ";
    g_g.dText({ zx - g_g.dMeasure(running ? L2(L"● Simulácia beží", L"● Simulation running") : L2(L"❚❚ Zastavené – spustite medzerníkom alebo tlačidlom ▶", L"❚❚ Stopped – start with Space or the ▶ button"), 12.5f * S, true).x - 8 * S, cy },
        st, T.textDim, 12.5f * S, AL_R | AL_M);
    st = running ? L2(L"● Simulácia beží", L"● Simulation running")
                              : L2(L"❚❚ Zastavené – spustite medzerníkom alebo tlačidlom ▶", L"❚❚ Stopped – start with Space or the ▶ button");
    g_g.dText({ zx, cy }, st, running ? T.vPos : T.warn, 12.5f * S, AL_R | AL_M, true);
}

static void drawTooltipBox(PtF at, const std::vector<std::wstring>& lines, RectF bound) {
    if (lines.empty()) return;
    float w = 0, lh = 19 * S;
    for (size_t i = 0; i < lines.size(); i++) w = std::max(w, g_g.dMeasure(lines[i], 13 * S, i == 0).x);
    float h = lh * lines.size() + 14 * S;
    w += 24 * S;
    RectF b = { at.x, at.y, at.x + w, at.y + h };
    if (b.r > bound.r) { b.l -= b.r - bound.r; b.r = bound.r; }
    if (b.b > bound.b) { float d = b.h() + 30 * S; b.t -= d; b.b -= d; }
    if (b.l < bound.l) { b.r += bound.l - b.l; b.l = bound.l; }
    g_g.dRound({ b.l + 2 * S, b.t + 3 * S, b.r + 2 * S, b.b + 3 * S }, 8 * S, rgb(0, 0.25f), 0, true);
    g_g.dRound(b, 8 * S, T.tip, 0, true);
    g_g.dRound(b, 8 * S, T.border, 1, false);
    for (size_t i = 0; i < lines.size(); i++)
        g_g.dText({ b.l + 12 * S, b.t + 7 * S + lh * (i + 0.5f) }, lines[i], i == 0 ? T.text : T.text, 13 * S, AL_L | AL_M, i == 0);
}

// ---------------------------------------------------------------- okienko s udajmi voltmetrov a amperetrov
static RectF rcMeters, rcMetersHdr;
static std::vector<std::pair<RectF, int>> meterRows;   // riadok -> uid pristroja
static bool metersCollapsed = false;

static bool isMeter(const Element* e) { return e->type == ET::Voltmeter || e->type == ET::Ammeter; }
static bool meterPanelVisible() {
    if (!optMeters) return false;
    for (auto& e : sim.elems) if (isMeter(e.get())) return true;
    return false;
}

static void drawMeterPanel() {
    meterRows.clear();
    rcMeters = rcMetersHdr = {};
    if (!meterPanelVisible()) return;
    std::vector<Element*> ms;
    for (auto& e : sim.elems) if (isMeter(e.get())) ms.push_back(e.get());
    std::stable_sort(ms.begin(), ms.end(), [](Element* a, Element* b) {
        if (a->type != b->type) return a->type == ET::Voltmeter;      // najprv voltmetre, potom amperetre
        if (a->name.size() != b->name.size()) return a->name.size() < b->name.size();
        return a->name < b->name;
    });
    const RectF c = rcCanvas;
    float W = 262 * S, hdrH = 34 * S, rowH = 50 * S;
    int maxRows = std::max(1, (int)((c.h() - 24 * S - hdrH - 8 * S) / rowH));
    int n = metersCollapsed ? 0 : std::min((int)ms.size(), maxRows);
    float H = hdrH + n * rowH + (n ? 8 * S : 0);
    RectF b = { c.r - 12 * S - W, c.t + 12 * S, c.r - 12 * S, c.t + 12 * S + H };
    rcMeters = b;
    rcMetersHdr = { b.l, b.t, b.r, b.t + hdrH };
    PtF mp = { (float)mouse.x, (float)mouse.y };
    g_g.dRound({ b.l + 2 * S, b.t + 3 * S, b.r + 2 * S, b.b + 3 * S }, 10 * S, rgb(0, T.dark ? 0.35f : 0.12f), 0, true);
    g_g.dRound(b, 10 * S, withA(T.panel, 0.96f), 0, true);
    g_g.dRound(b, 10 * S, T.border, 1, false);
    // hlavicka
    g_g.dText({ b.l + 14 * S, b.t + hdrH / 2 }, L2(L"Meracie prístroje", L"Meters"), T.text, 13.5f * S, AL_L | AL_M, true);
    g_g.dText({ b.l + 14 * S + g_g.dMeasure(L2(L"Meracie prístroje", L"Meters"), 13.5f * S, true).x + 8 * S, b.t + hdrH / 2 },
        g_realMeas ? L2(L"reálne", L"real") : L2(L"ideálne", L"ideal"), g_realMeas ? T.warn : T.textDim, 12 * S, AL_L | AL_M);
    bool hh = rcMetersHdr.contains(mp);
    g_g.dText({ b.r - 14 * S, b.t + hdrH / 2 }, metersCollapsed ? L"▾" : L"▴", hh ? T.accent : T.textDim, 13 * S, AL_R | AL_M);
    if (metersCollapsed) {
        g_g.dText({ b.r - 34 * S, b.t + hdrH / 2 }, std::to_wstring(ms.size()) + L"×", T.textDim, 12 * S, AL_R | AL_M);
        return;
    }
    float y = b.t + hdrH;
    for (int i = 0; i < n; i++) {
        Element* e = ms[i];
        bool amm = e->type == ET::Ammeter;
        RectF r = { b.l + 6 * S, y, b.r - 6 * S, y + rowH };
        if (r.contains(mp) || e->sel) g_g.dRound(r, 7 * S, e->sel ? T.selFill : withA(T.accent, 0.08f), 0, true);
        // odznak V / A
        Color bc = amm ? rgb(0x4fa3ff) : rgb(0xf2b533);
        PtF bcn = { r.l + 22 * S, y + rowH / 2 };
        g_g.dCircle(bcn, 14 * S, bc, 0, true);
        g_g.dText(bcn, amm ? L"A" : L"V", rgb(0x10141c), 14 * S, AL_C | AL_M, true);
        // nazov a rezim
        int mode = (int)e->P(0);
        const wchar_t* ml = mode == 1 ? L2(L"AC – efektívna (RMS)", L"AC – RMS") : mode == 2 ? L2(L"stredná hodnota", L"average") : L"DC";
        std::wstring nm = e->name.empty() ? std::wstring(amm ? L"A" : L"V") : e->name;
        g_g.dText({ r.l + 44 * S, y + 17 * S }, nm, T.text, 13 * S, AL_L | AL_M, true);
        g_g.dText({ r.l + 44 * S, y + 34 * S }, ml, T.textDim, 11 * S, AL_L | AL_M);
        // udaj (bez pripony rezimu - ta je v druhom riadku vlavo)
        std::wstring v = e->valueStr();
        for (const wchar_t* suf : { L" RMS", L" stred.", L" avg." }) {
            size_t p = v.rfind(suf);
            if (p != std::wstring::npos && p + wcslen(suf) == v.size()) v.erase(p);
        }
        g_g.dText({ r.r - 10 * S, y + rowH / 2 }, v, T.text, 20 * S, AL_R | AL_M, true);
        meterRows.push_back({ r, e->uid });
        y += rowH;
    }
}

static void drawCanvas() {
    RectF c = rcCanvas;
    g_g.dPushClip(c);
    g_g.dRound(c, 0, T.canvas, 0, true);
    // mriezka
    int every = vScale < 9 * S ? 5 : 1;
    PtF w0 = s2w(c.l, c.t), w1 = s2w(c.r, c.b);
    int gx0 = (int)std::floor(w0.x / every) * every, gy0 = (int)std::floor(w0.y / every) * every;
    for (int gx = gx0; gx <= w1.x + 1; gx += every) {
        for (int gy = gy0; gy <= w1.y + 1; gy += every) {
            PtF s = w2s(PtF(gx, gy));
            bool major = (gx % 5 == 0) && (gy % 5 == 0);
            g_g.dCircle(s, major ? 1.5f * S : 0.9f * S, major ? T.gridDot : withA(T.gridDot, 0.7f), 0, true);
        }
    }
    g_g.vs = vScale; g_g.vx = vOffX; g_g.vy = vOffY; g_g.alpha = 1;
    DrawCtx dc;
    dc.vRange = optVRange > 0 ? optVRange : vRangeAuto;
    dc.showDots = optDots; dc.showValues = optValues; dc.showVolt = optVolt; dc.wireMode = optWireMode;
    // zvyraznenie vyberu
    for (auto& e : sim.elems) {
        if (!e->sel) continue;
        g_g.identity();
        if (e->type == ET::Wire) {
            g_g.line(PtF(e->p1), PtF(e->p2), withA(T.accent, 0.35f), 0.5f);
        } else {
            RectF b = e->bounds();
            PtF a = w2s({ b.l, b.t }), bb = w2s({ b.r, b.b });
            RectF sr = { a.x, a.y, bb.x, bb.y };
            g_g.dRound(sr.inflate(3 * S), 6 * S, T.selFill, 0, true);
            g_g.dRound(sr.inflate(3 * S), 6 * S, T.selBorder, 1.5f * S, false);
        }
    }
    // zvyraznenie pod mysou
    Element* hov = (drag == Drag::None && tool == ET::COUNT && mouseIn) ? hitTest(s2w((float)mouse.x, (float)mouse.y)) : nullptr;
    if (hov && !hov->sel) {
        g_g.identity();
        if (hov->type == ET::Wire) g_g.line(PtF(hov->p1), PtF(hov->p2), withA(T.accent, 0.18f), 0.45f);
        else {
            RectF b = hov->bounds();
            PtF a = w2s({ b.l, b.t }), bb = w2s({ b.r, b.b });
            g_g.dRound(RectF{ a.x, a.y, bb.x, bb.y }.inflate(3 * S), 6 * S, withA(T.accent, 0.35f), 1, false);
        }
    }
    drawCircuit(g_g, dc);
    // svorka pod mysou - odtial sa da tahat vodic
    if (tool == ET::COUNT && drag == Drag::None && mouseIn) {
        Pt pin;
        if (pinAt(s2w((float)mouse.x, (float)mouse.y), pin)) {
            g_g.identity();
            g_g.fillCircle(PtF(pin), 0.34f, withA(T.accent, 0.25f));
            g_g.circle(PtF(pin), 0.34f, T.accent, 0.07f);
        }
    }
    // uchopovacie body vybranych 2-bodovych prvkov
    if (tool == ET::COUNT) {
        for (auto& e : sim.elems) {
            if (!e->sel || !e->twoPt()) continue;
            for (Pt p : { e->p1, e->p2 }) {
                if (e->numTerm() == 1 && p == e->p2 && e->type != ET::Wire) {}
                PtF s = w2s(PtF(p));
                RectF hr = { s.x - 4.5f * S, s.y - 4.5f * S, s.x + 4.5f * S, s.y + 4.5f * S };
                g_g.dRound(hr, 2 * S, T.canvas, 0, true);
                g_g.dRound(hr, 2 * S, T.accent, 1.5f * S, false);
            }
        }
    }
    // nahlad umiestnenia
    if (tool != ET::COUNT && mouseIn) {
        DrawCtx gc; gc.showVolt = false; gc.showDots = false; gc.showValues = false;
        if (tool == ET::Wire) {
            g_g.identity();
            if (drag == Drag::Place) {
                Pt a = placeP1, b = placeP2;
                if (a.x != b.x && a.y != b.y) {
                    Pt m = { b.x, a.y };
                    g_g.line(PtF(a), PtF(m), withA(T.accent, 0.9f), LW);
                    g_g.line(PtF(m), PtF(b), withA(T.accent, 0.9f), LW);
                } else g_g.line(PtF(a), PtF(b), withA(T.accent, 0.9f), LW);
            }
            g_g.circle(PtF(mouseSnap), 0.25f, T.accent, 0.08f);
        } else {
            if (!ghost || ghost->type != tool) ghost = createElement(tool);
            const ElemInfo& in = elemInfo(tool);
            if (in.twoPt) {
                Pt d = { in.dx, in.dy };
                for (int i = 0; i < ghostRot; i++) d = { -d.y, d.x };
                if (drag == Drag::Place) { ghost->p1 = placeP1; ghost->p2 = placeP2 == placeP1 ? placeP1 + d : placeP2; }
                else { ghost->p1 = mouseSnap; ghost->p2 = mouseSnap + d; }
            } else {
                ghost->p1 = mouseSnap; ghost->rot = ghostRot; ghost->flip = ghostFlip;
            }
            g_g.alpha = 0.6f;
            g_g.identity();
            ghost->draw(g_g, gc);
            g_g.alpha = 1;
        }
    }
    // obdlznikovy vyber
    if (drag == Drag::Rubber) {
        PtF a = w2s(rubberA), b = w2s(rubberB);
        RectF rr = { std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y) };
        g_g.dRound(rr, 2 * S, withA(T.accent, 0.08f), 0, true);
        g_g.dRound(rr, 2 * S, T.accent, 1, false);
    }
    if (sim.elems.empty()) {
        PtF m = { (c.l + c.r) / 2, (c.t + c.b) / 2 };
        g_g.dText({ m.x, m.y - 14 * S }, L2(L"Prázdny obvod", L"Empty circuit"), T.textDim, 20 * S, AL_C | AL_M, true);
        g_g.dText({ m.x, m.y + 16 * S }, L2(L"Vyberte súčiastku vľavo a kliknite sem, alebo otvorte uložený obvod (Ctrl+O).", L"Pick a component on the left and click here, or open a saved circuit (Ctrl+O)."), T.textDim, 13.5f * S, AL_C | AL_M);
    }
    drawMeterPanel();
    if (hov && rcMeters.contains({ (float)mouse.x, (float)mouse.y })) hov = nullptr;
    // popis pod mysou
    if (hov) {
        if (hov->uid != hoverUid) { hoverUid = hov->uid; hoverTime = GetTickCount(); SetTimer(g_hwnd, 1, 420, nullptr); }
        else if (GetTickCount() - hoverTime > 400) {
            std::vector<std::wstring> lines;
            hov->infoLines(lines);
            drawTooltipBox({ (float)mouse.x + 16 * S, (float)mouse.y + 18 * S }, lines, c.inflate(-6 * S));
        }
    } else if (hoverUid >= 0) hoverUid = -1;
    g_g.dPopClip();
}

static ID2D1RenderTarget* g_off = nullptr;   // offscreen ciel (testovaci rezim)
static void render() {
    if (!g_rt && !g_off) {
        RECT rc; GetClientRect(g_hwnd, &rc);
        D2D1_RENDER_TARGET_PROPERTIES p = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96, 96);
        if (FAILED(g_fac->CreateHwndRenderTarget(p, D2D1::HwndRenderTargetProperties(g_hwnd, D2D1::SizeU(std::max(1L, rc.right), std::max(1L, rc.bottom))), &g_rt))) return;
        g_g.bind(g_rt);
    }
    if (sim.needRebuild) sim.build();
    sim.syncDisplay();
    scopeBind();   // po undo/zmazani mohli zaniknut prvky sledovane osciloskopom
    placeLabels(sim.elems, optValues);
    ID2D1RenderTarget* rt = g_off ? g_off : (ID2D1RenderTarget*)g_rt;
    rt->BeginDraw();
    rt->SetTransform(D2D1::Matrix3x2F::Identity());
    rt->Clear(D2D1::ColorF(T.bg.r, T.bg.g, T.bg.b, 1));
    g_g.alpha = 1;
    if (viewTran) drawTranView();
    else {
        drawCanvas();
        drawScope();
        drawPalette();
        if (rcProps.w() >= 1) drawProps();
    }
    drawToolbar();
    drawStatus();
    // tip pre tlacidla panela
    if (tbHover >= 0 && tbHover < (int)tbtns.size() && tbtns[tbHover].tip && GetTickCount() - tbHoverTime > 500) {
        RectF b = tbtns[tbHover].r;
        drawTooltipBox({ b.l, b.b + 6 * S }, { tbtns[tbHover].tip }, { 0, 0, rcTool.r, rcStatus.t });
    }
    // tip pre paletu
    if (!mouseIn && rcPal.contains({ (float)mouse.x, (float)mouse.y }) && drag == Drag::None) {
        for (auto& r : palRows) {
            if (!r.header && r.r.contains({ (float)mouse.x, (float)mouse.y }) && r.r.t > palTop() - 6 * S && GetTickCount() - hoverTime > 600 && hoverUid == -1000 - (int)r.type) {
                drawTooltipBox({ rcPal.r - 30 * S, r.r.t }, { elemInfo(r.type).name, elemInfo(r.type).help }, { 0, rcTool.b, rcProps.l, rcStatus.t });
            }
        }
        // vysvetlenie rezimov
        PtF mp = { (float)mouse.x, (float)mouse.y };
        if (rcModeBasic.contains(mp))
            drawTooltipBox({ rcModeBasic.l, rcModeBasic.b + 8 * S }, { L"Basic", L2(L"Meranie elektrických obvodov:", L"Measuring electric circuits:"),
                L2(L"zdroje, rezistory, kondenzátory, cievky, spínače,", L"sources, resistors, capacitors, inductors, switches,"),
                L2(L"diódy, LED, voltmeter a ampérmeter.", L"diodes, LEDs, voltmeter and ammeter.") }, { 0, rcTool.b, rcProps.l, rcStatus.t });
        else if (rcModeExt.contains(mp))
            drawTooltipBox({ rcModeBasic.l, rcModeExt.b + 8 * S }, { L"Extended", L2(L"Všetky súčiastky – navyše tranzistory,", L"All components – additionally transistors,"),
                L2(L"operačný zosilňovač, časovač 555 a číslicová logika", L"op-amp, 555 timer and digital logic"),
                L2(L"(hradlá, klopné obvody, hodiny).", L"(gates, flip-flops, clock).") }, { 0, rcTool.b, rcProps.l, rcStatus.t });
    }
    HRESULT hr = rt->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET && !g_off) { g_g.unbind(); g_rt->Release(); g_rt = nullptr; markDirty(); }
}

// ================================================================ simulacia (snimka)
static void frame() {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    double fdt = (double)(now.QuadPart - lastFrame.QuadPart) / qpf.QuadPart;
    lastFrame = now;
    fdt = std::min(fdt, 0.1);
    scopeBind();
    if (running) {
        if (!sim.error.empty()) running = false;
        else {
            int steps = stepsPerFrame();
            LARGE_INTEGER t0, t1;
            QueryPerformanceCounter(&t0);
            for (int i = 0; i < steps; i++) {
                if (!sim.step()) { running = false; break; }
                scopeSample();
                if ((i & 7) == 7) {
                    QueryPerformanceCounter(&t1);
                    if ((double)(t1.QuadPart - t0.QuadPart) / qpf.QuadPart > 0.028) break;
                }
            }
        }
    }
    if (sim.needRebuild) sim.build();
    sim.syncDisplay();
    double vm = 0, im = 0;
    for (auto& e : sim.elems) {
        for (double v : e->tv) vm = std::max(vm, std::fabs(v));
        im = std::max(im, std::fabs(e->cur));
    }
    vm = std::max(vm, 1.0);
    // rychly navrat, ak bol rozsah vychyleny extremom (napr. nezapojeny prudovy zdroj)
    vRangeAuto = vm > vRangeAuto ? vm : vRangeAuto + (vm - vRangeAuto) * (vRangeAuto > 3 * vm ? 0.25 : 0.03);
    im = std::max(im, 1e-6);
    iMaxAuto = im > iMaxAuto ? im : iMaxAuto + (im - iMaxAuto) * (iMaxAuto > 3 * im ? 0.25 : 0.03);
    if (running) for (auto& e : sim.elems) e->advance((float)fdt, (float)(1.0 / iMaxAuto));
    if (!IsIconic(g_hwnd)) render();
    else Sleep(30);
}

// ================================================================ testovaci rezim (--test <priecinok>)
static bool saveWindowPng(const std::wstring& path) {
    RECT rc; GetClientRect(g_hwnd, &rc);
    UINT w = (UINT)std::max(1L, rc.right), h = (UINT)std::max(1L, rc.bottom);
    bool ok = false;
    IWICImagingFactory* wic = nullptr; IWICBitmap* bmp = nullptr; ID2D1RenderTarget* rt = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) &&
        SUCCEEDED(wic->CreateBitmap(w, h, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bmp))) {
        D2D1_RENDER_TARGET_PROPERTIES rp = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
        if (SUCCEEDED(g_fac->CreateWicBitmapRenderTarget(bmp, rp, &rt))) {
            g_g.bind(rt); g_off = rt;
            render();
            g_off = nullptr; g_g.bind(g_rt);
            IWICStream* st = nullptr; IWICBitmapEncoder* enc = nullptr; IWICBitmapFrameEncode* fr = nullptr;
            if (SUCCEEDED(wic->CreateStream(&st)) && SUCCEEDED(st->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
                SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
                SUCCEEDED(enc->Initialize(st, WICBitmapEncoderNoCache)) &&
                SUCCEEDED(enc->CreateNewFrame(&fr, nullptr)) && SUCCEEDED(fr->Initialize(nullptr)) &&
                SUCCEEDED(fr->WriteSource(bmp, nullptr)) && SUCCEEDED(fr->Commit()) && SUCCEEDED(enc->Commit())) ok = true;
            if (fr) fr->Release(); if (enc) enc->Release(); if (st) st->Release();
        }
    }
    if (rt) rt->Release(); if (bmp) bmp->Release(); if (wic) wic->Release();
    return ok;
}

static void pumpAndRender() {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    bool r = running; running = false;
    frame(); frame();
    running = r;
}

static void onLDown(float x, float y, bool dbl);
static void onMove(float x, float y);
static void onLUp(float x, float y);
static void command(int id);

// scenar ovladania mysou - overuje kreslenie, vodice zo svoriek, vyber, upravy, undo
static void runUiTest(std::ofstream& log, const std::wstring& dir) {
    auto L8 = [&](const std::string& s) { log << s << "\n"; };
    int fails = 0;
    auto check = [&](bool ok, const char* what) { L8(std::string(ok ? "  OK   " : "  FAIL ") + what); if (!ok) fails++; };
    loadCircuitText("EleCircuit 1\n", L"");
    vScale = 30; vOffX = rcCanvas.l + 100; vOffY = rcCanvas.t + 250;
    auto S2 = [](int gx, int gy) { return w2s(PtF{ (float)gx, (float)gy }); };
    auto clickAt = [&](int gx, int gy) { PtF s = S2(gx, gy); onMove(s.x, s.y); onLDown(s.x, s.y, false); onLUp(s.x, s.y); };
    auto dragW = [&](int x0, int y0, int x1, int y1) {
        PtF a = S2(x0, y0), b = S2(x1, y1);
        onMove(a.x, a.y); onLDown(a.x, a.y, false);
        for (int i = 1; i <= 6; i++) onMove(a.x + (b.x - a.x) * i / 6, a.y + (b.y - a.y) * i / 6);
        onLUp(b.x, b.y);
    };
    auto count = [&](ET t) { int n = 0; for (auto& e : sim.elems) if (e->type == t) n++; return n; };
    auto find = [&](ET t) -> Element* { for (auto& e : sim.elems) if (e->type == t) return e.get(); return nullptr; };
    // 1) zdroj, rezistor, LED, zem
    tool = ET::DCSource; clickAt(0, 4);           // (0,4)-(0,0)
    tool = ET::Resistor; clickAt(4, 0);           // (4,0)-(8,0)
    tool = ET::LED; clickAt(12, 0);               // (12,0)-(12,4)
    tool = ET::Ground; clickAt(0, 4);             // (0,4)-(0,5)
    check(tool == ET::COUNT, "po vlozeni suciastky sa vrati rezim vyberu (vklada sa po jednej)");
    tool = ET::COUNT;
    check(count(ET::DCSource) == 1 && count(ET::Resistor) == 1 && count(ET::LED) == 1 && count(ET::Ground) == 1, "vlozenie 4 suciastok klikom");
    Element* R = find(ET::Resistor);
    check(R && R->p1 == Pt{ 4, 0 } && R->p2 == Pt{ 8, 0 }, "rezistor ma predvolenu dlzku a polohu");
    // 2) vodice tahom zo svoriek (v rezime vyberu)
    dragW(0, 0, 4, 0);
    dragW(8, 0, 12, 0);
    dragW(12, 4, 0, 4);
    check(count(ET::Wire) == 3, "3 vodice nakreslene tahom zo svoriek");
    check(tool == ET::COUNT, "po kresleni vodica zo svorky sa vrati rezim vyberu");
    int n0 = 0; while (n0 < 4000 && sim.step()) n0++;
    sim.syncDisplay();
    Element* D = find(ET::LED);
    double iLed = D ? D->cur : 0;
    char b[200]; snprintf(b, sizeof b, "prud LED = %.3f mA (cakane ~7.2 mA)", iLed * 1000); L8(std::string("  info ") + b);
    check(iLed > 6.5e-3 && iLed < 8e-3, "obvod pocita spravny prud");
    // 3) vyber kliknutim na teleso a zmena parametra cez panel
    clickAt(6, 0);
    check(singleSel() == R, "klik na rezistor ho vyberie");
    check(pctl.empty(), "panel pri suciastke neobsahuje polia na upravu");
    check(testPropSet(R, 0, L"4k7"), "okno Vlastnosti prijme 4k7");
    check(std::fabs(R->P(0) - 4700) < 1e-6, "zadanie 4k7 nastavi 4700 ohm");
    check(!testPropSet(R, 0, L"abc"), "okno Vlastnosti odmietne neplatny text");
    check(std::fabs(R->P(0) - 4700) < 1e-6, "neplatny text hodnotu nezmeni");
    // 4) undo / redo
    doUndo();
    R = find(ET::Resistor);
    check(R && std::fabs(R->P(0) - 1000) < 1e-6, "undo vrati odpor na 1 kohm");
    doRedo();
    R = find(ET::Resistor);
    check(R && std::fabs(R->P(0) - 4700) < 1e-6, "redo znova nastavi 4.7 kohm");
    // 5) presun rezistora - vodice sa natiahnu
    clickAt(6, 0);
    dragW(6, 0, 6, -3);
    R = find(ET::Resistor);
    check(R && R->p1 == Pt{ 4, -3 }, "presun rezistora o 3 hore");
    bool connected = true;
    for (Pt p : { R->p1, R->p2 }) { bool f = false; for (auto& e : sim.elems) if (e->type == ET::Wire && (e->p1 == p || e->p2 == p)) f = true; connected = connected && f; }
    check(connected, "vodice zostali pripojene po presune");
    bool ortho = true;
    for (auto& e : sim.elems) if (e->type == ET::Wire && e->p1.x != e->p2.x && e->p1.y != e->p2.y) ortho = false;
    check(ortho, "po presune su vsetky vodice kolme (bez sikmych)");
    n0 = 0; while (n0 < 2000 && sim.step()) n0++;
    D = find(ET::LED);
    check(D && D->cur > 1e-3, "obvod po presune stale vedie prud");
    // 6) otocenie, kopirovanie, vlozenie, zmazanie
    clickAt(5, -3);
    command(IDM_ROT);
    R = find(ET::Resistor);
    check(R && R->p1.x == R->p2.x, "otocenie rezistora na zvislo");
    { Pt a = R->p1, b2 = R->p2;
      command(IDM_ROTL); check(R->p1.y == R->p2.y, "otocenie dolava vrati rezistor na vodorovno");
      command(IDM_ROT); check(R->p1 == a && R->p2 == b2, "doprava + dolava = povodna poloha"); }
    command(IDM_DUP);
    check(count(ET::Resistor) == 2, "duplikovanie");
    int nr = 0; std::set<std::wstring> names; for (auto& e : sim.elems) if (e->type == ET::Resistor) { nr++; names.insert(e->name); }
    check(names.size() == 2, "kopia dostala nove oznacenie");
    command(IDM_DEL);
    check(count(ET::Resistor) == 1, "zmazanie kopie");
    command(IDM_UNDO);
    check(count(ET::Resistor) == 2, "undo zmazania");
    command(IDM_UNDO); command(IDM_UNDO);
    // 7) spinac: klik prepne
    tool = ET::Switch; clickAt(20, 0); tool = ET::COUNT;
    Element* Sw = find(ET::Switch);
    double before = Sw ? Sw->P(0) : -1;
    clickAt(22, 0);
    check(Sw && Sw->P(0) != before, "klik na spinac ho prepne");
    // 8) gumovy vyber + Esc
    {
        PtF a = S2(-3, -8), c2 = S2(30, 8);
        onMove(a.x, a.y); onLDown(a.x, a.y, false);
        // zaciatok nesmie byt na svorke ani prvku
        for (int i = 1; i <= 5; i++) onMove(a.x + (c2.x - a.x) * i / 5, a.y + (c2.y - a.y) * i / 5);
        onLUp(c2.x, c2.y);
        check(selCount() == (int)sim.elems.size(), "obdlznikovy vyber oznaci vsetko");
    }
    // 9) ulozenie a nacitanie (serializacia)
    std::string ser = sim.serialize(false, extraSettings());
    std::vector<std::unique_ptr<Element>> el; std::vector<std::string> st;
    check(Sim::parse(ser, el, st) && el.size() == sim.elems.size(), "ulozenie a nacitanie zachova vsetky prvky");
    clearSel(); buildProps(true);
    pumpAndRender();
    saveWindowPng(dir + L"\\ui.png");
    if (Element* r1 = find(ET::Resistor)) { clearSel(); r1->sel = true; buildProps(true); pumpAndRender(); saveWindowPng(dir + L"\\ui_sel.png"); clearSel(); buildProps(true); }
    // 3b) idealne / realne meranie: B 9 V (Ri 1 ohm) -> A (1 ohm) -> R 100 ohm, V (10 Mohm) na rezistore
    {
        std::string saved = sim.serialize(false);
        loadCircuitText("EleCircuit 1\n"
            "BAT 0 6 0 0 0 0 1 \"B1\" v=9 ri=1\n"
            "AM 0 0 6 0 0 0 2 \"A1\" rin=1\n"
            "R 6 0 6 6 0 0 3 \"R1\" r=100\n"
            "W 6 6 0 6 0 0 4 \"\"\n"
            "GND 0 6 0 7 0 0 5 \"\"\n"
            "W 6 0 9 0 0 0 6 \"\"\n"
            "W 6 6 9 6 0 0 7 \"\"\n"
            "VM 9 0 9 6 0 0 8 \"V1\" rin=10000000\n", L"");
        auto measure = [&](bool real, double& ia, double& uv) {
            g_realMeas = real; sim.markDirty(); sim.reset();
            for (int k = 0; k < 200; k++) sim.step();
            ia = uv = 0;
            for (auto& e : sim.elems) {
                if (e->type == ET::Ammeter) ia = std::fabs(e->cur);
                if (e->type == ET::Voltmeter) uv = std::fabs(sim.V(e->nodes[0]) - sim.V(e->nodes[1]));
            }
        };
        double i0, u0, i1, u1;
        measure(false, i0, u0);
        measure(true, i1, u1);
        g_realMeas = false;
        char b2[200]; snprintf(b2, sizeof b2, "idealne I=%.4f mA U=%.4f V, realne I=%.4f mA U=%.4f V", i0 * 1e3, u0, i1 * 1e3, u1);
        L8(std::string("  info ") + b2);
        check(std::fabs(i0 - 0.09) < 1e-4 && std::fabs(u0 - 9) < 1e-3, "idealne meranie: 90 mA, 9 V");
        check(std::fabs(i1 - 9.0 / 102) < 2e-4 && std::fabs(u1 - 900.0 / 102) < 2e-2, "realne meranie: vnutorne odpory znizia prud aj napatie");
        loadCircuitText(saved, L"");
    }
    // prechodovy dej: RC clanok 10 V, 1 kOhm, 1 uF (tau = 1 ms), voltmeter na kondenzatore
    {
        std::string saved = sim.serialize(false);
        loadCircuitText("EleCircuit 1\n"
            "V 0 6 0 0 0 0 1 \"U1\" v=10\n"
            "R 0 0 6 0 0 0 2 \"R1\" r=1000\n"
            "C 6 0 6 6 0 0 3 \"C1\" c=1e-6\n"
            "W 6 6 0 6 0 0 4 \"\"\n"
            "GND 0 6 0 7 0 0 5 \"\"\n"
            "W 6 0 9 0 0 0 6 \"\"\n"
            "W 6 6 9 6 0 0 7 \"\"\n"
            "VM 9 0 9 6 0 0 8 \"V1\"\n", L"");
        traces.clear();
        std::wstring err;
        bool ok = runTransient(5e-3, 5e-6, err);
        check(ok && tran.active && tran.ser.size() == 1 && tran.t.size() > 500, "prechodovy dej sa vypocita (1 priebeh voltmetra)");
        if (ok && !tran.t.empty()) {
            size_t k = std::lower_bound(tran.t.begin(), tran.t.end(), 1e-3f) - tran.t.begin();
            double u1 = k < tran.ser[0].v.size() ? tran.ser[0].v[k] : 0, uEnd = tran.ser[0].v.back();
            char b3[160]; snprintf(b3, sizeof b3, "RC: u(1 ms) = %.3f V (cakane 6.32), u(5 ms) = %.3f V (cakane 9.93), koniec t = %.4g s", u1, uEnd, (double)tran.t.back());
            L8(std::string("  info ") + b3);
            check(std::fabs(u1 - 6.32) < 0.1 && std::fabs(uEnd - 9.93) < 0.05, "RC nabijanie zodpoveda 1 - e^(-t/RC)");
            tranStepSet = 5e-6; tranScreenSet = 5e-3; tranCurT = 1e-3;
            setView(true);
            pumpAndRender();
            saveWindowPng(dir + L"\\transient.png");
            check(viewTran && tran.active && hTrEdit[0] == nullptr, "zalozka Priebehy sa zobrazi s grafom (bez poli)");
            setView(false);
            check(!viewTran, "navrat na schemu");
            tranStepSet = tranScreenSet = 0; tranCurT = -1;
        }
        std::wstring err2;
        loadCircuitText("EleCircuit 1\nR 0 0 6 0 0 0 1 \"R1\" r=1000\n", L"");
        check(!runTransient(1e-3, 1e-6, err2) && !err2.empty(), "prechodovy dej bez pristrojov vypise vysvetlenie");
        // jednotky: automaticky (predpony) / vzdy zakladne
        {
            check(fmtSI(0.005, L"A") == L"5 mA" && fmtSI(4700, L"Ω") == L"4.7 kΩ", "jednotky automaticky s predponami");
            g_baseUnits = true;
            double pv = 0;
            check(fmtSI(0.005, L"A") == L"0.005 A", "zakladne jednotky: 0.005 A");
            check(fmtSI(4700, L"Ω") == L"4700 Ω", "zakladne jednotky: 4700 Ω");
            check(fmtSI(-0.0123456, L"V") == L"-0.0123 V", "zakladne jednotky: zaporne napatie");
            check(fmtSI(1e-4, L"F") == L"0.0001 F" && fmtSI(0, L"A") == L"0 A", "zakladne jednotky: 0.0001 F, 0 A");
            check(fmtEdit(4.7e-5) == L"0.000047" && parseSI(fmtEdit(4.7e-5), pv) && std::fabs(pv - 4.7e-5) < 1e-15, "zakladne jednotky: editovanie 0.000047");
            g_baseUnits = false;
        }
        // farby vodicov podla uzlov + vlastna farba vodica
        loadCircuitText(kExamples[0].data, L"");
        sim.step();
        int prevMode = optWireMode;
        optWireMode = 1;
        Element* w = find(ET::Wire);
        if (w && !w->params.empty()) w->params[0].v = 1;
        pumpAndRender();
        saveWindowPng(dir + L"\\wires_nodes.png");
        check(w && w->params.size() == 1 && w->params[0].choices.size() == (size_t)kWireColors, "vodic ma volbu vlastnej farby");
        optWireMode = prevMode;
        loadCircuitText(saved, L"");
    }
    snprintf(b, sizeof b, "UI test: %d chyb", fails); L8(b);
}

static void runTests(const std::wstring& dir) {
    std::ofstream log(dir + L"\\log.txt", std::ios::binary);
    auto L8 = [&](const std::wstring& s) { log << toUtf8(s) << "\n"; };
    wchar_t fn[MAX_PATH];
    runUiTest(log, dir);
    for (int i = 0; i < kNumExamples; i++) {
        loadCircuitText(kExamples[i].data, L"");
        double simT = std::max(0.3, tdiv() * 10);
        int maxSteps = 400000, n = 0;
        LARGE_INTEGER a, b; QueryPerformanceCounter(&a);
        while (sim.t < simT && n < maxSteps) { if (!sim.step()) break; scopeSample(); n++; }
        QueryPerformanceCounter(&b);
        for (auto& e : sim.elems) e->advance(0.05f, (float)(1.0 / std::max(iMaxAuto, 1e-6)));
        pumpAndRender();
        swprintf_s(fn, L"%s\\ex%02d.png", dir.c_str(), i);
        saveWindowPng(fn);
        L8(L"=== " + std::to_wstring(i) + L": " + kExamples[i].name);
        {
            int nm = 0; for (auto& e : sim.elems) if (isMeter(e.get())) nm++;
            if (nm) L8((meterRows.size() == (size_t)nm ? L"  okienko pristrojov OK: " : L"  CHYBA okienko pristrojov: ") +
                       std::to_wstring(meterRows.size()) + L"/" + std::to_wstring(nm));
        }
        char hdr[200];
        snprintf(hdr, sizeof hdr, "t=%.6g s, steps=%d, %.1f ms, nodes=%d, err=", sim.t, n, (double)(b.QuadPart - a.QuadPart) * 1000.0 / qpf.QuadPart, sim.nNodes);
        log << hdr << toUtf8(sim.error) << "\n";
        for (auto& e : sim.elems) {
            if (e->type == ET::Wire) continue;
            std::vector<std::wstring> ls; e->infoLines(ls);
            std::wstring s = L"  [" + std::wstring(e->info().name) + L"] " + e->name + L" " + e->valueStr() + L" |";
            for (auto& x : ls) s += L" " + x + L";";
            L8(s);
        }
    }
    // kazdy prvok samostatne (nezapojeny) - nesmie vzniknut singularna matica
    for (int t = 0; t < (int)ET::COUNT; t++) {
        if ((ET)t == ET::Wire || (ET)t == ET::Label) continue;
        auto e = createElement((ET)t);
        e->p1 = { 0, 0 }; e->p2 = { elemInfo((ET)t).dx, elemInfo((ET)t).dy };
        sim.elems.clear(); sim.elems.push_back(std::move(e));
        sim.needRebuild = true; sim.build(); sim.reset();
        int n = 0; while (n < 2000 && sim.step()) n++;
        if (!sim.error.empty()) L8(L"!!! samostatne: " + std::wstring(elemInfo((ET)t).name) + L" -> " + sim.error);
    }
    // katalog vsetkych suciastok (IEC aj ANSI, tmava aj svetla tema)
    for (int pass = 0; pass < 3; pass++) {
        std::string txt = "EleCircuit 1\n";
        int k = 0;
        for (int t = 0; t < (int)ET::COUNT; t++) {
            if ((ET)t == ET::Wire) continue;
            auto e = createElement((ET)t);
            int col = k % 8, row = k / 8; k++;
            int dx = elemInfo((ET)t).dx, dy = elemInfo((ET)t).dy;
            e->p1 = { col * 9, row * 9 }; e->p2 = { col * 9 + dx, row * 9 + dy };
            e->uid = k;
            std::vector<std::unique_ptr<Element>> one; one.push_back(std::move(e));
            Sim tmp; tmp.elems = std::move(one);
            std::string s = tmp.serialize(false, {});
            txt += s.substr(s.find('\n') + 1);
        }
        g_symIEC = pass != 1;
        if (pass == 2) { setTheme(false); setAppDarkMode(false); applyThemeToWindow(); }
        loadCircuitText(txt, L"");
        for (int j = 0; j < 2000; j++) if (!sim.step()) break;
        pumpAndRender();
        swprintf_s(fn, L"%s\\catalog%d.png", dir.c_str(), pass);
        saveWindowPng(fn);
        L8(L"=== katalog " + std::to_wstring(pass) + L" err=" + sim.error);
    }
    g_symIEC = true; setTheme(true); setAppDarkMode(true); applyThemeToWindow();
    // anglictina + rezim Basic (svetla tema) a slovencina + Basic (tmava)
    g_lang = 1; prefMode = 0; layout(); setTheme(false); applyThemeToWindow();
    loadExample(0); clearSel(); buildProps(true);
    for (int j = 0; j < 3000; j++) if (!sim.step()) break;
    pumpAndRender();
    saveWindowPng(dir + L"\\ui_en_basic.png");
    g_lang = 0; layout(); setTheme(true); applyThemeToWindow();
    loadExample(0); clearSel(); buildProps(true);
    for (int j = 0; j < 3000; j++) if (!sim.step()) break;
    pumpAndRender();
    saveWindowPng(dir + L"\\ui_sk_basic.png");
    prefMode = 1; layout();
    // ziva ukazka s vybranou suciastkou - okno zachyti externy skript
    auto live = [&](int ex, ET selType, const wchar_t* marker, double secs) {
        loadCircuitText(kExamples[ex].data, L"");
        for (auto& e : sim.elems) if (e->type == selType) { e->sel = true; break; }
        buildProps(true);
        if (Element* s = singleSel()) { scopeAdd(s->uid, 0); }
        std::ofstream(dir + L"\\" + marker) << "x";
        LARGE_INTEGER a, b2; QueryPerformanceCounter(&a);
        for (;;) {
            MSG msg; while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
            frame(); Sleep(15);
            QueryPerformanceCounter(&b2);
            if ((double)(b2.QuadPart - a.QuadPart) / qpf.QuadPart > secs) break;
        }
    };
    live(5, ET::NPN, L"live1.ready", 9);
    setTheme(false); setAppDarkMode(false); applyThemeToWindow();
    live(7, ET::Timer555, L"live2.ready", 9);
    setTheme(true); setAppDarkMode(true); applyThemeToWindow();
}

// ================================================================ ponuky
static HMENU buildMenu(int which) {
    HMENU m = CreatePopupMenu();
    auto add = [&](int id, const wchar_t* t, bool chk = false, bool dis = false) {
        AppendMenuW(m, MF_STRING | (chk ? MF_CHECKED : 0) | (dis ? MF_GRAYED : 0), id, t);
    };
    auto sep = [&]() { AppendMenuW(m, MF_SEPARATOR, 0, nullptr); };
    switch (which) {
    case MENU_FILE:
        add(IDM_NEW, L2(L"Nový obvod\tCtrl+N", L"New circuit\tCtrl+N")); add(IDM_OPEN, L2(L"Otvoriť…\tCtrl+O", L"Open…\tCtrl+O")); sep();
        add(IDM_SAVE, L2(L"Uložiť\tCtrl+S", L"Save\tCtrl+S")); add(IDM_SAVEAS, L2(L"Uložiť ako…\tCtrl+Shift+S", L"Save as…\tCtrl+Shift+S")); sep();
        add(IDM_EXPORT, L2(L"Exportovať obrázok PNG…\tCtrl+E", L"Export PNG image…\tCtrl+E"));
        add(IDM_TRAN_CSV, L2(L"Exportovať priebehy do CSV…", L"Export waveforms to CSV…"), false, !tran.active); sep();
        add(IDM_SETTINGS, L2(L"Nastavenia…\tCtrl+,", L"Settings…\tCtrl+,")); sep();
        add(IDM_EXIT, L2(L"Koniec\tAlt+F4", L"Exit\tAlt+F4"));
        break;
    case MENU_EDIT: {
        bool s = selCount() > 0;
        add(IDM_UNDO, L2(L"Späť\tCtrl+Z", L"Undo\tCtrl+Z"), false, undoStack.empty()); add(IDM_REDO, L2(L"Znova\tCtrl+Y", L"Redo\tCtrl+Y"), false, redoStack.empty()); sep();
        add(IDM_CUT, L2(L"Vystrihnúť\tCtrl+X", L"Cut\tCtrl+X"), false, !s); add(IDM_COPY, L2(L"Kopírovať\tCtrl+C", L"Copy\tCtrl+C"), false, !s);
        add(IDM_PASTE, L2(L"Vložiť\tCtrl+V", L"Paste\tCtrl+V"), false, clipData.empty()); add(IDM_DUP, L2(L"Duplikovať\tCtrl+D", L"Duplicate\tCtrl+D"), false, !s);
        add(IDM_DEL, L2(L"Zmazať\tDel", L"Delete\tDel"), false, !s); sep();
        add(IDM_SELALL, L2(L"Vybrať všetko\tCtrl+A", L"Select all\tCtrl+A")); sep();
        add(IDM_ROT, L2(L"↻  Otočiť doprava\tR", L"↻  Rotate right\tR")); add(IDM_ROTL, L2(L"↺  Otočiť doľava\tShift+R", L"↺  Rotate left\tShift+R")); add(IDM_FLIP, L2(L"Zrkadliť / obrátiť polaritu\tF", L"Mirror / reverse polarity\tF"));
        break;
    }
    case MENU_VIEW:
        add(IDM_FIT, L2(L"Prispôsobiť zobrazenie\tHome", L"Fit view\tHome")); add(IDM_ZOOMIN, L2(L"Priblížiť\t+", L"Zoom in\t+")); add(IDM_ZOOMOUT, L2(L"Oddialiť\t−", L"Zoom out\t−")); sep();
        add(IDM_SCOPE, L2(L"Osciloskop", L"Oscilloscope"), showScope); add(IDM_VALUES, L2(L"Hodnoty a označenia", L"Values and designators"), optValues);
        add(IDM_DOTS, L2(L"Animácia prúdu", L"Current flow animation"), optDots); add(IDM_METERS, L2(L"Údaje meracích prístrojov", L"Meter readings panel"), optMeters); sep();
        add(IDM_SYM, L2(L"Značky ANSI (USA)", L"ANSI symbols (USA)"), !g_symIEC); sep();
        {
            auto sub = [&](const wchar_t* title, std::initializer_list<std::pair<int, const wchar_t*>> items, int checked) {
                HMENU s = CreatePopupMenu();
                for (auto& [id, t] : items) AppendMenuW(s, MF_STRING | (id == checked ? MF_CHECKED : 0), id, t);
                AppendMenuW(m, MF_POPUP, (UINT_PTR)s, title);
            };
            sub(L2(L"Farebná téma", L"Colour theme"), { { IDM_THEME_SYS, L2(L"Podľa systému Windows", L"Same as Windows") },
                { IDM_THEME_DARK, L2(L"Tmavá", L"Dark") }, { IDM_THEME_LIGHT, L2(L"Svetlá", L"Light") } }, IDM_THEME_SYS + prefTheme);
            sub(L2(L"Režim", L"Mode"), { { IDM_MODE_BASIC, L2(L"Basic – meranie elektrických obvodov", L"Basic – measuring electric circuits") },
                { IDM_MODE_EXT, L2(L"Extended – aj tranzistory, IO a logika", L"Extended – also transistors, ICs and logic") } }, IDM_MODE_BASIC + prefMode);
            sub(L"Jazyk / Language", { { IDM_LANG_SK, L"Slovenčina" }, { IDM_LANG_EN, L"English" } }, IDM_LANG_SK + g_lang);
            sub(L2(L"Farby vodičov", L"Wire colours"), { { IDM_WIRE_VOLT, L2(L"Podľa napätia", L"By voltage") },
                { IDM_WIRE_NODES, L2(L"Podľa uzlov (každý uzol iná farba)", L"By node (each node a different colour)") },
                { IDM_WIRE_PLAIN, L2(L"Jednotná farba", L"Single colour") } }, IDM_WIRE_VOLT + optWireMode);
        }
        sep(); add(IDM_SETTINGS, L2(L"Nastavenia…\tCtrl+,", L"Settings…\tCtrl+,"));
        break;
    case MENU_SIM:
        add(IDM_RUN, running ? L2(L"Pozastaviť\tMedzerník", L"Pause\tSpace") : L2(L"Spustiť\tMedzerník", L"Run\tSpace"));
        add(IDM_STEP, L2(L"Jeden krok\t.", L"Single step\t.")); add(IDM_RESET, L2(L"Reset (čas = 0)\tCtrl+R", L"Reset (time = 0)\tCtrl+R")); sep();
        add(IDM_TRAN, L2(L"Priebehy\tCtrl+T", L"Waveforms\tCtrl+T"), viewTran); sep();
        add(IDM_MEAS_IDEAL, L2(L"Ideálne meranie (prístroje neovplyvňujú obvod)", L"Ideal measurement (instruments do not affect the circuit)"), !g_realMeas);
        add(IDM_MEAS_REAL, L2(L"Reálne meranie (vnútorný odpor prístrojov a batérie)", L"Real measurement (internal resistance of meters and battery)"), g_realMeas);
       
        break;
    case MENU_HELP:
        add(IDM_HELP, L2(L"Ovládanie a klávesové skratky\tF1", L"Controls and keyboard shortcuts\tF1")); add(IDM_ABOUT, L2(L"O programe EleCircuit", L"About EleCircuit"));
        break;
    }
    return m;
}

// ================================================================ zmena jazyka, rezimu a temy
static void settingsSync();

static void setLanguage(int l) {
    l = std::clamp(l, 0, 1);
    if (l == g_lang) return;
    g_lang = l;
    ghost.reset();
    // popisky z ukazkovych obvodov prelozit do noveho jazyka
    for (auto& e : sim.elems) {
        e->name = trAny(e->name);
        for (auto& p : e->params) if (p.kind == PK::Text) p.s = trAny(p.s);
    }
    layout();
    buildProps(true);
    updateTitle();
    savePrefs();
    if (g_setWnd) PostMessageW(g_setWnd, WM_SET_REBUILD, 0, 0);
    setStatus(L2(L"Jazyk: slovenčina", L"Language: English"));
}

static void setMode(int m) {
    m = std::clamp(m, 0, 1);
    prefMode = m;
    if (basicMode() && tool != ET::COUNT && !isBasicElem(tool)) { tool = ET::COUNT; ghost.reset(); }
    palScroll = 0;
    savePrefs();
    settingsSync();
    bool extInCircuit = false;
    for (auto& e : sim.elems) if (!isBasicElem(e->type)) extInCircuit = true;
    if (!basicMode()) setStatus(L2(L"Režim Extended – dostupné sú všetky súčiastky.", L"Extended mode – all components are available."));
    else if (extInCircuit) setStatus(L2(L"Režim Basic – obvod obsahuje súčiastky z režimu Extended, stále fungujú.", L"Basic mode – the circuit contains Extended components; they still work."));
    else setStatus(L2(L"Režim Basic – meranie elektrických obvodov.", L"Basic mode – measuring electric circuits."));
    markDirty();
}

static void setWireMode(int m) {
    optWireMode = std::clamp(m, 0, 2);
    optVolt = optWireMode == 0;
    savePrefs();
    settingsSync();
    markDirty();
}

static void setBaseUnits(bool base) {
    g_baseUnits = base;
    savePrefs();
    settingsSync();
    // settingsSync() prepise aj polia krok / cas / rozsah v novych jednotkach
    setStatus(base ? L2(L"Jednotky: vždy základné (V, A, Ω, s) – napr. 0.005 A namiesto 5 mA.", L"Units: always base units (V, A, Ω, s) – e.g. 0.005 A instead of 5 mA.")
                   : L2(L"Jednotky: automaticky s predponami (mA, kΩ, µs).", L"Units: automatic with prefixes (mA, kΩ, µs)."));
    markDirty();
}

static void setRealMeas(bool real) {
    if (g_realMeas != real) {
        g_realMeas = real;
        sim.markDirty();        // znova opecati vnutorne odpory
        setStatus(real ? L2(L"Reálne meranie: vnútorný odpor voltmetra, ampérmetra a batérie zadajte dvojklikom na súčiastku (0 = ideálny).", L"Real measurement: set the internal resistance of a voltmeter, ammeter or battery by double-clicking it (0 = ideal).")
                       : L2(L"Ideálne meranie: prístroje neovplyvňujú obvod.", L"Ideal measurement: instruments do not affect the circuit."));
    }
    savePrefs();
    settingsSync();
    markDirty();
}

static void setThemePref(int t) {
    prefTheme = std::clamp(t, 0, 2);
    applyTheme();
    savePrefs();
}

static void setAccentPref(int a) {
    prefAccent = std::clamp(a, 0, 1);
    applyTheme();
    savePrefs();
}

// ================================================================ okno Nastavenia
enum {
    SC_LANG = 3000, SC_MODE, SC_THEME, SC_ACCENT, SC_SYM, SC_DT, SC_VRANGE, SC_REAL, SC_WIREMODE, SC_TSCREEN,
    SC_VALUES = 3010, SC_DOTS, SC_VOLT, SC_METERS,
    SC_DEFAULTS = 3020,
    SC_UNITS = 3030,
    SC_ASSOC = 3040,
    SC_LABEL = 3100, SC_DESC = 3101, SC_HDR = 3102,
    SC_CHKLABEL = 3110,          // + (id - SC_VALUES): klikatelny popis zaskrtavacieho policka
};
static HFONT hSetBold = nullptr;
static bool setPositioned = false;

// ---------------------------------------------------------------- priradenie suborov .ecir (otvaranie dvojklikom)
// zapisuje sa iba do HKCU\Software\Classes (bez prav spravcu); exe je prenosne, preto sa zapina tlacidlom v Nastaveniach
static const wchar_t* kAssocExt = L"Software\\Classes\\.ecir";
static const wchar_t* kAssocProg = L"Software\\Classes\\EleCircuit.Circuit";
static std::wstring exePath() {
    wchar_t b[2048]; DWORD n = GetModuleFileNameW(nullptr, b, 2048);
    return std::wstring(b, n);
}
// true = program bezi ako aplikacia z Microsoft Store (balik MSIX); priradenie .ecir vtedy zabezpeci samotny balik
static bool isPackaged() {
    UINT32 n = 0;
    return GetCurrentPackageFullName(&n, nullptr) == ERROR_INSUFFICIENT_BUFFER;
}
static std::wstring assocCmd() { return L"\"" + exePath() + L"\" \"%1\""; }
static std::wstring regStr(const wchar_t* key) {
    wchar_t b[2048]; DWORD sz = sizeof b;
    if (RegGetValueW(HKEY_CURRENT_USER, key, nullptr, RRF_RT_REG_SZ, nullptr, b, &sz) != ERROR_SUCCESS) return L"";
    return b;
}
static bool regPut(const wchar_t* key, const std::wstring& v) {
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, key, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS) return false;
    LONG r = RegSetValueExW(k, nullptr, 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)((v.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}
// true = .ecir je priradene prave tomuto exe (ak sa exe presunie, treba priradit znova)
static bool assocIsSet() {
    return regStr(kAssocExt) == L"EleCircuit.Circuit" &&
           _wcsicmp(regStr((std::wstring(kAssocProg) + L"\\shell\\open\\command").c_str()).c_str(), assocCmd().c_str()) == 0;
}
static bool assocSet(bool on) {
    bool ok = true;
    if (on) {
        std::wstring p = kAssocProg;
        ok = regPut(kAssocExt, L"EleCircuit.Circuit") &&
             regPut(kAssocProg, L2(L"Obvod EleCircuit", L"EleCircuit circuit")) &&
             regPut((p + L"\\DefaultIcon").c_str(), L"\"" + exePath() + L"\",0") &&
             regPut((p + L"\\shell\\open\\command").c_str(), assocCmd());
    } else {
        RegDeleteTreeW(HKEY_CURRENT_USER, kAssocProg);
        if (regStr(kAssocExt) == L"EleCircuit.Circuit") RegDeleteTreeW(HKEY_CURRENT_USER, kAssocExt);
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    return ok;
}
static const wchar_t* assocBtnText() {
    return assocIsSet() ? L2(L"Zrušiť otváranie .ecir", L"Unlink .ecir files") : L2(L"Otvárať .ecir dvojklikom", L"Open .ecir on double-click");
}

static void settingsSync() {
    HWND h = g_setWnd;
    if (!h) return;
    auto cb = [&](int id, int v) { if (HWND c = GetDlgItem(h, id)) if ((int)SendMessageW(c, CB_GETCURSEL, 0, 0) != v) SendMessageW(c, CB_SETCURSEL, v, 0); };
    auto ck = [&](int id, bool v) { if (HWND c = GetDlgItem(h, id)) SendMessageW(c, BM_SETCHECK, v ? BST_CHECKED : BST_UNCHECKED, 0); };
    cb(SC_LANG, g_lang); cb(SC_MODE, prefMode); cb(SC_REAL, g_realMeas ? 1 : 0); cb(SC_WIREMODE, optWireMode); cb(SC_UNITS, g_baseUnits ? 1 : 0); cb(SC_THEME, prefTheme); cb(SC_ACCENT, prefAccent); cb(SC_SYM, g_symIEC ? 0 : 1);
    if (GetFocus() != GetDlgItem(h, SC_DT)) SetDlgItemTextW(h, SC_DT, fmtSI(sim.dt, L"s").c_str());
    if (GetFocus() != GetDlgItem(h, SC_TSCREEN)) SetDlgItemTextW(h, SC_TSCREEN, fmtSI(tranScreen(), L"s").c_str());
    if (GetFocus() != GetDlgItem(h, SC_VRANGE)) SetDlgItemTextW(h, SC_VRANGE, fmtSI(optVRange, L"V").c_str());
    ck(SC_VALUES, optValues); ck(SC_DOTS, optDots); ck(SC_VOLT, optVolt); ck(SC_METERS, optMeters);
}

static void settingsBuild() {
    HWND h = g_setWnd;
    if (!h) return;
    SendMessageW(h, WM_SETREDRAW, FALSE, 0);
    for (HWND c = GetWindow(h, GW_CHILD); c; c = GetWindow(h, GW_CHILD)) DestroyWindow(c);
    if (hSetBold) DeleteObject(hSetBold);
    hSetBold = CreateFontW(-(int)std::lround(15 * S), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    SetWindowTextW(h, L2(L"Nastavenia – EleCircuit", L"Settings – EleCircuit"));

    auto px = [](float v) { return (int)std::lround(v * S); };
    int W = px(560), pad = px(24), lw = px(190), lx = pad, cx = lx + lw + px(12), cw = W - cx - pad, fw = W - 2 * pad;
    int y = px(16), ch = px(30);
    auto mk = [&](const wchar_t* cls, const wchar_t* txt, DWORD st, int x, int yy, int w, int hh, int id, HFONT f = nullptr) {
        HWND c = CreateWindowExW(0, cls, txt, WS_CHILD | WS_VISIBLE | st, x, yy, w, hh, h, (HMENU)(INT_PTR)id, g_inst, nullptr);
        SendMessageW(c, WM_SETFONT, (WPARAM)(f ? f : hUiFont), FALSE);
        return c;
    };
    auto header = [&](const wchar_t* t) {
        mk(L"STATIC", t, SS_LEFT, lx, y, fw, px(22), SC_HDR, hSetBold);
        y += px(30);
    };
    auto combo = [&](const wchar_t* label, int id, std::initializer_list<const wchar_t*> items, int sel) {
        mk(L"STATIC", label, SS_LEFT | SS_CENTERIMAGE, lx, y, lw, ch, SC_LABEL);
        HWND c = mk(WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, cx, y, cw, px(300), id);
        for (auto s : items) SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)s);
        SendMessageW(c, CB_SETCURSEL, sel, 0);
        themeCtl(c, true);
        y += px(38);
    };
    auto check = [&](const wchar_t* label, int id, bool on) {
        int bs = px(18);
        HWND b = mk(L"BUTTON", L"", BS_AUTOCHECKBOX | WS_TABSTOP, lx, y + (ch - bs) / 2, bs, bs, id);
        SendMessageW(b, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0);
        themeCtl(b, false);
        mk(L"STATIC", label, SS_LEFT | SS_CENTERIMAGE | SS_NOTIFY, lx + px(28), y, fw - px(28), ch, SC_CHKLABEL + (id - SC_VALUES));
        y += px(34);
    };
    auto edit = [&](const wchar_t* label, int id, const std::wstring& txt) {
        mk(L"STATIC", label, SS_LEFT | SS_CENTERIMAGE, lx, y, lw, ch, SC_LABEL);
        HWND c = mk(L"EDIT", txt.c_str(), WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, cx, y, cw, ch, id);
        SendMessageW(c, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(4, 4));
        themeCtl(c, false);
        y += px(38);
    };
    auto desc = [&](const wchar_t* t, int lines) {
        mk(L"STATIC", t, SS_LEFT, lx, y - px(4), fw, px(20.0f * lines), SC_DESC);
        y += px(20.0f * lines + 8);
    };

    header(L2(L"Všeobecné", L"General"));
    combo(L"Jazyk / Language", SC_LANG, { L"Slovenčina", L"English" }, g_lang);
    combo(L2(L"Režim", L"Mode"), SC_MODE, { L2(L"Basic – meranie elektrických obvodov", L"Basic – measuring electric circuits"),
        L2(L"Extended – všetky súčiastky", L"Extended – all components") }, prefMode);
    combo(L2(L"Meranie", L"Measurement"), SC_REAL, { L2(L"Ideálne – prístroje neovplyvňujú obvod", L"Ideal – meters do not affect the circuit"),
        L2(L"Reálne – vnútorný odpor prístrojov a batérie", L"Real – internal resistance of meters and battery") }, g_realMeas ? 1 : 0);
    combo(L2(L"Jednotky", L"Units"), SC_UNITS, { L2(L"Automaticky – predpony (mA, kΩ, µs)", L"Automatic – prefixes (mA, kΩ, µs)"),
        L2(L"Vždy základné (V, A, Ω, s)", L"Always base units (V, A, Ω, s)") }, g_baseUnits ? 1 : 0);
    y += px(4);

    header(L2(L"Vzhľad", L"Appearance"));
    combo(L2(L"Farebná téma", L"Colour theme"), SC_THEME, { L2(L"Podľa systému Windows", L"Same as Windows"), L2(L"Tmavá", L"Dark"), L2(L"Svetlá", L"Light") }, prefTheme);
    combo(L2(L"Farba zvýraznenia", L"Accent colour"), SC_ACCENT, { L2(L"Podľa systému Windows", L"Same as Windows"), L2(L"Predvolená modrá", L"Default blue") }, prefAccent);
    combo(L2(L"Farby vodičov", L"Wire colours"), SC_WIREMODE, { L2(L"Podľa napätia", L"By voltage"),
        L2(L"Podľa uzlov – každý uzol iná farba", L"By node – each node a different colour"), L2(L"Jednotná farba", L"Single colour") }, optWireMode);
    combo(L2(L"Schematické značky", L"Schematic symbols"), SC_SYM, { L2(L"IEC / STN EN 60617 (Európa)", L"IEC / EN 60617 (Europe)"), L"ANSI (USA)" }, g_symIEC ? 0 : 1);
    y += px(6);

    header(L2(L"Zobrazenie obvodu", L"Circuit display"));
    check(L2(L"Zobraziť hodnoty a označenia súčiastok", L"Show component values and designators"), SC_VALUES, optValues);
    check(L2(L"Animácia toku prúdu (pohyblivé bodky)", L"Animate current flow (moving dots)"), SC_DOTS, optDots);
    check(L2(L"Okienko s údajmi voltmetrov a ampérmetrov", L"Panel with voltmeter and ammeter readings"), SC_METERS, optMeters);
    y += px(6);

    header(L2(L"Simulácia", L"Simulation"));
    edit(L2(L"Časový krok", L"Time step"), SC_DT, fmtSI(sim.dt, L"s"));
    edit(L2(L"Čas priebehov", L"Waveform time"), SC_TSCREEN, fmtSI(tranScreen(), L"s"));
    edit(L2(L"Rozsah farieb napätia", L"Voltage colour range"), SC_VRANGE, fmtSI(optVRange, L"V"));
    desc(L2(L"Menší krok = presnejšie, ale pomalšie. Rozsah 0 = automaticky.", L"Smaller step = more accurate but slower. Range 0 = automatic."), 1);
    y += px(4);

    int bh = px(32), bw = px(130);
    HWND bd = mk(L"BUTTON", L2(L"Predvolené", L"Defaults"), BS_PUSHBUTTON | WS_TABSTOP, W - pad - 2 * bw - px(10), y, bw, bh, SC_DEFAULTS);
    HWND bc = mk(L"BUTTON", L2(L"Zavrieť", L"Close"), BS_DEFPUSHBUTTON | WS_TABSTOP, W - pad - bw, y, bw, bh, IDOK);
    themeCtl(bd, false); themeCtl(bc, false);
    if (!isPackaged()) {   // verzia zo Store ma priradenie .ecir v baliku
        HWND ba = mk(L"BUTTON", assocBtnText(), BS_PUSHBUTTON | WS_TABSTOP, pad, y, W - 2 * pad - 2 * bw - px(20), bh, SC_ASSOC);
        themeCtl(ba, false);
    }
    y += bh + pad;

    // velkost okna podla obsahu
    RECT r = { 0, 0, W, y };
    DWORD st = (DWORD)GetWindowLongW(h, GWL_STYLE), ex = (DWORD)GetWindowLongW(h, GWL_EXSTYLE);
    AdjustWindowRectExForDpi(&r, st, FALSE, ex, GetDpiForWindow(h));
    int ww = r.right - r.left, wh = r.bottom - r.top;
    if (!setPositioned) {
        RECT o; GetWindowRect(g_hwnd, &o);
        SetWindowPos(h, nullptr, o.left + ((o.right - o.left) - ww) / 2, o.top + ((o.bottom - o.top) - wh) / 2, ww, wh, SWP_NOZORDER | SWP_NOACTIVATE);
        setPositioned = true;
    } else SetWindowPos(h, nullptr, 0, 0, ww, wh, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE);
    BOOL dark = T.dark ? TRUE : FALSE;
    DwmSetWindowAttribute(h, 20, &dark, sizeof dark);
    SendMessageW(h, WM_SETREDRAW, TRUE, 0);
    RedrawWindow(h, nullptr, nullptr, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
}

// precita polia Casovy krok / Rozsah farieb; neplatny text vrati na povodnu hodnotu
static void settingsApplyEdits() {
    if (!g_setWnd) return;
    const int ids[2] = { SC_DT, SC_VRANGE };
    for (int i = 0; i < 2; i++) {
        wchar_t buf[128]; GetDlgItemTextW(g_setWnd, ids[i], buf, 128);
        double v;
        if (parseSI(buf, v) && v != settingsP[i].v) { settingsP[i].v = v; applySetting(i); setModified(); }
    }
    {
        wchar_t buf[128]; GetDlgItemTextW(g_setWnd, SC_TSCREEN, buf, 128);
        double v;
        if (parseSI(buf, v) && v > 0 && std::fabs(v - tranScreen()) > 1e-15) { tranScreenSet = v; if (viewTran) tranCompute(); }
        SetDlgItemTextW(g_setWnd, SC_TSCREEN, fmtSI(tranScreen(), L"s").c_str());
    }
    if (viewTran && tran.active && std::fabs(tran.dt - sim.dt) > 1e-15) tranCompute();
    SetDlgItemTextW(g_setWnd, SC_DT, fmtSI(sim.dt, L"s").c_str());
    SetDlgItemTextW(g_setWnd, SC_VRANGE, fmtSI(optVRange, L"V").c_str());
}

static void closeSettings() {
    if (!g_setWnd) return;
    settingsApplyEdits();
    EnableWindow(g_hwnd, TRUE);
    SetActiveWindow(g_hwnd);
    DestroyWindow(g_setWnd);
}

static void settingsDefaults() {
    LANGID ui = PRIMARYLANGID(GetUserDefaultUILanguage());
    g_symIEC = 1; optValues = optDots = optVolt = optMeters = true; optWireMode = 0;
    setRealMeas(false);
    g_baseUnits = false;
    prefAccent = 0;
    prefTheme = 0;
    setMode(0);
    computeTheme();
    applyThemeToWindow();
    int l = (ui == LANG_SLOVAK || ui == LANG_CZECH) ? 0 : 1;
    if (l != g_lang) setLanguage(l);
    savePrefs();
    PostMessageW(g_setWnd, WM_SET_REBUILD, 0, 0);
    markDirty();
}

static LRESULT CALLBACK SettingsProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_ERASEBKGND: {
        RECT rc; GetClientRect(h, &rc);
        FillRect((HDC)wp, &rc, hbrPanel);
        return 1;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN: {
        HDC dc = (HDC)wp;
        int id = GetDlgCtrlID((HWND)lp);
        SetTextColor(dc, CR(id == SC_DESC ? T.textDim : T.text));
        SetBkColor(dc, CR(T.panel));
        return (LRESULT)hbrPanel;
    }
    case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: {
        HDC dc = (HDC)wp;
        SetTextColor(dc, CR(T.text)); SetBkColor(dc, CR(T.editBg));
        return (LRESULT)hbrEdit;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (code == CBN_SELCHANGE) {
            int sel = (int)SendMessageW((HWND)lp, CB_GETCURSEL, 0, 0);
            switch (id) {
            case SC_LANG: setLanguage(sel); break;
            case SC_MODE: setMode(sel); break;
            case SC_REAL: setRealMeas(sel == 1); break;
            case SC_UNITS: setBaseUnits(sel == 1); break;
            case SC_WIREMODE: setWireMode(sel); break;
            case SC_THEME: setThemePref(sel); break;
            case SC_ACCENT: setAccentPref(sel); break;
            case SC_SYM: g_symIEC = sel == 0 ? 1 : 0; savePrefs(); markDirty(); break;
            }
            return 0;
        }
        if (id >= SC_CHKLABEL && id < SC_CHKLABEL + 4 && code == STN_CLICKED) {
            HWND b = GetDlgItem(h, SC_VALUES + (id - SC_CHKLABEL));
            SendMessageW(b, BM_SETCHECK, SendMessageW(b, BM_GETCHECK, 0, 0) == BST_CHECKED ? BST_UNCHECKED : BST_CHECKED, 0);
            id = SC_VALUES + (id - SC_CHKLABEL);
            code = BN_CLICKED;
        }
        if (id >= SC_VALUES && id <= SC_METERS && code == BN_CLICKED) {
            bool on = SendMessageW(GetDlgItem(h, id), BM_GETCHECK, 0, 0) == BST_CHECKED;
            if (id == SC_VALUES) optValues = on;
            else if (id == SC_DOTS) optDots = on;
            else if (id == SC_METERS) optMeters = on;
            else if (id == SC_VOLT) optVolt = on;
            savePrefs();
            markDirty();
            return 0;
        }
        if ((id == SC_DT || id == SC_VRANGE || id == SC_TSCREEN) && code == EN_KILLFOCUS) { settingsApplyEdits(); return 0; }
        if (id == SC_DEFAULTS) { settingsDefaults(); return 0; }
        if (id == SC_ASSOC) {
            bool on = !assocIsSet();
            if (assocSet(on)) setStatus(on ? L2(L"Súbory .ecir sa teraz otvárajú v EleCircuit dvojklikom.", L".ecir files now open in EleCircuit on double-click.")
                                           : L2(L"Otváranie súborov .ecir dvojklikom bolo zrušené.", L".ecir files are no longer linked to EleCircuit."));
            else setStatus(L2(L"Priradenie súborov .ecir sa nepodarilo.", L"Could not link .ecir files."), true);
            SetDlgItemTextW(h, SC_ASSOC, assocBtnText());
            return 0;
        }
        if (id == IDOK || id == IDCANCEL) { closeSettings(); return 0; }
        return 0;
    }
    case WM_SET_REBUILD:
        settingsBuild();
        return 0;
    case WM_CLOSE:
        closeSettings();
        return 0;
    case WM_DESTROY:
        g_setWnd = nullptr;
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

static void openSettings() {
    if (testMode) return;
    if (g_setWnd) { SetForegroundWindow(g_setWnd); return; }
    static bool reg = false;
    if (!reg) {
        WNDCLASSEXW wc{ sizeof wc };
        wc.lpfnWndProc = SettingsProc;
        wc.hInstance = g_inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"EleCircuitSettings";
        RegisterClassExW(&wc);
        reg = true;
    }
    setPositioned = false;
    g_setWnd = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, L"EleCircuitSettings", L"", WS_POPUP | WS_CAPTION | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, 100, 100, g_hwnd, nullptr, g_inst, nullptr);
    if (!g_setWnd) return;
    settingsBuild();
    EnableWindow(g_hwnd, FALSE);
    ShowWindow(g_setWnd, SW_SHOW);
    if (HWND c = GetDlgItem(g_setWnd, SC_LANG)) SetFocus(c);
}

// ================================================================ okno Vlastnosti suciastky (dvojklik)
static bool openPropDlg(Element* e, bool force = false);
static HWND g_propWnd = nullptr;
static int propDlgUid = -1;
struct PDCtl { HWND h; int pi; };          // pi = index parametra, -1 = oznacenie
static std::vector<PDCtl> pdCtls;
enum { PD_CTL = 4000, PD_LABEL = 4800, PD_HDR, PD_DESC, PD_ERR };

static void closePropDlg() {
    if (!g_propWnd) return;
    EnableWindow(g_hwnd, TRUE);
    SetActiveWindow(g_hwnd);
    DestroyWindow(g_propWnd);
}

// precita tabulku, overi hodnoty a zapise ich do suciastky (jeden krok Spat)
static bool applyPropDlg() {
    Element* e = sim.findUid(propDlgUid);
    if (!e) return true;
    std::wstring newName = e->name;
    std::vector<Param> np = e->params;
    wchar_t buf[4096];
    for (auto& c : pdCtls) {
        if (c.pi < 0) { GetWindowTextW(c.h, buf, 4096); newName = buf; continue; }
        Param& p = np[c.pi];
        if (p.kind == PK::Num) {
            GetWindowTextW(c.h, buf, 4096);
            double v;
            if (!parseSI(buf, v)) {
                MessageBeep(MB_ICONWARNING);
                SetDlgItemTextW(g_propWnd, PD_ERR, (std::wstring(L2(L"Neplatná hodnota: ", L"Invalid value: ")) + tr(p.label) +
                    L2(L". Príklady: 4.7k, 4k7, 100n, 2,2M, 10u", L". Examples: 4.7k, 4k7, 100n, 2.2M, 10u")).c_str());
                SetFocus(c.h);
                SendMessageW(c.h, EM_SETSEL, 0, -1);
                return false;
            }
            p.v = v;
        } else if (p.kind == PK::Choice) {
            int s = (int)SendMessageW(c.h, CB_GETCURSEL, 0, 0);
            if (s >= 0) p.v = s;
        } else if (p.kind == PK::Slider) {
            int pos = (int)SendMessageW(c.h, TBM_GETPOS, 0, 0);
            int orig = (int)std::lround((p.v - p.lo) / (p.hi - p.lo) * 1000);
            if (pos != orig) p.v = p.lo + (p.hi - p.lo) * pos / 1000.0;
        } else {
            GetWindowTextW(c.h, buf, 4096);
            std::wstring s;
            for (const wchar_t* q = buf; *q; q++) if (*q != L'\r') s += *q;
            p.s = s;
        }
    }
    bool changed = newName != e->name;
    for (size_t i = 0; i < np.size(); i++) if (np[i].v != e->params[i].v || np[i].s != e->params[i].s) changed = true;
    if (!changed) return true;
    pushUndo();
    e->name = newName;
    for (size_t i = 0; i < np.size(); i++) {
        bool d = np[i].v != e->params[i].v || np[i].s != e->params[i].s;
        e->params[i] = np[i];
        if (d) e->onParam(np[i].key);
    }
    e->refresh();
    sim.needRebuild = true;
    sim.markDirty();
    buildProps(true);
    setStatus(L2(L"Uložené vlastnosti: ", L"Properties saved: ") + e->title());
    markDirty();
    return true;
}

static LRESULT CALLBACK PropDlgProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_ERASEBKGND: {
        RECT rc; GetClientRect(h, &rc);
        FillRect((HDC)wp, &rc, hbrPanel);
        return 1;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN: {
        HDC dc = (HDC)wp;
        int id = GetDlgCtrlID((HWND)lp);
        SetTextColor(dc, CR(id == PD_DESC ? T.textDim : id == PD_ERR ? T.error : T.text));
        SetBkColor(dc, CR(T.panel));
        return (LRESULT)hbrPanel;
    }
    case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: {
        HDC dc = (HDC)wp;
        SetTextColor(dc, CR(T.text)); SetBkColor(dc, CR(T.editBg));
        return (LRESULT)hbrEdit;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) { if (applyPropDlg()) closePropDlg(); return 0; }
        if (LOWORD(wp) == IDCANCEL) { closePropDlg(); return 0; }
        return 0;
    case WM_CLOSE:
        closePropDlg();
        return 0;
    case WM_DESTROY:
        g_propWnd = nullptr;
        pdCtls.clear();
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

// otvori tabulku vlastnosti; false = suciastka nema co nastavit (vodic, uzemnenie)
static bool openPropDlg(Element* e, bool force) {
    if (!e || (testMode && !force)) return false;
    if (e->params.empty() && !*e->info().prefix) return false;
    if (g_propWnd) closePropDlg();
    static bool reg = false;
    if (!reg) {
        WNDCLASSEXW wc{ sizeof wc };
        wc.lpfnWndProc = PropDlgProc;
        wc.hInstance = g_inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"EleCircuitProps";
        RegisterClassExW(&wc);
        reg = true;
    }
    clearSel(); e->sel = true; buildProps(true);
    propDlgUid = e->uid;
    pdCtls.clear();
    HWND h = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, L"EleCircuitProps",
        (std::wstring(L2(L"Vlastnosti – ", L"Properties – ")) + e->title()).c_str(), WS_POPUP | WS_CAPTION | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, 100, 100, g_hwnd, nullptr, g_inst, nullptr);
    if (!h) return false;
    g_propWnd = h;
    if (!hSetBold) hSetBold = CreateFontW(-(int)std::lround(15 * S), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

    auto px = [](float v) { return (int)std::lround(v * S); };
    int W = px(480), pad = px(22), lw = px(200), lx = pad, cx = lx + lw + px(10), cw = W - cx - pad, fw = W - 2 * pad;
    int y = px(16), ch = px(28);
    auto mk = [&](DWORD exs, const wchar_t* cls, const wchar_t* txt, DWORD st, int x, int yy, int w, int hh, int id, HFONT f = nullptr) {
        HWND c = CreateWindowExW(exs, cls, txt, WS_CHILD | WS_VISIBLE | st, x, yy, w, hh, h, (HMENU)(INT_PTR)id, g_inst, nullptr);
        SendMessageW(c, WM_SETFONT, (WPARAM)(f ? f : hUiFont), FALSE);
        return c;
    };
    mk(0, L"STATIC", e->title().c_str(), SS_LEFT | SS_NOPREFIX, lx, y, fw, px(22), PD_HDR, hSetBold);
    y += px(26);
    mk(0, L"STATIC", e->info().help, SS_LEFT | SS_NOPREFIX, lx, y, fw, px(38), PD_DESC);
    y += px(46);
    auto edit = [&](const wchar_t* label, const std::wstring& txt, int pi, bool multi) {
        mk(0, L"STATIC", label, SS_LEFT | SS_NOPREFIX | (multi ? 0 : SS_CENTERIMAGE), lx, y, lw, ch, PD_LABEL);
        int hh = multi ? px(80) : ch;
        DWORD st = WS_TABSTOP | (multi ? (ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | WS_VSCROLL) : ES_AUTOHSCROLL);
        HWND c = mk(WS_EX_CLIENTEDGE, L"EDIT", txt.c_str(), st, cx, y, cw, hh, PD_CTL + (int)pdCtls.size());
        SendMessageW(c, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(4, 4));
        themeCtl(c, true);
        pdCtls.push_back({ c, pi });
        y += hh + px(10);
    };
    bool anyNum = false;
    if (*e->info().prefix) edit(L2(L"Označenie", L"Designator"), e->name, -1, false);
    for (int i = 0; i < (int)e->params.size(); i++) {
        Param& p = e->params[i];
        std::wstring label = tr(p.label) + (p.unit.empty() ? L"" : L"  [" + p.unit + L"]");
        if (p.kind == PK::Num) { edit(label.c_str(), fmtEdit(p.v), i, false); anyNum = true; }
        else if (p.kind == PK::Text) edit(label.c_str(), p.s, i, true);
        else if (p.kind == PK::Choice) {
            mk(0, L"STATIC", label.c_str(), SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE, lx, y, lw, ch, PD_LABEL);
            HWND c = mk(0, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, cx, y, cw, px(300), PD_CTL + (int)pdCtls.size());
            for (auto& s : p.choices) SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)tr(s).c_str());
            SendMessageW(c, CB_SETCURSEL, (WPARAM)std::clamp((int)p.v, 0, (int)p.choices.size() - 1), 0);
            themeCtl(c, true);
            pdCtls.push_back({ c, i });
            y += ch + px(10);
        } else {
            mk(0, L"STATIC", label.c_str(), SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE, lx, y, lw, ch, PD_LABEL);
            HWND c = mk(0, TRACKBAR_CLASSW, L"", WS_TABSTOP | TBS_NOTICKS | TBS_HORZ, cx, y, cw, ch, PD_CTL + (int)pdCtls.size());
            SendMessageW(c, TBM_SETRANGE, TRUE, MAKELPARAM(0, 1000));
            SendMessageW(c, TBM_SETPOS, TRUE, (LPARAM)std::lround((p.v - p.lo) / (p.hi - p.lo) * 1000));
            themeCtl(c, false);
            pdCtls.push_back({ c, i });
            y += ch + px(10);
        }
    }
    y += px(2);
    if (anyNum) {
        mk(0, L"STATIC", L2(L"Hodnoty môžete písať s predponami, napr. 4.7k, 4k7, 100n, 2,2M, 10u, 1m.",
            L"You can type values with prefixes, e.g. 4.7k, 4k7, 100n, 2.2M, 10u, 1m."), SS_LEFT, lx, y, fw, px(40), PD_DESC);
        y += px(42);
    }
    mk(0, L"STATIC", L"", SS_LEFT, lx, y, fw, px(38), PD_ERR);
    y += px(40);
    int bh = px(32), bw = px(120);
    HWND bOk = mk(0, L"BUTTON", L"OK", BS_DEFPUSHBUTTON | WS_TABSTOP, W - pad - 2 * bw - px(10), y, bw, bh, IDOK);
    HWND bCa = mk(0, L"BUTTON", L2(L"Zrušiť", L"Cancel"), BS_PUSHBUTTON | WS_TABSTOP, W - pad - bw, y, bw, bh, IDCANCEL);
    themeCtl(bOk, false); themeCtl(bCa, false);
    y += bh + pad;

    RECT r = { 0, 0, W, y };
    AdjustWindowRectExForDpi(&r, (DWORD)GetWindowLongW(h, GWL_STYLE), FALSE, (DWORD)GetWindowLongW(h, GWL_EXSTYLE), GetDpiForWindow(h));
    int ww = r.right - r.left, wh = r.bottom - r.top;
    RECT o; GetWindowRect(g_hwnd, &o);
    SetWindowPos(h, nullptr, o.left + ((o.right - o.left) - ww) / 2, o.top + ((o.bottom - o.top) - wh) / 2, ww, wh, SWP_NOZORDER | SWP_NOACTIVATE);
    BOOL dark = T.dark ? TRUE : FALSE;
    DwmSetWindowAttribute(h, 20, &dark, sizeof dark);
    EnableWindow(g_hwnd, FALSE);
    ShowWindow(h, SW_SHOW);
    // kurzor do prvej hodnoty (nie do oznacenia), cela hodnota oznacena
    HWND first = nullptr;
    for (auto& c : pdCtls) if (c.pi >= 0) { first = c.h; break; }
    if (!first && !pdCtls.empty()) first = pdCtls[0].h;
    if (first) { SetFocus(first); SendMessageW(first, EM_SETSEL, 0, -1); }
    return true;
}

// test: otvori okno Vlastnosti, zapise text do pola parametra pi a potvrdi ho
static bool testPropSet(Element* e, int pi, const wchar_t* txt) {
    if (!openPropDlg(e, true)) return false;
    bool ok = false;
    for (auto& c : pdCtls) if (c.pi == pi) { SetWindowTextW(c.h, txt); ok = true; }
    ok = ok && applyPropDlg();
    closePropDlg();
    return ok;
}

static void showHelp() {
    if (g_lang == 1) {
        MessageBoxW(g_hwnd,
            L"PLACING COMPONENTS\n"
            L"• Pick a component in the left panel and click (or drag) on the canvas. One is placed; pick it again for another.\n"
            L"• Wire: press W, then drag from point to point – a corner is added automatically.\n"
            L"• You can also drag a wire straight from any component terminal.\n"
            L"• A terminal placed on a wire is connected to it automatically.\n\n"
            L"MODES\n"
            L"• Basic – measuring electric circuits (sources, R, C, L, switches, diodes, meters).\n"
            L"• Extended – everything, including transistors, op-amp, 555 timer and digital logic.\n"
            L"• Switch modes above the component list or in Settings (Ctrl+,).\n\n"
            L"EDITING\n"
            L"• Click = select, Ctrl+click = add to selection, drag on empty canvas = box selection.\n"
            L"• Dragging selected items moves them (connected wires stretch).\n"
            L"• The squares at the ends of a selected component change its length and direction.\n"
            L"• Enter values with prefixes: 4.7k, 4k7, 100n, 2.2M, 10u, 1m.\n\n"
            L"SIMULATION\n"
            L"• Click switches, push buttons and logic inputs to toggle them; turn a potentiometer with the mouse wheel.\n"
            L"• Hover over a component to see its voltage, current and power.\n"
            L"• Right-click a component → add a trace to the oscilloscope.\n"
            L"• Wire colour: green = positive voltage, red = negative, grey = 0 V. Yellow dots = current flow.\n\n"
            L"KEYS\n"
            L"R / Shift+R rotate right / left · F mirror / reverse polarity · Del delete · Arrows move\n"
            L"Ctrl+Z / Ctrl+Y undo / redo · Ctrl+C / X / V / D copy / cut / paste / duplicate\n"
            L"Space run / pause · . single step · Ctrl+R reset\n"
            L"Home fit view · wheel zoom · right / middle button drag to pan\n"
            L"Ctrl+N / O / S new / open / save · Ctrl+E export PNG · Ctrl+T waveforms · Ctrl+, settings · Esc cancel",
            L"EleCircuit – controls", MB_OK | MB_ICONINFORMATION);
        return;
    }
    MessageBoxW(g_hwnd,
        L"UMIESTNENIE SÚČIASTOK\n"
        L"• Vyberte súčiastku v ľavom paneli a kliknite (alebo ťahajte) v ploche. Vloží sa jedna, ďalšiu vyberiete znova.\n"
        L"• Vodič: kláves W, potom ťahajte z bodu do bodu – vytvorí sa aj zalomenie.\n"
        L"• Vodič môžete ťahať aj priamo zo svorky ľubovoľnej súčiastky.\n"
        L"• Svorka položená na vodič sa s ním automaticky spojí.\n\n"
        L"REŽIMY\n"
        L"• Basic – meranie elektrických obvodov (zdroje, R, C, L, spínače, diódy, meracie prístroje).\n"
        L"• Extended – všetko, vrátane tranzistorov, OZ, časovača 555 a číslicovej logiky.\n"
        L"• Režim prepnete nad zoznamom súčiastok alebo v Nastaveniach (Ctrl+,).\n\n"
        L"ÚPRAVY\n"
        L"• Klik = výber, Ctrl+klik = pridať do výberu, ťahanie v prázdnej ploche = výber obdĺžnikom.\n"
        L"• Ťahanie vybraných prvkov ich presúva (pripojené vodiče sa naťahujú).\n"
        L"• Štvorčeky na koncoch vybranej súčiastky menia jej dĺžku a smer.\n"
        L"• Hodnoty zadávajte s predponami: 4.7k, 4k7, 100n, 2,2M, 10u, 1m.\n\n"
        L"SIMULÁCIA\n"
        L"• Spínače, tlačidlá a logické vstupy prepnete kliknutím, potenciometer kolieskom myši.\n"
        L"• Prejdením myšou nad súčiastkou zobrazíte napätie, prúd a výkon.\n"
        L"• Pravé tlačidlo na súčiastke → pridanie priebehu do osciloskopu.\n"
        L"• Farba vodičov: zelená = kladné napätie, červená = záporné, sivá = 0 V. Žlté bodky = tok prúdu.\n\n"
        L"KLÁVESY\n"
        L"R / Shift+R otočiť doprava / doľava · F zrkadliť / prehodiť polaritu · Del zmazať · Šípky posun\n"
        L"Ctrl+Z / Ctrl+Y späť / znova · Ctrl+C / X / V / D kopírovať / vystrihnúť / vložiť / duplikovať\n"
        L"Medzerník spustiť / pozastaviť · . jeden krok · Ctrl+R reset\n"
        L"Home prispôsobiť · koliesko zoom · pravé / stredné tlačidlo ťahaním posun plochy\n"
        L"Ctrl+N / O / S nový / otvoriť / uložiť · Ctrl+E export PNG · Ctrl+T priebehy · Ctrl+, nastavenia · Esc zrušiť",
        L"EleCircuit – ovládanie", MB_OK | MB_ICONINFORMATION);
}

static void command(int id) {
    if (id >= CM_WCOL && id < CM_WCOL + kWireColors) {          // farba vybranych vodicov (napr. vyznacenie slucky)
        pushUndo();
        for (auto& el : sim.elems) if (el->sel && el->type == ET::Wire && !el->params.empty()) el->params[0].v = id - CM_WCOL;
        setModified(); markDirty();
        return;
    }
    Element* e = singleSel();
    switch (id) {
    case IDM_NEW: newCircuit(); break;
    case IDM_OPEN: openFile(); break;
    case IDM_SAVE: saveFile(false); break;
    case IDM_SAVEAS: saveFile(true); break;
    case IDM_EXPORT: exportPng(); break;
    case IDM_EXIT: PostMessageW(g_hwnd, WM_CLOSE, 0, 0); break;
    case IDM_UNDO: doUndo(); break;
    case IDM_REDO: doRedo(); break;
    case IDM_CUT: doCopy(); deleteSelected(); break;
    case IDM_COPY: doCopy(); break;
    case IDM_PASTE: doPaste(true); break;
    case IDM_DUP: { std::string keep = clipData; doCopy(); doPaste(false); clipData = keep; break; }
    case IDM_DEL: deleteSelected(); break;
    case IDM_SELALL: selectAll(); break;
    case IDM_ROT: rotateSelected(); break;
    case IDM_ROTL: rotateSelected(true); break;
    case IDM_FLIP: flipSelected(); break;
    case IDM_FIT: fitView(); break;
    case IDM_ZOOMIN: zoomAt((rcCanvas.l + rcCanvas.r) / 2, (rcCanvas.t + rcCanvas.b) / 2, 1.25f); break;
    case IDM_ZOOMOUT: zoomAt((rcCanvas.l + rcCanvas.r) / 2, (rcCanvas.t + rcCanvas.b) / 2, 0.8f); break;
    case IDM_SCOPE: showScope = !showScope; layout(); buildProps(true); break;
    case IDM_VALUES: optValues = !optValues; savePrefs(); settingsSync(); break;
    case IDM_DOTS: optDots = !optDots; savePrefs(); settingsSync(); break;
    case IDM_METERS: optMeters = !optMeters; savePrefs(); settingsSync(); break;
    case IDM_MEAS_IDEAL: setRealMeas(false); break;
    case IDM_TRAN: setView(!viewTran); break;
    case IDM_VIEW_SCH: setView(false); break;
    case IDM_TRAN_RUN: tranCompute(); break;
    case IDM_TRAN_FIT: tranFit(); break;
    case IDM_TRAN_CSV: saveTranCsv(); break;
    case IDM_MEAS_REAL: setRealMeas(true); break;
    case IDM_VOLT: setWireMode(optWireMode == 0 ? 2 : 0); break;
    case IDM_WIRE_VOLT: case IDM_WIRE_NODES: case IDM_WIRE_PLAIN: setWireMode(id - IDM_WIRE_VOLT); break;
    case IDM_SYM: g_symIEC = !g_symIEC; savePrefs(); settingsSync(); break;
    case IDM_THEME: setThemePref(T.dark ? 2 : 1); break;
    case IDM_THEME_SYS: case IDM_THEME_DARK: case IDM_THEME_LIGHT: setThemePref(id - IDM_THEME_SYS); break;
    case IDM_MODE_BASIC: case IDM_MODE_EXT: setMode(id - IDM_MODE_BASIC); break;
    case IDM_LANG_SK: case IDM_LANG_EN: setLanguage(id - IDM_LANG_SK); break;
    case IDM_SETTINGS: openSettings(); break;
    case IDM_RUN: if (viewTran) { tranCompute(); break; } running = !running; if (running) sim.error.clear(); lastFrame.QuadPart = 0; QueryPerformanceCounter(&lastFrame); break;
    case IDM_STEP: running = false; sim.error.clear(); scopeBind(); for (int i = 0; i < std::max(1, stepsPerFrame() / 4); i++) { if (!sim.step()) break; scopeSample(); } break;
    case IDM_RESET: sim.reset(); scopeClear(); setStatus(L2(L"Simulácia bola resetovaná (t = 0).", L"Simulation reset (t = 0).")); break;
    case IDM_FASTER: speedS = std::min(1.0f, speedS + 0.05f); break;
    case IDM_SLOWER: speedS = std::max(0.0f, speedS - 0.05f); break;
    case IDM_HELP: showHelp(); break;
    case IDM_ABOUT:
        MessageBoxW(g_hwnd, L2(L"EleCircuit 1.2\n\nSimulátor elektrických a elektronických obvodov pre výučbu.\n\nAutor a vývojár: Martin Marián Králik\n© 2026 Martin Marián Králik. Všetky práva vyhradené.\n\n"
            L"• Modifikovaná uzlová analýza (MNA)\n• Newton-Raphson pre nelineárne prvky (diódy, tranzistory, OZ)\n"
            L"• Lichobežníková integrácia pre kondenzátory, cievky a transformátory\n• Číslicová logika, časovač 555, osciloskop\n"
            L"• Režimy Basic / Extended, slovenčina a angličtina, téma podľa Windows\n\n"
            L"Formát súborov: .ecir (textový, UTF-8)\n\n"
            L"Web a stiahnutie: elecircuit.pages.dev\n"
            L"Chyby a návrhy: github.com/kralikmartinmarian/EleCircuit/issues",
            L"EleCircuit 1.2\n\nElectric and electronic circuit simulator for teaching.\n\nAuthor and developer: Martin Marián Králik\n© 2026 Martin Marián Králik. All rights reserved.\n\n"
            L"• Modified nodal analysis (MNA)\n• Newton-Raphson for non-linear parts (diodes, transistors, op-amps)\n"
            L"• Trapezoidal integration for capacitors, inductors and transformers\n• Digital logic, 555 timer, oscilloscope\n"
            L"• Basic / Extended modes, Slovak and English, theme follows Windows\n\n"
            L"File format: .ecir (text, UTF-8)\n\n"
            L"Website and download: elecircuit.pages.dev\n"
            L"Bugs and suggestions: github.com/kralikmartinmarian/EleCircuit/issues"), L2(L"O programe", L"About"), MB_OK | MB_ICONINFORMATION);
        break;
    case CM_PROPS: if (!openPropDlg(e) && !pctl.empty()) { SetFocus(pctl[0].h); SendMessageW(pctl[0].h, EM_SETSEL, 0, -1); } break;
    case CM_TOGGLE: if (e && e->interactive()) { e->press(sim); if (e->type == ET::PushButton) e->release(sim); refreshPropTexts(true); } break;
    case CM_SCOPE_V: if (e) scopeAdd(e->uid, 0); break;
    case CM_SCOPE_I: if (e) scopeAdd(e->uid, 1); break;
    case CM_SCOPE_P: if (e) scopeAdd(e->uid, 2); break;
    }
    markDirty();
}

static void popupMenu(HMENU m, float x, float y) {
    POINT p = { (LONG)x, (LONG)y };
    ClientToScreen(g_hwnd, &p);
    int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON, p.x, p.y, 0, g_hwnd, nullptr);
    DestroyMenu(m);
    if (id) command(id);
}

static void contextMenu(float x, float y) {
    Element* e = hitTest(s2w(x, y));
    HMENU m = CreatePopupMenu();
    if (e) {
        if (!e->sel) { clearSel(); e->sel = true; buildProps(true); }
        Element* s = singleSel();
        if (s) {
            if (s->interactive()) { AppendMenuW(m, MF_STRING, CM_TOGGLE, L2(L"Prepnúť / stlačiť", L"Toggle / press")); AppendMenuW(m, MF_SEPARATOR, 0, nullptr); }
            if (s->type != ET::Label && s->type != ET::Ground) {
                AppendMenuW(m, MF_STRING, CM_SCOPE_V, L2(L"Osciloskop: napätie", L"Oscilloscope: voltage"));
                AppendMenuW(m, MF_STRING, CM_SCOPE_I, L2(L"Osciloskop: prúd", L"Oscilloscope: current"));
                AppendMenuW(m, MF_STRING, CM_SCOPE_P, L2(L"Osciloskop: výkon", L"Oscilloscope: power"));
                AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
            }
            AppendMenuW(m, MF_STRING, CM_PROPS, L2(L"Upraviť vlastnosti", L"Edit properties"));
        }
        bool anyWire = false;
        for (auto& el : sim.elems) if (el->sel && el->type == ET::Wire) anyWire = true;
        if (anyWire) {
            HMENU wm = CreatePopupMenu();
            auto proto = createElement(ET::Wire);
            for (int i = 0; i < kWireColors; i++) AppendMenuW(wm, MF_STRING, CM_WCOL + i, tr(proto->params[0].choices[i]).c_str());
            AppendMenuW(m, MF_POPUP, (UINT_PTR)wm, L2(L"Farba vodiča", L"Wire colour"));
            AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
        }
        AppendMenuW(m, MF_STRING, IDM_ROT, L2(L"↻  Otočiť doprava\tR", L"↻  Rotate right\tR"));
        AppendMenuW(m, MF_STRING, IDM_ROTL, L2(L"↺  Otočiť doľava\tShift+R", L"↺  Rotate left\tShift+R"));
        AppendMenuW(m, MF_STRING, IDM_FLIP, L2(L"Zrkadliť / obrátiť polaritu\tF", L"Mirror / reverse polarity\tF"));
        AppendMenuW(m, MF_STRING, IDM_DUP, L2(L"Duplikovať\tCtrl+D", L"Duplicate\tCtrl+D"));
        AppendMenuW(m, MF_STRING, IDM_COPY, L2(L"Kopírovať\tCtrl+C", L"Copy\tCtrl+C"));
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(m, MF_STRING, IDM_DEL, L2(L"Zmazať\tDel", L"Delete\tDel"));
    } else {
        AppendMenuW(m, MF_STRING | (clipData.empty() ? MF_GRAYED : 0), IDM_PASTE, L2(L"Vložiť\tCtrl+V", L"Paste\tCtrl+V"));
        AppendMenuW(m, MF_STRING, IDM_SELALL, L2(L"Vybrať všetko\tCtrl+A", L"Select all\tCtrl+A"));
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(m, MF_STRING, IDM_FIT, L2(L"Prispôsobiť zobrazenie\tHome", L"Fit view\tHome"));
        AppendMenuW(m, MF_STRING, IDM_RESET, L2(L"Reset simulácie\tCtrl+R", L"Reset simulation\tCtrl+R"));
    }
    markDirty();
    render();
    popupMenu(m, x, y);
}

// ================================================================ mys
static Pt moveStart;
// po presune: sikme vodice nahradi dvoma kolmymi usekmi (L)
static void squareAttachedWires() {
    Pt d = lastSnap - moveStart;
    std::map<Element*, int> ends;
    for (auto& [w, k] : attached) ends[w] |= (1 << k);
    for (auto& [w, mask] : ends) {
        if (mask == 3 || w->p1.x == w->p2.x || w->p1.y == w->p2.y) continue;
        Pt& M = (mask & 1) ? w->p1 : w->p2;      // posunuty koniec
        Pt F = (mask & 1) ? w->p2 : w->p1;       // pevny koniec
        Pt M0 = M - d;
        Pt corner = (M0.y == F.y) ? Pt{ M.x, F.y } : Pt{ F.x, M.y };
        Pt Mv = M;
        M = corner;                              // povodny vodic konci v rohu
        auto nw = createElement(ET::Wire);
        nw->p1 = corner; nw->p2 = Mv; nw->uid = sim.nextUid++;
        sim.elems.push_back(std::move(nw));
    }
}

static void startMove(Pt at) {
    drag = Drag::Move;
    lastSnap = at;
    moveStart = at;
    moved = false;
    attached.clear();
    std::set<std::pair<int, int>> pts;
    for (auto& e : sim.elems) if (e->sel) for (int k = 0; k < e->numTerm(); k++) { Pt p = e->term(k); pts.insert({ p.x, p.y }); }
    for (auto& e : sim.elems) {
        if (e->sel || e->type != ET::Wire) continue;
        if (pts.count({ e->p1.x, e->p1.y })) attached.push_back({ e.get(), 0 });
        if (pts.count({ e->p2.x, e->p2.y })) attached.push_back({ e.get(), 1 });
    }
}

static void onLDown(float x, float y, bool dbl) {
    SetFocus(g_hwnd);
    PtF mp = { x, y };
    btnDownPt = { (LONG)x, (LONG)y };
    // panel nastrojov
    if (rcTool.contains(mp)) {
        for (auto& b : tbtns) {
            if (!b.r.contains(mp)) continue;
            if (b.kind == 1 && b.id == IDM_SETTINGS) { command(IDM_SETTINGS); return; }
            if (b.kind == 4) { setView(b.id == IDM_TRAN); return; }   // zalozka Nastavenia otvori priamo okno
            if (b.kind == 1) { popupMenu(buildMenu(b.id), b.r.l, b.r.b + 2 * S); return; }
            if (b.kind == 0) { command(b.id); return; }
            if (b.kind == 3) {
                drag = Drag::Slider; SetCapture(g_hwnd);
                speedS = std::clamp((x - rcSpeed.l) / rcSpeed.w(), 0.0f, 1.0f);
                markDirty();
                return;
            }
        }
        return;
    }
    if (viewTran) { tranLDown(mp, dbl); return; }
    // paleta
    if (rcPal.contains(mp)) {
        if (rcModeBasic.contains(mp)) { if (!basicMode()) setMode(0); return; }
        if (rcModeExt.contains(mp)) { if (basicMode()) setMode(1); return; }
        if (y < palTop() - 4 * S) return;
        for (auto& r : palRows) {
            if (!r.r.contains(mp)) continue;
            if (r.header) { if (palCollapsed.count(r.cat)) palCollapsed.erase(r.cat); else palCollapsed.insert(r.cat); }
            else {
                tool = (tool == r.type) ? ET::COUNT : r.type;
                ghostRot = 0; ghostFlip = false; ghost.reset();
            }
            markDirty();
            return;
        }
        return;
    }
    // vlastnosti - tlacidla osciloskopu
    if (rcProps.contains(mp)) {
        Element* e = singleSel();
        for (auto& [r, q] : propBtns) {
            if (!r.contains(mp)) continue;
            if (q == 10) { command(IDM_SETTINGS); return; }
            if (q == 11) { if (e) openPropDlg(e); return; }
            if (e) { scopeAdd(e->uid, q); setStatus(L2(L"Pridané do osciloskopu.", L"Added to the oscilloscope.")); }
        }
        return;
    }
    // osciloskop
    if (showScope && rcScope.contains(mp)) {
        if (scMinus.contains(mp)) { tdivIdx = std::max(0, tdivIdx - 1); scopeClear(); }
        else if (scPlus.contains(mp)) { tdivIdx = std::min(kNTdiv - 1, tdivIdx + 1); scopeClear(); }
        else if (scClear.contains(mp)) { traces.clear(); }
        else if (scClose.contains(mp)) { showScope = false; layout(); buildProps(true); }
        else {
            for (size_t i = 0; i < traces.size(); i++)
                if (traces[i].legend.contains(mp) && mp.x > traces[i].legend.r - 22 * S) { traces.erase(traces.begin() + i); break; }
        }
        markDirty();
        return;
    }
    if (!rcCanvas.contains(mp)) return;
    // okienko s udajmi meracich pristrojov
    if (meterPanelVisible() && rcMeters.contains(mp)) {
        if (rcMetersHdr.contains(mp)) metersCollapsed = !metersCollapsed;
        else for (auto& [r, uid] : meterRows) {
            if (!r.contains(mp)) continue;
            if (Element* m = sim.findUid(uid)) {
                clearSel(); m->sel = true; buildProps(true);
                if (dbl) openPropDlg(m);
            }
        }
        markDirty();
        return;
    }
    SetCapture(g_hwnd);
    PtF w = s2w(x, y);
    Pt sp = snapP(w);
    mouseSnap = sp;
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0;
    if (tool != ET::COUNT) {
        if (elemInfo(tool).twoPt) { drag = Drag::Place; placeP1 = placeP2 = sp; }
        else {
            pushUndo();
            auto e = createElement(tool);
            e->p1 = sp; e->rot = ghostRot; e->flip = ghostFlip;
            addElement(std::move(e));
            normalizeWires();
            tool = ET::COUNT; ghost.reset();   // suciastka sa vklada po jednej
            buildProps(true);
        }
        markDirty();
        return;
    }
    // uchopovacie body
    for (auto& e : sim.elems) {
        if (!e->sel || !e->twoPt()) continue;
        for (int k = 0; k < 2; k++) {
            PtF s = w2s(PtF(k == 0 ? e->p1 : e->p2));
            if (std::fabs(s.x - x) <= 7 * S && std::fabs(s.y - y) <= 7 * S) {
                drag = Drag::EndPt; dragElem = e.get(); dragEnd = k; moved = false;
                return;
            }
        }
    }
    Pt pin;
    if (!dbl && !ctrl && !shift && pinAt(w, pin)) {
        tool = ET::Wire; wireFromPin = true;
        drag = Drag::Place; placeP1 = placeP2 = pin;
        markDirty();
        return;
    }
    Element* e = hitTest(w);
    if (e) {
        if (dbl) {
            // dvojklik = tabulka vlastnosti suciastky
            ReleaseCapture();
            drag = Drag::None;
            if (!openPropDlg(e)) {
                clearSel(); e->sel = true; buildProps(true);
                if (!pctl.empty()) { SetFocus(pctl[0].h); SendMessageW(pctl[0].h, EM_SETSEL, 0, -1); }
            }
            return;
        }
        if (ctrl || shift) e->sel = !e->sel;
        else if (!e->sel) { clearSel(); e->sel = true; }
        buildProps(false);
        pressedElem = e->interactive() ? e : nullptr;
        if (pressedElem && pressedElem->type == ET::PushButton) pressedElem->press(sim);
        if (e->sel) startMove(sp);
        else drag = Drag::None;
    } else {
        if (!ctrl && !shift) { clearSel(); buildProps(false); }
        drag = Drag::Rubber;
        rubberA = rubberB = w;
    }
    markDirty();
}

static void onMove(float x, float y) {
    PtF mp = { x, y };
    float dx = x - prevMouse.x, dy = y - prevMouse.y;
    prevMouse = { (LONG)x, (LONG)y };
    mouse = { (LONG)x, (LONG)y };
    bool wasIn = mouseIn;
    mouseIn = rcCanvas.contains(mp);
    PtF w = s2w(x, y);
    Pt sp = snapP(w);
    bool snapChanged = sp != mouseSnap;
    mouseSnap = sp;
    // hover v paneli
    int th = -1;
    for (int i = 0; i < (int)tbtns.size(); i++) if (tbtns[i].r.contains(mp) && tbtns[i].kind != 2) th = i;
    if (th != tbHover) { tbHover = th; tbHoverTime = GetTickCount(); SetTimer(g_hwnd, 1, 550, nullptr); markDirty(); }
    if (viewTran) {
        if (tranDragCursor) tranCurT = tranTimeAtX(x);
        else if (drag == Drag::Pan) tranPan(dx, dy);
        markDirty();
        return;
    }
    if (rcPal.contains(mp)) {
        for (auto& r : palRows) if (!r.header && r.r.contains(mp)) {
            int id = -1000 - (int)r.type;
            if (hoverUid != id) { hoverUid = id; hoverTime = GetTickCount(); SetTimer(g_hwnd, 1, 650, nullptr); }
        }
        markDirty();
    }
    if (rcProps.contains(mp) || (showScope && rcScope.contains(mp))) markDirty();
    if (wasIn != mouseIn) markDirty();
    switch (drag) {
    case Drag::Pan:
        vOffX += dx; vOffY += dy; markDirty();
        break;
    case Drag::Slider:
        speedS = std::clamp((x - rcSpeed.l) / rcSpeed.w(), 0.0f, 1.0f); markDirty();
        break;
    case Drag::Place:
        if (sp != placeP2) { placeP2 = sp; markDirty(); }
        break;
    case Drag::Move:
        if (sp != lastSnap) {
            Pt d = sp - lastSnap;
            if (!moved) {
                pushUndo(); moved = true;
                if (pressedElem && pressedElem->type == ET::PushButton) pressedElem->release(sim);
                pressedElem = nullptr;
            }
            for (auto& e : sim.elems) if (e->sel) { e->p1 = e->p1 + d; e->p2 = e->p2 + d; }
            for (auto& [wr, k] : attached) { if (k == 0) wr->p1 = wr->p1 + d; else wr->p2 = wr->p2 + d; }
            lastSnap = sp;
            sim.needRebuild = true;
            markDirty();
        }
        break;
    case Drag::EndPt:
        if (dragElem) {
            Pt& p = dragEnd == 0 ? dragElem->p1 : dragElem->p2;
            if (p != sp) {
                if (!moved) { pushUndo(); moved = true; }
                p = sp;
                sim.needRebuild = true;
                markDirty();
            }
        }
        break;
    case Drag::Rubber:
        rubberB = w; markDirty();
        break;
    default:
        if (mouseIn && (tool != ET::COUNT || snapChanged)) markDirty();
        if (mouseIn) markDirty();
        break;
    }
}

static void onLUp(float x, float y) {
    (void)x; (void)y;
    ReleaseCapture();
    if (tranDragCursor) { tranDragCursor = false; markDirty(); return; }
    switch (drag) {
    case Drag::Place: {
        Pt a = placeP1, b = placeP2;
        if (tool == ET::Wire) {
            if (a != b) {
                pushUndo();
                auto mk = [&](Pt p, Pt q) { auto e = createElement(ET::Wire); e->p1 = p; e->p2 = q; addElement(std::move(e), false); };
                if (a.x != b.x && a.y != b.y) { Pt m = { b.x, a.y }; mk(a, m); mk(m, b); }
                else mk(a, b);
                normalizeWires();
            } else if (wireFromPin) {
                // len klik na svorku = vyber prvku
                Element* h = hitTest(PtF(a));
                clearSel();
                if (h) h->sel = true;
                buildProps(true);
            }
            if (wireFromPin) { tool = ET::COUNT; wireFromPin = false; }
        } else if (tool != ET::COUNT) {
            const ElemInfo& in = elemInfo(tool);
            if (a == b) { Pt d = { in.dx, in.dy }; for (int i = 0; i < ghostRot; i++) d = { -d.y, d.x }; b = a + d; }
            pushUndo();
            auto e = createElement(tool);
            e->p1 = a; e->p2 = b;
            addElement(std::move(e));
            normalizeWires();
            tool = ET::COUNT; ghost.reset();   // suciastka sa vklada po jednej
            buildProps(true);
        }
        break;
    }
    case Drag::Move:
        if (!moved && pressedElem) {
            if (pressedElem->type == ET::PushButton) pressedElem->release(sim);
            else pressedElem->press(sim);
            refreshPropTexts(true);
        }
        if (moved) { squareAttachedWires(); normalizeWires(); }
        break;
    case Drag::EndPt:
        if (moved) normalizeWires();
        break;
    case Drag::Rubber: {
        RectF r = { std::min(rubberA.x, rubberB.x), std::min(rubberA.y, rubberB.y), std::max(rubberA.x, rubberB.x), std::max(rubberA.y, rubberB.y) };
        if (r.w() > 0.2f || r.h() > 0.2f) {
            for (auto& e : sim.elems) {
                RectF b = e->bounds();
                bool in = r.contains({ (b.l + b.r) / 2, (b.t + b.b) / 2 });
                for (int k = 0; k < e->numTerm() && !in; k++) in = r.contains(PtF(e->term(k)));
                if (in) e->sel = true;
            }
            buildProps(false);
        }
        break;
    }
    default: break;
    }
    pressedElem = nullptr;
    dragElem = nullptr;
    attached.clear();
    drag = Drag::None;
    buildProps(false);
    markDirty();
}

// ================================================================ klavesnica
static void onKey(WPARAM k) {
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0;
    if (viewTran) {                       // zalozka Priebehy: obvod sa tu neupravuje
        if (k == VK_F5 || (k == VK_SPACE && !ctrl)) tranCompute();
        else if (k == VK_HOME) tranFit();
        else if (k == VK_ESCAPE || (ctrl && k == 'T')) setView(false);
        else if (ctrl && k == 'S') command(IDM_SAVE);
        else if (ctrl && k == 'O') command(IDM_OPEN);
        else if (ctrl && k == VK_OEM_COMMA) command(IDM_SETTINGS);
        return;
    }
    if (ctrl) {
        switch (k) {
        case 'Z': command(shift ? IDM_REDO : IDM_UNDO); break;
        case 'Y': command(IDM_REDO); break;
        case 'C': command(IDM_COPY); break;
        case 'X': command(IDM_CUT); break;
        case 'V': command(IDM_PASTE); break;
        case 'D': command(IDM_DUP); break;
        case 'A': command(IDM_SELALL); break;
        case 'S': command(shift ? IDM_SAVEAS : IDM_SAVE); break;
        case 'O': command(IDM_OPEN); break;
        case 'N': command(IDM_NEW); break;
        case 'E': command(IDM_EXPORT); break;
        case 'T': command(IDM_TRAN); break;
        case 'R': command(IDM_RESET); break;
        case VK_OEM_COMMA: command(IDM_SETTINGS); break;
        }
        return;
    }
    switch (k) {
    case 'R': command(GetKeyState(VK_SHIFT) < 0 ? IDM_ROTL : IDM_ROT); break;
    case 'F': command(IDM_FLIP); break;
    case 'W': tool = ET::Wire; ghost.reset(); markDirty(); break;
    case 'G': tool = ET::Ground; ghost.reset(); ghostRot = 0; markDirty(); break;
    case VK_SPACE: command(IDM_RUN); break;
    case VK_DELETE: case VK_BACK: command(IDM_DEL); break;
    case VK_ESCAPE:
        if (drag != Drag::None) { ReleaseCapture(); drag = Drag::None; if (wireFromPin) { tool = ET::COUNT; wireFromPin = false; } }
        else if (tool != ET::COUNT) tool = ET::COUNT;
        else { clearSel(); buildProps(false); }
        markDirty();
        break;
    case VK_HOME: command(IDM_FIT); break;
    case VK_OEM_PLUS: case VK_ADD: command(IDM_ZOOMIN); break;
    case VK_OEM_MINUS: case VK_SUBTRACT: command(IDM_ZOOMOUT); break;
    case VK_OEM_PERIOD: command(IDM_STEP); break;
    case VK_F1: command(IDM_HELP); break;
    case VK_F5: command(IDM_RUN); break;
    case VK_LEFT: moveSelected(-1, 0); break;
    case VK_RIGHT: moveSelected(1, 0); break;
    case VK_UP: moveSelected(0, -1); break;
    case VK_DOWN: moveSelected(0, 1); break;
    }
}

// ================================================================ okno
static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (!g_ready && m != WM_PAINT && m != WM_ERASEBKGND) return DefWindowProcW(h, m, wp, lp);
    switch (m) {
    case WM_SIZE:
        if (g_rt) { RECT rc; GetClientRect(h, &rc); g_rt->Resize(D2D1::SizeU(std::max(1L, rc.right), std::max(1L, rc.bottom))); }
        layout();
        buildProps(true);
        markDirty();
        if (g_rt) render();
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps; BeginPaint(h, &ps); EndPaint(h, &ps);
        render();
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_DPICHANGED: {
        S = HIWORD(wp) / 96.0f;
        RECT* r = (RECT*)lp;
        makeFont();
        SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        layout();
        buildProps(true);
        return 0;
    }
    case WM_GETMINMAXINFO: { MINMAXINFO* mi = (MINMAXINFO*)lp; mi->ptMinTrackSize = { (LONG)(1000 * S), (LONG)(640 * S) }; return 0; }
    case WM_LBUTTONDOWN: onLDown((float)(short)LOWORD(lp), (float)(short)HIWORD(lp), false); return 0;
    case WM_LBUTTONDBLCLK: onLDown((float)(short)LOWORD(lp), (float)(short)HIWORD(lp), true); return 0;
    case WM_LBUTTONUP: if (drag != Drag::None || GetCapture() == h) onLUp((float)(short)LOWORD(lp), (float)(short)HIWORD(lp)); return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme{ sizeof tme, TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
        float x = (float)(short)LOWORD(lp), y = (float)(short)HIWORD(lp);
        if ((rDown || mDown) && drag == Drag::None && (std::abs(x - btnDownPt.x) > 4 * S || std::abs(y - btnDownPt.y) > 4 * S)) drag = Drag::Pan;
        onMove(x, y);
        return 0;
    }
    case WM_MOUSELEAVE: mouseIn = false; tbHover = -1; hoverUid = -1; mouse = { -1000, -1000 }; markDirty(); return 0;
    case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
        SetFocus(h);
        btnDownPt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        prevMouse = btnDownPt;
        if (m == WM_RBUTTONDOWN) rDown = true; else mDown = true;
        if (rcCanvas.contains({ (float)btnDownPt.x, (float)btnDownPt.y }) || (viewTran && rcTranPlot.contains({ (float)btnDownPt.x, (float)btnDownPt.y }))) SetCapture(h);
        return 0;
    case WM_RBUTTONUP: case WM_MBUTTONUP: {
        bool wasPan = drag == Drag::Pan;
        if (m == WM_RBUTTONUP) rDown = false; else mDown = false;
        ReleaseCapture();
        if (wasPan) drag = Drag::None;
        else if (m == WM_RBUTTONUP) {
            float x = (float)(short)LOWORD(lp), y = (float)(short)HIWORD(lp);
            if (rcCanvas.contains({ x, y })) {
                if (tool != ET::COUNT) { tool = ET::COUNT; markDirty(); }
                else contextMenu(x, y);
            } else if (viewTran && rcTranTop.b < y) {
                HMENU pm = CreatePopupMenu();
                AppendMenuW(pm, MF_STRING, IDM_TRAN_RUN, L2(L"▶  Vypočítať znova\tF5", L"▶  Recalculate\tF5"));
                AppendMenuW(pm, MF_STRING, IDM_TRAN_FIT, L2(L"Celý rozsah\tHome", L"Full range\tHome"));
                AppendMenuW(pm, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(pm, MF_STRING | (tran.active ? 0 : MF_GRAYED), IDM_TRAN_CSV, L2(L"Uložiť priebehy do CSV…", L"Save waveforms to CSV…"));
                AppendMenuW(pm, MF_STRING, IDM_SETTINGS, L2(L"Čas a krok výpočtu… (Nastavenia)", L"Time and step… (Settings)"));
                AppendMenuW(pm, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(pm, MF_STRING, IDM_VIEW_SCH, L2(L"← Späť na schému\tEsc", L"← Back to schematic\tEsc"));
                popupMenu(pm, x, y);
            }
        }
        markDirty();
        return 0;
    }
    case WM_MOUSEWHEEL: {
        POINT p = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ScreenToClient(h, &p);
        int d = GET_WHEEL_DELTA_WPARAM(wp);
        PtF mp = { (float)p.x, (float)p.y };
        if (viewTran) { tranWheel(mp, d, GetKeyState(VK_CONTROL) < 0); return 0; }
        if (rcPal.contains(mp)) {
            float maxS = std::max(0.0f, palContentH - (rcPal.b - palTop()));
            palScroll = std::clamp(palScroll - d / 120.0f * 60 * S, 0.0f, maxS);
            markDirty();
        } else if (rcCanvas.contains(mp)) {
            Element* e = tool == ET::COUNT ? hitTest(s2w(mp.x, mp.y)) : nullptr;
            if (e && e->wheelAdjust(d > 0 ? 1 : -1)) { sim.markDirty(); setModified(); if (e->sel) refreshPropTexts(true); }
            else zoomAt(mp.x, mp.y, d > 0 ? 1.15f : 1 / 1.15f);
            markDirty();
        } else if (showScope && rcScope.contains(mp)) {
            tdivIdx = std::clamp(tdivIdx + (d > 0 ? -1 : 1), 0, kNTdiv - 1);
            scopeClear();
            markDirty();
        }
        return 0;
    }
    case WM_KEYDOWN: onKey(wp); return 0;
    case WM_COMMAND:
        if (lp && LOWORD(wp) >= TR_EDIT && LOWORD(wp) < TR_EDIT + 4) {
            if (HIWORD(wp) == EN_KILLFOCUS) tranApplyEdit(LOWORD(wp) - TR_EDIT);
            if (HIWORD(wp) == EN_SETFOCUS || HIWORD(wp) == EN_KILLFOCUS) markDirty();
            return 0;
        }
        if (lp) {
            int idx = LOWORD(wp) - 2000, code = HIWORD(wp);
            if (idx >= 0 && idx < (int)pctl.size()) {
                if (code == EN_KILLFOCUS || code == CBN_SELCHANGE) applyCtl(idx);
                if (code == EN_SETFOCUS || code == EN_KILLFOCUS) markDirty();
            }
            return 0;
        }
        command(LOWORD(wp));
        return 0;
    case WM_HSCROLL:
        for (int i = 0; i < (int)pctl.size(); i++) if ((HWND)lp == pctl[i].h) applyCtl(i);
        return 0;
    case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: {
        HDC dc = (HDC)wp;
        SetTextColor(dc, CR(T.text)); SetBkColor(dc, CR(T.editBg));
        return (LRESULT)hbrEdit;
    }
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        SetTextColor(dc, CR(T.text)); SetBkColor(dc, CR(T.panel));
        return (LRESULT)hbrPanel;
    }
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && (HWND)wp == h) {
            PtF mp = { (float)mouse.x, (float)mouse.y };
            LPCWSTR cur = IDC_ARROW;
            if (drag == Drag::Pan) cur = IDC_SIZEALL;
            else if (drag == Drag::Move && moved) cur = IDC_SIZEALL;
            else if (viewTran) { if (rcTranPlot.contains(mp)) cur = IDC_CROSS; }
            else if (rcCanvas.contains(mp)) {
                Pt pin;
                if (tool != ET::COUNT || (drag == Drag::None && pinAt(s2w(mp.x, mp.y), pin))) cur = IDC_CROSS;
                else {
                    Element* e = hitTest(s2w(mp.x, mp.y));
                    if (e && e->interactive()) cur = IDC_HAND;
                    else if (e) cur = IDC_SIZEALL;
                }
            } else if (rcTool.contains(mp) && tbHover >= 0) cur = IDC_HAND;
            else if (rcPal.contains(mp)) cur = IDC_HAND;
            SetCursor(LoadCursorW(nullptr, cur));
            return TRUE;
        }
        break;
    case WM_TIMER:
        KillTimer(h, wp);
        markDirty();
        return 0;
    case WM_DROPFILES: {
        wchar_t buf[MAX_PATH];
        if (DragQueryFileW((HDROP)wp, 0, buf, MAX_PATH) && confirmDiscard()) openPath(buf);
        DragFinish((HDROP)wp);
        return 0;
    }
    case WM_SETTINGCHANGE:
        // pouzivatel zmenil vo Windows svetly / tmavy rezim alebo farbu zvyraznenia
        if (lp && wcscmp((const wchar_t*)lp, L"ImmersiveColorSet") == 0 && (prefTheme == 0 || prefAccent == 0)) applyTheme();
        break;
    case WM_DWMCOLORIZATIONCOLORCHANGED:
        if (prefAccent == 0) applyTheme();
        break;
    case WM_CLOSE:
        if (g_setWnd) closeSettings();
        if (g_propWnd) closePropDlg();
        if (confirmDiscard()) DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

// ================================================================ uvodna obrazovka (splash) pocas nacitania
static HWND g_splash = nullptr;
static double splashProg = 0;
static std::wstring splashMsg;
static HICON splashIcon = nullptr;
static LARGE_INTEGER splashStart;

static LRESULT CALLBACK SplashProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_ERASEBKGND) return 1;
    if (m != WM_PAINT) return DefWindowProcW(h, m, wp, lp);
    PAINTSTRUCT ps; HDC dc0 = BeginPaint(h, &ps);
    RECT rc; GetClientRect(h, &rc);
    int w = rc.right, hh = rc.bottom;
    HDC dc = CreateCompatibleDC(dc0);
    HBITMAP bm = CreateCompatibleBitmap(dc0, w, hh);
    HGDIOBJ ob = SelectObject(dc, bm);
    float s = GetDpiForWindow(h) / 96.0f;
    auto px = [&](float v) { return (int)std::lround(v * s); };
    bool dark = T.dark;
    COLORREF bg = dark ? RGB(24, 27, 34) : RGB(255, 255, 255), fg = dark ? RGB(235, 238, 245) : RGB(27, 34, 48),
             dim = dark ? RGB(150, 158, 175) : RGB(91, 100, 117), track = dark ? RGB(48, 53, 64) : RGB(226, 230, 238);
    auto fillR = [&](RECT r, COLORREF c) { HBRUSH b = CreateSolidBrush(c); FillRect(dc, &r, b); DeleteObject(b); };
    fillR(rc, bg);
    int is = px(96);
    if (splashIcon) DrawIconEx(dc, (w - is) / 2, px(34), splashIcon, is, is, 0, nullptr, DI_NORMAL);
    auto font = [&](float sz, int wt) { return CreateFontW(-px(sz), 0, 0, 0, wt, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                                            CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI"); };
    HFONT f1 = font(30, FW_BOLD), f2 = font(14, FW_NORMAL), f3 = font(12, FW_NORMAL);
    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ of = SelectObject(dc, f1);
    SetTextColor(dc, fg);
    RECT r1 = { 0, px(140), w, px(180) }; DrawTextW(dc, APPNAME, -1, &r1, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    SelectObject(dc, f2); SetTextColor(dc, dim);
    RECT r2 = { 0, px(180), w, px(202) };
    DrawTextW(dc, L2(L"Simulátor elektrických obvodov", L"Electric circuit simulator"), -1, &r2, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    // ukazovatel priebehu nacitania
    int bx = px(70), bw = w - 2 * bx, by = px(232), bh = px(6);
    fillR({ bx, by, bx + bw, by + bh }, track);
    fillR({ bx, by, bx + (int)(bw * std::clamp(splashProg, 0.0, 1.0)), by + bh }, CR(T.accent));
    RECT r3 = { 0, by + px(12), w, by + px(34) };
    DrawTextW(dc, splashMsg.c_str(), -1, &r3, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    SelectObject(dc, f3);
    RECT r4 = { 0, hh - px(34), w, hh - px(12) };
    DrawTextW(dc, L"© 2026 Martin Marián Králik", -1, &r4, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    BitBlt(dc0, 0, 0, w, hh, dc, 0, 0, SRCCOPY);
    SelectObject(dc, of); DeleteObject(f1); DeleteObject(f2); DeleteObject(f3);
    SelectObject(dc, ob); DeleteObject(bm); DeleteDC(dc);
    EndPaint(h, &ps);
    return 0;
}

static void splashShow(HINSTANCE hi) {
    WNDCLASSEXW wc{ sizeof wc };
    wc.style = CS_DROPSHADOW;
    wc.lpfnWndProc = SplashProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(nullptr, IDC_APPSTARTING);
    wc.lpszClassName = L"EleCircuitSplash";
    RegisterClassExW(&wc);
    float s = GetDpiForSystem() / 96.0f;
    int w = (int)std::lround(440 * s), h = (int)std::lround(330 * s);
    splashIcon = (HICON)LoadImageW(hi, MAKEINTRESOURCEW(1), IMAGE_ICON, (int)std::lround(96 * s), (int)std::lround(96 * s), 0);
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    g_splash = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, APPNAME, WS_POPUP,
        wa.left + ((wa.right - wa.left) - w) / 2, wa.top + ((wa.bottom - wa.top) - h) / 2, w, h, nullptr, nullptr, hi, nullptr);
    if (!g_splash) return;
    DWORD corner = 2;   // DWMWA_WINDOW_CORNER_PREFERENCE = zaoblene rohy (Windows 11)
    DwmSetWindowAttribute(g_splash, 33, &corner, sizeof corner);
    QueryPerformanceCounter(&splashStart);
    ShowWindow(g_splash, SW_SHOW);
    UpdateWindow(g_splash);
}

static void splashSet(double p, const wchar_t* msg) {
    if (!g_splash) return;
    splashProg = p; splashMsg = msg;
    InvalidateRect(g_splash, nullptr, FALSE);
    UpdateWindow(g_splash);
    MSG m;
    while (PeekMessageW(&m, g_splash, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
}

// dokonci ukazovatel (spolu aspon ~1.2 s, aby obrazovka len nebliknutla) a zavrie ju
static void splashFinish() {
    if (!g_splash) return;
    const double minT = 1.2;
    double p0 = splashProg;
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    double t0 = double(now.QuadPart - splashStart.QuadPart) / qpf.QuadPart;
    double rest = std::max(0.25, minT - t0);
    for (;;) {
        QueryPerformanceCounter(&now);
        double t = double(now.QuadPart - splashStart.QuadPart) / qpf.QuadPart - t0;
        double k = std::min(1.0, t / rest);
        splashSet(p0 + (1.0 - p0) * (1 - (1 - k) * (1 - k)), L2(L"Hotovo", L"Ready"));
        if (k >= 1.0) break;
        Sleep(15);
    }
    Sleep(120);
}

static void splashClose() {
    if (g_splash) { DestroyWindow(g_splash); g_splash = nullptr; }
    if (splashIcon) { DestroyIcon(splashIcon); splashIcon = nullptr; }
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int show) {
    g_inst = hi;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc{ sizeof icc, ICC_STANDARD_CLASSES | ICC_BAR_CLASSES };
    InitCommonControlsEx(&icc);
    QueryPerformanceFrequency(&qpf);
    QueryPerformanceCounter(&lastFrame);
    testMode = wcsstr(GetCommandLineW(), L"--test") != nullptr;
    loadPrefs();
    if (testMode) { g_lang = 0; prefMode = 1; prefTheme = 1; prefAccent = 1; g_symIEC = 1; optValues = optDots = optVolt = optMeters = true; optWireMode = 0; g_realMeas = false; g_baseUnits = false; }
    computeTheme();
    if (!testMode) { splashShow(hi); splashSet(0.08, L2(L"Spúšťam…", L"Starting…")); }

    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g_fac)) ||
        FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&g_dw))) {
        splashClose();
        MessageBoxW(nullptr, L"Direct2D nie je dostupné.", APPNAME, MB_ICONERROR);
        return 1;
    }
    g_g.init(g_fac, g_dw);
    splashSet(0.3, L2(L"Načítavam grafiku…", L"Loading graphics…"));

    WNDCLASSEXW wc{ sizeof wc };
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1));
    if (!wc.hIcon) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hIconSm = (HICON)LoadImageW(hi, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    if (!wc.hIconSm) wc.hIconSm = wc.hIcon;
    wc.lpszClassName = L"EleCircuitWnd";
    RegisterClassExW(&wc);

    S = GetDpiForSystem() / 96.0f;
    int W = (int)(1440 * S), H = (int)(900 * S);
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    W = std::min(W, (int)(wa.right - wa.left)); H = std::min(H, (int)(wa.bottom - wa.top));
    g_hwnd = CreateWindowExW(WS_EX_ACCEPTFILES, wc.lpszClassName, APPNAME, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        wa.left + ((wa.right - wa.left) - W) / 2, wa.top + ((wa.bottom - wa.top) - H) / 2, W, H, nullptr, nullptr, hi, nullptr);
    if (!g_hwnd) { splashClose(); return 1; }
    S = GetDpiForWindow(g_hwnd) / 96.0f;
    splashSet(0.5, L2(L"Pripravujem okno…", L"Preparing the window…"));
    makeFont();
    initSettings();
    applyThemeToWindow();
    layout();
    splashSet(0.7, L2(L"Načítavam súčiastky…", L"Loading components…"));

    // subor z prikazoveho riadka, inak prazdna plocha
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool opened = false;
    std::wstring testDir;
    if (argv && argc > 2 && std::wstring(argv[1]) == L"--test") { testDir = argv[2]; argc = 1; }
    if (argv && argc > 1) { std::string s; if (readFile(argv[1], s) && loadCircuitText(s, argv[1])) opened = true; }
    if (argv) LocalFree(argv);
    if (!opened) loadCircuitText("EleCircuit 1\n", L"");   // po spusteni prazdna plocha
    vScale = 26 * S;
    fitView();
    g_ready = true;
    splashFinish();

    ShowWindow(g_hwnd, show == SW_SHOWMINIMIZED ? SW_SHOWNORMAL : (show ? show : SW_SHOWNORMAL));
    UpdateWindow(g_hwnd);
    splashClose();
    SetForegroundWindow(g_hwnd);
    if (!testDir.empty()) { runTests(testDir); DestroyWindow(g_hwnd); return 0; }

    MSG msg;
    for (;;) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) goto done;
            if (g_setWnd && IsDialogMessageW(g_setWnd, &msg)) continue;   // Tab / Enter / Esc v okne Nastavenia
            if (g_propWnd && IsDialogMessageW(g_propWnd, &msg)) continue;
 // ... a v okne Vlastnosti
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (running || g_dirty) {
            g_dirty = false;
            LARGE_INTEGER a, b;
            QueryPerformanceCounter(&a);
            frame();
            QueryPerformanceCounter(&b);
            double ms = (double)(b.QuadPart - a.QuadPart) * 1000.0 / qpf.QuadPart;
            if (running && ms < 15) Sleep((DWORD)(15 - ms));
        } else {
            WaitMessage();
        }
    }
done:
    destroyProps();
    g_g.release();
    if (g_rt) g_rt->Release();
    g_dw->Release();
    g_fac->Release();
    CoUninitialize();
    return (int)msg.wParam;
}

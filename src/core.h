// EleCircuit - zakladne typy, farby, jednotky, vykreslovacie rozhranie
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <string>
#include <vector>
#include <memory>
#include <cmath>
#include <algorithm>
#include <functional>
#include <cstdint>
#include <initializer_list>

constexpr double PI = 3.14159265358979323846;

struct Pt {
    int x = 0, y = 0;
    bool operator==(const Pt& o) const { return x == o.x && y == o.y; }
    bool operator!=(const Pt& o) const { return !(*this == o); }
    Pt operator+(const Pt& o) const { return { x + o.x, y + o.y }; }
    Pt operator-(const Pt& o) const { return { x - o.x, y - o.y }; }
};

struct PtF {
    float x = 0, y = 0;
    PtF() {}
    PtF(float a, float b) : x(a), y(b) {}
    PtF(double a, double b) : x((float)a), y((float)b) {}
    PtF(int a, int b) : x((float)a), y((float)b) {}
    PtF(const Pt& p) : x((float)p.x), y((float)p.y) {}
    PtF operator+(const PtF& o) const { return { x + o.x, y + o.y }; }
    PtF operator-(const PtF& o) const { return { x - o.x, y - o.y }; }
    PtF operator*(float s) const { return { x * s, y * s }; }
};
inline float distF(PtF a, PtF b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }
inline PtF lerpF(PtF a, PtF b, float t) { return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t }; }
float distToSeg(PtF p, PtF a, PtF b);

struct RectF {
    float l = 0, t = 0, r = 0, b = 0;
    bool contains(PtF p) const { return p.x >= l && p.x <= r && p.y >= t && p.y <= b; }
    RectF inflate(float d) const { return { l - d, t - d, r + d, b + d }; }
    float w() const { return r - l; }
    float h() const { return b - t; }
    void add(PtF p) { l = std::min(l, p.x); t = std::min(t, p.y); r = std::max(r, p.x); b = std::max(b, p.y); }
    bool intersects(const RectF& o) const { return !(o.l > r || o.r < l || o.t > b || o.b < t); }
};

struct Color { float r = 0, g = 0, b = 0, a = 1; };
Color rgb(uint32_t hex, float a = 1.0f);
Color mixC(Color a, Color b, float t);
Color withA(Color c, float a);

struct Theme {
    bool dark = true;
    Color bg, canvas, gridDot, gridLine, panel, panel2, panel3, border, text, textDim, accent, accentText,
        element, selFill, selBorder, dot, vPos, vNeg, vZero, warn, error, scopeBg, scopeGrid, tip, editBg, open;
};
extern Theme T;
extern int g_symIEC;   // 1 = IEC (EN 60617), 0 = ANSI
void setTheme(bool dark);

// ---- jazyk (0 = slovencina, 1 = anglictina)
extern int g_lang;
extern bool g_realMeas;   // true = realne meranie (vnutorny odpor pristrojov a baterie)
extern bool g_baseUnits;  // true = vzdy zakladne jednotky (0.005 A namiesto 5 mA)
inline const wchar_t* L2(const wchar_t* sk, const wchar_t* en) { return g_lang == 1 ? en : sk; }
const wchar_t* tr(const wchar_t* sk);            // preklad ulozenych textov (slovnik SK -> EN)
std::wstring tr(const std::wstring& sk);
std::wstring trAny(const std::wstring& s);       // SK alebo EN text zo slovnika -> aktualny jazyk
Color voltColor(double v, double range);

std::wstring fmtSI(double v, const std::wstring& unit, int digits = 3);
std::wstring fmtEdit(double v);           // na editovanie, napr. 4.7k
bool parseSI(const std::wstring& s, double& out);
std::string toUtf8(const std::wstring& w);
std::wstring fromUtf8(const std::string& s);

enum { AL_L = 0, AL_C = 1, AL_R = 2, AL_T = 0, AL_M = 4, AL_B = 8 };
constexpr float LW = 0.11f;   // hrubka ciary vo svetovych jednotkach (1 = 1 bunka mriezky)

// Vykreslovanie: lokalne suradnice -> svet (mriezka) -> zariadenie (pixely)
class Gfx {
public:
    float vs = 20, vx = 0, vy = 0;        // svet -> pixely
    float m11 = 1, m12 = 0, m21 = 0, m22 = 1, ox = 0, oy = 0; // lokalne -> svet
    float alpha = 1.0f;                    // globalna priehladnost
    virtual ~Gfx() {}
    void identity() { m11 = 1; m12 = 0; m21 = 0; m22 = 1; ox = oy = 0; }
    void setLocal(Pt o, int rot, bool flip);
    void setLine(Pt a, Pt b);
    PtF W(PtF l) const { return { m11 * l.x + m21 * l.y + ox, m12 * l.x + m22 * l.y + oy }; }
    PtF D(PtF w) const { return { w.x * vs + vx, w.y * vs + vy }; }
    PtF LD(PtF l) const { return D(W(l)); }

    void line(PtF a, PtF b, Color c, float w = LW);
    void poly(std::initializer_list<PtF> p, Color c, float w = LW, bool closed = false);
    void polyV(const std::vector<PtF>& p, Color c, float w = LW, bool closed = false);
    void fill(const std::vector<PtF>& p, Color c);
    void fill(std::initializer_list<PtF> p, Color c);
    void circle(PtF c, float r, Color col, float w = LW);
    void fillCircle(PtF c, float r, Color col);
    void arc(PtF c, float r, float a0, float a1, Color col, float w = LW, int seg = 12);
    void rect(PtF a, PtF b, Color c, float w = LW);
    void fillRect(PtF a, PtF b, Color c);
    void text(PtF local, const std::wstring& s, Color c, float size, int align, bool bold = false);
    void textW(PtF world, const std::wstring& s, Color c, float size, int align, bool bold = false);
    static void bezier2(PtF a, PtF ctl, PtF b, std::vector<PtF>& out, int seg = 10);

    // primitiva zariadenia (pixely)
    virtual void dLine(PtF a, PtF b, Color c, float w) = 0;
    virtual void dPolyline(const PtF* p, int n, Color c, float w, bool closed) = 0;
    virtual void dFill(const PtF* p, int n, Color c) = 0;
    virtual void dCircle(PtF c, float r, Color col, float w, bool fill) = 0;
    virtual void dRound(RectF r, float rad, Color c, float w, bool fill) = 0;
    virtual void dText(PtF p, const std::wstring& s, Color c, float px, int align, bool bold = false, bool icon = false) = 0;
    virtual PtF dMeasure(const std::wstring& s, float px, bool bold = false) = 0;
    virtual void dPushClip(RectF r) = 0;
    virtual void dPopClip() = 0;
};

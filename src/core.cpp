#include "core.h"
#include <cwchar>
#include <cwctype>

Theme T;
int g_symIEC = 1;

float distToSeg(PtF p, PtF a, PtF b) {
    float dx = b.x - a.x, dy = b.y - a.y;
    float l2 = dx * dx + dy * dy;
    float t = l2 > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2 : 0;
    t = std::clamp(t, 0.0f, 1.0f);
    return distF(p, { a.x + dx * t, a.y + dy * t });
}

Color rgb(uint32_t hex, float a) {
    return { ((hex >> 16) & 255) / 255.0f, ((hex >> 8) & 255) / 255.0f, (hex & 255) / 255.0f, a };
}
Color mixC(Color a, Color b, float t) {
    return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t };
}
Color withA(Color c, float a) { c.a = a; return c; }

void setTheme(bool dark) {
    T.dark = dark;
    if (dark) {
        T.bg = rgb(0x15161b); T.canvas = rgb(0x1a1c22); T.gridDot = rgb(0x343946); T.gridLine = rgb(0x23262e);
        T.panel = rgb(0x1f2128); T.panel2 = rgb(0x272a33); T.panel3 = rgb(0x30343f); T.border = rgb(0x30343f);
        T.text = rgb(0xe6e8ee); T.textDim = rgb(0x8b92a5); T.accent = rgb(0x4f9dff); T.accentText = rgb(0xffffff);
        T.element = rgb(0xcfd4de); T.selFill = rgb(0x4f9dff, 0.10f); T.selBorder = rgb(0x4f9dff, 0.85f);
        T.dot = rgb(0xffd24a); T.vPos = rgb(0x3ddc84); T.vNeg = rgb(0xff5d6c); T.vZero = rgb(0x7e8699);
        T.warn = rgb(0xffb547); T.error = rgb(0xff5d6c); T.scopeBg = rgb(0x121318); T.scopeGrid = rgb(0x262a33);
        T.tip = rgb(0x262a33, 0.97f); T.editBg = rgb(0x15161b); T.open = rgb(0xff5d6c);
    } else {
        T.bg = rgb(0xe9ecf1); T.canvas = rgb(0xffffff); T.gridDot = rgb(0xc9ced8); T.gridLine = rgb(0xeef0f4);
        T.panel = rgb(0xf6f7f9); T.panel2 = rgb(0xeceef2); T.panel3 = rgb(0xdfe2e8); T.border = rgb(0xd8dce3);
        T.text = rgb(0x1c2030); T.textDim = rgb(0x687083); T.accent = rgb(0x2f6fe0); T.accentText = rgb(0xffffff);
        T.element = rgb(0x262b36); T.selFill = rgb(0x2f6fe0, 0.08f); T.selBorder = rgb(0x2f6fe0, 0.85f);
        T.dot = rgb(0xe09a00); T.vPos = rgb(0x12a35a); T.vNeg = rgb(0xe0384a); T.vZero = rgb(0x5d6577);
        T.warn = rgb(0xc77700); T.error = rgb(0xd8283b); T.scopeBg = rgb(0xfbfcfd); T.scopeGrid = rgb(0xe3e6ec);
        T.tip = rgb(0xffffff, 0.98f); T.editBg = rgb(0xffffff); T.open = rgb(0xe0384a);
    }
}

Color voltColor(double v, double range) {
    if (range <= 0) range = 1;
    float t = (float)std::clamp(v / range, -1.0, 1.0);
    if (t >= 0) return mixC(T.vZero, T.vPos, std::sqrt(t));
    return mixC(T.vZero, T.vNeg, std::sqrt(-t));
}

// ---------------------------------------------------------------- jednotky SI
static const wchar_t* kPrefixes[] = { L"f", L"p", L"n", L"µ", L"m", L"", L"k", L"M", L"G", L"T" };

bool g_baseUnits = false;

// cislo bez predpony s danym poctom platnych cislic, napr. 0.00472, 4700
static std::wstring fmtPlain(double v, int digits) {
    wchar_t buf[96];
    double a = std::fabs(v);
    if (a < 1e-15) return L"0";
    int dec = std::clamp(digits - 1 - (int)std::floor(std::log10(a)), 0, 15);
    swprintf(buf, 96, L"%.*f", dec, v);
    std::wstring s = buf;
    if (s.find(L'.') != std::wstring::npos) {
        while (!s.empty() && s.back() == L'0') s.pop_back();
        if (!s.empty() && s.back() == L'.') s.pop_back();
    }
    if (s == L"-0") s = L"0";
    return s;
}

std::wstring fmtSI(double v, const std::wstring& unit, int digits) {
    wchar_t buf[64];
    if (!std::isfinite(v)) return L"—";
    double a = std::fabs(v);
    if (a < 1e-15) {
        return L"0 " + unit;
    }
    if (g_baseUnits) return unit.empty() ? fmtPlain(v, digits) : fmtPlain(v, digits) + L" " + unit;
    int e3 = (int)std::floor(std::log10(a) / 3.0);
    e3 = std::clamp(e3, -5, 4);
    double m = v / std::pow(10.0, e3 * 3);
    // zaokruhlenie moze prekrocit 1000
    swprintf(buf, 64, L"%.*g", digits, m);
    double mr = _wtof(buf);
    if (std::fabs(mr) >= 1000.0 && e3 < 4) { e3++; m = v / std::pow(10.0, e3 * 3); swprintf(buf, 64, L"%.*g", digits, m); }
    std::wstring s = buf;
    s += L" ";
    s += kPrefixes[e3 + 5];
    s += unit;
    return s;
}

std::wstring fmtEdit(double v) {
    wchar_t buf[64];
    double a = std::fabs(v);
    if (a < 1e-15) return L"0";
    if (g_baseUnits) return fmtPlain(v, 6);
    int e3 = (int)std::floor(std::log10(a) / 3.0);
    e3 = std::clamp(e3, -5, 4);
    if (e3 == 0) { swprintf(buf, 64, L"%.6g", v); return buf; }
    double m = v / std::pow(10.0, e3 * 3);
    swprintf(buf, 64, L"%.6g", m);
    std::wstring s = buf;
    const wchar_t* p = kPrefixes[e3 + 5];
    if (e3 == -2) p = L"u";
    s += p;
    return s;
}

bool parseSI(const std::wstring& in, double& out) {
    std::wstring s;
    for (wchar_t c : in) if (c != L' ' && c != L'\t') s += (c == L',' ? L'.' : c);
    if (s.empty()) return false;
    // podpora zapisu 4k7
    for (size_t i = 1; i + 1 < s.size(); i++) {
        wchar_t c = s[i];
        if ((c == L'k' || c == L'K' || c == L'M' || c == L'm' || c == L'u' || c == L'µ' || c == L'n' || c == L'p' || c == L'R' || c == L'r')
            && iswdigit(s[i - 1]) && iswdigit(s[i + 1]) && s.find(L'.') == std::wstring::npos) {
            std::wstring pre = s.substr(0, i), post = s.substr(i + 1);
            size_t k = 0; while (k < post.size() && iswdigit(post[k])) k++;
            std::wstring rest = post.substr(k);
            wchar_t pf = (c == L'R' || c == L'r') ? 0 : c;
            s = pre + L"." + post.substr(0, k) + (pf ? std::wstring(1, pf) : L"") + rest;
            break;
        }
    }
    wchar_t* end = nullptr;
    double v = wcstod(s.c_str(), &end);
    if (end == s.c_str()) return false;
    std::wstring rest = end;
    double mul = 1;
    if (!rest.empty()) {
        if (rest.size() >= 3 && (_wcsnicmp(rest.c_str(), L"meg", 3) == 0)) mul = 1e6;
        else switch (rest[0]) {
        case L'f': mul = 1e-15; break;
        case L'p': mul = 1e-12; break;
        case L'n': mul = 1e-9; break;
        case L'u': case L'µ': case 0x03BC: mul = 1e-6; break;
        case L'm': mul = 1e-3; break;
        case L'k': case L'K': mul = 1e3; break;
        case L'M': mul = 1e6; break;
        case L'G': mul = 1e9; break;
        case L'T': mul = 1e12; break;
        default: mul = 1; break;
        }
    }
    out = v * mul;
    return std::isfinite(out);
}

std::string toUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}
std::wstring fromUtf8(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

// ---------------------------------------------------------------- Gfx
void Gfx::setLocal(Pt o, int rot, bool flip) {
    float s = flip ? -1.0f : 1.0f;
    switch (rot & 3) {
    case 0: m11 = 1; m12 = 0; m21 = 0; m22 = s; break;
    case 1: m11 = 0; m12 = 1; m21 = -s; m22 = 0; break;
    case 2: m11 = -1; m12 = 0; m21 = 0; m22 = -s; break;
    default: m11 = 0; m12 = -1; m21 = s; m22 = 0; break;
    }
    ox = (float)o.x; oy = (float)o.y;
}

void Gfx::setLine(Pt a, Pt b) {
    float dx = (float)(b.x - a.x), dy = (float)(b.y - a.y);
    float l = std::sqrt(dx * dx + dy * dy);
    if (l < 1e-6f) { dx = 1; dy = 0; l = 1; }
    float ux = dx / l, uy = dy / l;
    m11 = ux; m12 = uy; m21 = -uy; m22 = ux;
    ox = (float)a.x; oy = (float)a.y;
}

void Gfx::line(PtF a, PtF b, Color c, float w) { dLine(LD(a), LD(b), c, w * vs); }

void Gfx::poly(std::initializer_list<PtF> p, Color c, float w, bool closed) {
    PtF buf[64]; int n = 0;
    for (auto& q : p) { if (n < 64) buf[n++] = LD(q); }
    dPolyline(buf, n, c, w * vs, closed);
}
void Gfx::polyV(const std::vector<PtF>& p, Color c, float w, bool closed) {
    std::vector<PtF> d(p.size());
    for (size_t i = 0; i < p.size(); i++) d[i] = LD(p[i]);
    dPolyline(d.data(), (int)d.size(), c, w * vs, closed);
}
void Gfx::fill(const std::vector<PtF>& p, Color c) {
    std::vector<PtF> d(p.size());
    for (size_t i = 0; i < p.size(); i++) d[i] = LD(p[i]);
    dFill(d.data(), (int)d.size(), c);
}
void Gfx::fill(std::initializer_list<PtF> p, Color c) {
    PtF buf[64]; int n = 0;
    for (auto& q : p) { if (n < 64) buf[n++] = LD(q); }
    dFill(buf, n, c);
}
void Gfx::circle(PtF c, float r, Color col, float w) { dCircle(LD(c), r * vs, col, w * vs, false); }
void Gfx::fillCircle(PtF c, float r, Color col) { dCircle(LD(c), r * vs, col, 0, true); }
void Gfx::arc(PtF c, float r, float a0, float a1, Color col, float w, int seg) {
    std::vector<PtF> d(seg + 1);
    for (int i = 0; i <= seg; i++) {
        float a = a0 + (a1 - a0) * i / seg;
        d[i] = LD({ c.x + r * std::cos(a), c.y + r * std::sin(a) });
    }
    dPolyline(d.data(), (int)d.size(), col, w * vs, false);
}
void Gfx::rect(PtF a, PtF b, Color c, float w) { poly({ a, {b.x, a.y}, b, {a.x, b.y} }, c, w, true); }
void Gfx::fillRect(PtF a, PtF b, Color c) { fill({ a, {b.x, a.y}, b, {a.x, b.y} }, c); }
void Gfx::text(PtF local, const std::wstring& s, Color c, float size, int align, bool bold) {
    textW(W(local), s, c, size, align, bold);
}
void Gfx::textW(PtF world, const std::wstring& s, Color c, float size, int align, bool bold) {
    float px = size * vs;
    if (px < 5.0f) return;
    dText(D(world), s, c, px, align, bold);
}
void Gfx::bezier2(PtF a, PtF ctl, PtF b, std::vector<PtF>& out, int seg) {
    for (int i = 0; i <= seg; i++) {
        float t = (float)i / seg, u = 1 - t;
        out.push_back({ u * u * a.x + 2 * u * t * ctl.x + t * t * b.x, u * u * a.y + 2 * u * t * ctl.y + t * t * b.y });
    }
}

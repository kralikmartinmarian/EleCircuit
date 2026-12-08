#include "gfx_d2d.h"

template <class T> static void SafeRel(T*& p) { if (p) { p->Release(); p = nullptr; } }

void D2DGfx::init(ID2D1Factory* f, IDWriteFactory* d) {
    fac = f; dw = d;
    D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    fac->CreateStrokeStyle(sp, nullptr, 0, &stroke);
    // ikonove pismo (Windows 11: Segoe Fluent Icons, Windows 10: Segoe MDL2 Assets)
    IDWriteFontCollection* col = nullptr;
    if (SUCCEEDED(dw->GetSystemFontCollection(&col, FALSE)) && col) {
        UINT32 idx; BOOL ex = FALSE;
        if (SUCCEEDED(col->FindFamilyName(L"Segoe Fluent Icons", &idx, &ex)) && ex) iconFont = L"Segoe Fluent Icons";
        else if (SUCCEEDED(col->FindFamilyName(L"Segoe MDL2 Assets", &idx, &ex)) && ex) iconFont = L"Segoe MDL2 Assets";
        col->Release();
    }
}

void D2DGfx::bind(ID2D1RenderTarget* r) {
    SafeRel(br);
    rt = r;
    if (rt) rt->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 1), &br);
}
void D2DGfx::unbind() { SafeRel(br); rt = nullptr; }
void D2DGfx::release() {
    unbind();
    for (auto& [k, f] : fmts) f->Release();
    fmts.clear();
    SafeRel(stroke);
}

ID2D1SolidColorBrush* D2DGfx::B(Color c) {
    br->SetColor(D2D1::ColorF(c.r, c.g, c.b, c.a * alpha));
    return br;
}

IDWriteTextFormat* D2DGfx::fmt(float px, bool bold, bool icon) {
    int key = (int)std::lround(px * 4) * 4 + (bold ? 2 : 0) + (icon ? 1 : 0);
    auto it = fmts.find(key);
    if (it != fmts.end()) return it->second;
    IDWriteTextFormat* f = nullptr;
    const wchar_t* fam = icon && !iconFont.empty() ? iconFont.c_str() : L"Segoe UI";
    dw->CreateTextFormat(fam, nullptr, bold ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, std::max(1.0f, px), L"sk-SK", &f);
    if (f) f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    fmts[key] = f;
    return f;
}

void D2DGfx::dLine(PtF a, PtF b, Color c, float w) {
    rt->DrawLine({ a.x, a.y }, { b.x, b.y }, B(c), std::max(w, 0.6f), stroke);
}

void D2DGfx::dPolyline(const PtF* p, int n, Color c, float w, bool closed) {
    if (n < 2) return;
    if (n == 2 && !closed) { dLine(p[0], p[1], c, w); return; }
    ID2D1PathGeometry* geo = nullptr;
    if (FAILED(fac->CreatePathGeometry(&geo))) return;
    ID2D1GeometrySink* sink = nullptr;
    if (SUCCEEDED(geo->Open(&sink))) {
        sink->BeginFigure({ p[0].x, p[0].y }, D2D1_FIGURE_BEGIN_HOLLOW);
        for (int i = 1; i < n; i++) sink->AddLine({ p[i].x, p[i].y });
        sink->EndFigure(closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
        sink->Close();
        sink->Release();
        rt->DrawGeometry(geo, B(c), std::max(w, 0.6f), stroke);
    }
    geo->Release();
}

void D2DGfx::dFill(const PtF* p, int n, Color c) {
    if (n < 3) return;
    ID2D1PathGeometry* geo = nullptr;
    if (FAILED(fac->CreatePathGeometry(&geo))) return;
    ID2D1GeometrySink* sink = nullptr;
    if (SUCCEEDED(geo->Open(&sink))) {
        sink->BeginFigure({ p[0].x, p[0].y }, D2D1_FIGURE_BEGIN_FILLED);
        for (int i = 1; i < n; i++) sink->AddLine({ p[i].x, p[i].y });
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        sink->Release();
        rt->FillGeometry(geo, B(c));
    }
    geo->Release();
}

void D2DGfx::dCircle(PtF c, float r, Color col, float w, bool fill) {
    D2D1_ELLIPSE e = D2D1::Ellipse({ c.x, c.y }, r, r);
    if (fill) rt->FillEllipse(e, B(col));
    else rt->DrawEllipse(e, B(col), std::max(w, 0.6f), stroke);
}

void D2DGfx::dRound(RectF r, float rad, Color c, float w, bool fill) {
    D2D1_ROUNDED_RECT rr = { { r.l, r.t, r.r, r.b }, rad, rad };
    if (fill) rt->FillRoundedRectangle(rr, B(c));
    else rt->DrawRoundedRectangle(rr, B(c), std::max(w, 0.6f));
}

void D2DGfx::dText(PtF p, const std::wstring& s, Color c, float px, int align, bool bold, bool icon) {
    if (s.empty()) return;
    IDWriteTextFormat* f = fmt(px, bold, icon);
    if (!f) return;
    const float BIG = 20000;
    D2D1_RECT_F r;
    int h = align & 3, v = align & 12;
    if (h == AL_C) { f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); r.left = p.x - BIG; r.right = p.x + BIG; }
    else if (h == AL_R) { f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING); r.left = p.x - BIG; r.right = p.x; }
    else { f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING); r.left = p.x; r.right = p.x + BIG; }
    if (v == AL_M) { f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER); r.top = p.y - BIG; r.bottom = p.y + BIG; }
    else if (v == AL_B) { f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_FAR); r.top = p.y - BIG; r.bottom = p.y; }
    else { f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR); r.top = p.y; r.bottom = p.y + BIG; }
    rt->DrawText(s.c_str(), (UINT32)s.size(), f, r, B(c), D2D1_DRAW_TEXT_OPTIONS_NONE);
}

void D2DGfx::dTextBox(RectF rc, const std::wstring& s, Color c, float px, int align, bool bold) {
    if (s.empty()) return;
    IDWriteTextFormat* f = fmt(px, bold, false);
    int h = align & 3, v = align & 12;
    f->SetTextAlignment(h == AL_C ? DWRITE_TEXT_ALIGNMENT_CENTER : h == AL_R ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);
    f->SetParagraphAlignment(v == AL_M ? DWRITE_PARAGRAPH_ALIGNMENT_CENTER : v == AL_B ? DWRITE_PARAGRAPH_ALIGNMENT_FAR : DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    f->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
    rt->DrawText(s.c_str(), (UINT32)s.size(), f, { rc.l, rc.t, rc.r, rc.b }, B(c), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
}

PtF D2DGfx::dMeasure(const std::wstring& s, float px, bool bold) {
    IDWriteTextFormat* f = fmt(px, bold, false);
    if (!f || s.empty()) return { 0.0f, px * 1.3f };
    f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    IDWriteTextLayout* lay = nullptr;
    PtF r = { 0.0f, 0.0f };
    if (SUCCEEDED(dw->CreateTextLayout(s.c_str(), (UINT32)s.size(), f, 10000, 10000, &lay)) && lay) {
        DWRITE_TEXT_METRICS m;
        lay->GetMetrics(&m);
        r = { m.widthIncludingTrailingWhitespace, m.height };
        lay->Release();
    }
    return r;
}

void D2DGfx::dPushClip(RectF r) { rt->PushAxisAlignedClip({ r.l, r.t, r.r, r.b }, D2D1_ANTIALIAS_MODE_ALIASED); }
void D2DGfx::dPopClip() { rt->PopAxisAlignedClip(); }

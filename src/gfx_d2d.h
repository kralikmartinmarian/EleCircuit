// EleCircuit - implementacia Gfx pomocou Direct2D / DirectWrite
#pragma once
#include "core.h"
#include <d2d1.h>
#include <dwrite.h>
#include <map>

class D2DGfx : public Gfx {
public:
    ID2D1Factory* fac = nullptr;
    IDWriteFactory* dw = nullptr;
    ID2D1RenderTarget* rt = nullptr;
    ID2D1SolidColorBrush* br = nullptr;
    ID2D1StrokeStyle* stroke = nullptr;
    std::map<int, IDWriteTextFormat*> fmts;
    std::wstring iconFont;

    void init(ID2D1Factory* f, IDWriteFactory* d);
    void bind(ID2D1RenderTarget* r);
    void unbind();
    void release();
    ID2D1SolidColorBrush* B(Color c);
    IDWriteTextFormat* fmt(float px, bool bold, bool icon);
    bool hasIcons() const { return !iconFont.empty(); }

    void dLine(PtF a, PtF b, Color c, float w) override;
    void dPolyline(const PtF* p, int n, Color c, float w, bool closed) override;
    void dFill(const PtF* p, int n, Color c) override;
    void dCircle(PtF c, float r, Color col, float w, bool fill) override;
    void dRound(RectF r, float rad, Color c, float w, bool fill) override;
    void dText(PtF p, const std::wstring& s, Color c, float px, int align, bool bold = false, bool icon = false) override;
    PtF dMeasure(const std::wstring& s, float px, bool bold = false) override;
    void dPushClip(RectF r) override;
    void dPopClip() override;
    void dTextBox(RectF r, const std::wstring& s, Color c, float px, int align, bool bold = false);
};

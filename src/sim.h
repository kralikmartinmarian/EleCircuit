// EleCircuit - simulacne jadro (modifikovana uzlova analyza, Newton-Raphson, lichobeznikova integracia)
#pragma once
#include "elements.h"
#include <map>

class Sim {
public:
    std::vector<std::unique_ptr<Element>> elems;
    double t = 0, dt = 5e-6;
    int nNodes = 1, nVS = 0, N = 0;
    bool needRebuild = true, matDirty = true, luValid = false, isNonlinear = false, nlConv = true;
    std::wstring error;
    int convFail = 0;
    int nextUid = 1;

    std::vector<double> Alin, A, b, bstep, x, xn;
    std::vector<int> perm;
    double* cA = nullptr;
    double* cB = nullptr;
    std::vector<Element*> nlElems;

    // informacie pre zobrazenie (spoje, otvorene konce)
    struct PInfo { Pt p; int count; int node; bool ground; };
    std::vector<PInfo> pinfo;

    // pristup k rieseniu
    double V(int node) const { return node <= 0 ? 0.0 : x[node - 1]; }
    double I(int vs) const { return x[nNodes - 1 + vs]; }
    int vsRow(int vs) const { return nNodes - 1 + vs; }

    // pecatenie (stamping)
    void addA(int r, int c, double v) { if (r < 0 || c < 0 || !cA) return; cA[(size_t)r * N + c] += v; }
    void addB(int r, double v) { if (r < 0 || !cB) return; cB[r] += v; }
    void stampG(int a, int bn, double g) {
        int i = a - 1, j = bn - 1;
        addA(i, i, g); addA(j, j, g); addA(i, j, -g); addA(j, i, -g);
    }
    void stampI(int a, int bn, double i) { addB(a - 1, -i); addB(bn - 1, i); } // prud i z a do b cez prvok
    void stampVSMat(int pos, int neg, int vs) {
        int r = vsRow(vs);
        addA(pos - 1, r, 1); addA(neg - 1, r, -1); addA(r, pos - 1, 1); addA(r, neg - 1, -1);
    }
    void stampVSRhs(int vs, double v) { addB(vsRow(vs), v); }
    void stampVCCS(int a, int bn, int c, int d, double g) { // prud a->b = g*(Vc-Vd)
        addA(a - 1, c - 1, g); addA(a - 1, d - 1, -g); addA(bn - 1, c - 1, -g); addA(bn - 1, d - 1, g);
    }
    void stampJac(const int* nd, int n, const double* J, const double* C) {
        for (int t2 = 0; t2 < n; t2++) {
            int r = nd[t2] - 1;
            for (int u = 0; u < n; u++) addA(r, nd[u] - 1, J[t2 * n + u]);
            addB(r, -C[t2]);
        }
    }
    void markDirty() { matDirty = true; }

    void build();
    bool step();
    void reset();
    void syncDisplay();     // prudy vo vodicoch
    Element* findUid(int uid) const;

    // subory
    std::string serialize(bool selectedOnly, const std::vector<std::string>& extra = {}) const;
    static bool parse(const std::string& text, std::vector<std::unique_ptr<Element>>& out, std::vector<std::string>& settings);

private:
    // les vodicov na vypocet prudov
    std::vector<Pt> wpts;
    std::vector<int> wOrder, wParent;
    std::vector<Element*> wParentWire;
    std::vector<std::vector<std::pair<Element*, int>>> wInj;
    std::vector<double> wSub;
};

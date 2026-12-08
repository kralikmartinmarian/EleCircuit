#include "sim.h"
#include <numeric>
#include <queue>
#include <cstdio>
#include <cstring>

static const double GMIN = 1e-10;

// ---------------------------------------------------------------- LU rozklad
static bool luFactor(std::vector<double>& a, int n, std::vector<int>& perm) {
    perm.resize(n);
    for (int i = 0; i < n; i++) perm[i] = i;
    for (int k = 0; k < n; k++) {
        int p = k;
        double mx = std::fabs(a[(size_t)k * n + k]);
        for (int i = k + 1; i < n; i++) {
            double v = std::fabs(a[(size_t)i * n + k]);
            if (v > mx) { mx = v; p = i; }
        }
        if (mx < 1e-18 || !std::isfinite(mx)) return false;
        if (p != k) {
            for (int j = 0; j < n; j++) std::swap(a[(size_t)k * n + j], a[(size_t)p * n + j]);
            std::swap(perm[k], perm[p]);
        }
        double piv = a[(size_t)k * n + k];
        double* rk = &a[(size_t)k * n];
        for (int i = k + 1; i < n; i++) {
            double* ri = &a[(size_t)i * n];
            if (ri[k] == 0) continue;
            double f = ri[k] / piv;
            ri[k] = f;
            for (int j = k + 1; j < n; j++) ri[j] -= f * rk[j];
        }
    }
    return true;
}

static void luSolve(const std::vector<double>& a, int n, const std::vector<int>& perm, std::vector<double>& b) {
    std::vector<double> y(n);
    for (int i = 0; i < n; i++) y[i] = b[perm[i]];
    for (int i = 0; i < n; i++) {
        const double* ri = &a[(size_t)i * n];
        double s = y[i];
        for (int j = 0; j < i; j++) s -= ri[j] * y[j];
        y[i] = s;
    }
    for (int i = n - 1; i >= 0; i--) {
        const double* ri = &a[(size_t)i * n];
        double s = y[i];
        for (int j = i + 1; j < n; j++) s -= ri[j] * y[j];
        y[i] = s / ri[i];
    }
    b.swap(y);
}

// ---------------------------------------------------------------- zostavenie siete
void Sim::build() {
    needRebuild = false;
    error.clear();
    std::map<std::pair<int, int>, int> pidx;
    std::vector<Pt> pts;
    auto getP = [&](Pt p) {
        auto k = std::make_pair(p.x, p.y);
        auto it = pidx.find(k);
        if (it != pidx.end()) return it->second;
        int i = (int)pts.size();
        pts.push_back(p);
        pidx[k] = i;
        return i;
    };
    for (auto& e : elems)
        for (int k = 0; k < e->numTerm(); k++) getP(e->term(k));
    int nP = (int)pts.size();
    std::vector<int> par(nP + 1);
    std::iota(par.begin(), par.end(), 0);
    std::function<int(int)> find = [&](int i) { while (par[i] != i) { par[i] = par[par[i]]; i = par[i]; } return i; };
    auto unite = [&](int a, int b) { a = find(a); b = find(b); if (a != b) par[a] = b; };
    int G = nP;
    std::vector<char> gnd(nP, 0);
    for (auto& e : elems) {
        if (e->type == ET::Wire) unite(getP(e->p1), getP(e->p2));
        else if (e->type == ET::Ground) { int i = getP(e->p1); unite(i, G); gnd[i] = 1; }
    }
    std::vector<int> rootNode(nP + 1, -1);
    rootNode[find(G)] = 0;
    int nn = 1;
    std::vector<int> ptNode(nP);
    for (int i = 0; i < nP; i++) {
        int r = find(i);
        if (rootNode[r] < 0) rootNode[r] = nn++;
        ptNode[i] = rootNode[r];
    }
    // svorky prvkov
    int nvs = 0;
    nlElems.clear();
    isNonlinear = false;
    std::vector<int> cnt(nP, 0);
    for (auto& e : elems) {
        int nt = e->numTerm();
        e->nodes.assign(nt + e->numInternal(), 0);
        for (int k = 0; k < nt; k++) {
            int pi = getP(e->term(k));
            e->nodes[k] = ptNode[pi];
            cnt[pi]++;
        }
        for (int k = 0; k < e->numInternal(); k++) e->nodes[nt + k] = nn++;
        e->vsBase = nvs;
        nvs += e->numVS();
        e->tv.assign(nt, 0.0);
        e->dotPos.resize(std::max(1, nt), 0.0f);
        if (e->nonlinear()) { isNonlinear = true; nlElems.push_back(e.get()); }
    }
    nNodes = nn;
    nVS = nvs;
    int oldN = N;
    N = nn - 1 + nvs;
    Alin.assign((size_t)N * N, 0.0);
    A.assign((size_t)N * N, 0.0);
    b.assign(N, 0.0);
    bstep.assign(N, 0.0);
    if (oldN != N) x.assign(N, 0.0);
    xn.assign(N, 0.0);
    matDirty = true;
    luValid = false;

    pinfo.clear();
    for (int i = 0; i < nP; i++) pinfo.push_back({ pts[i], cnt[i], ptNode[i], gnd[i] != 0 });

    // les vodicov
    wpts = pts;
    std::vector<std::vector<std::pair<int, Element*>>> adj(nP);
    for (auto& e : elems) {
        if (e->type != ET::Wire) continue;
        int a = getP(e->p1), bq = getP(e->p2);
        if (a == bq) continue;
        adj[a].push_back({ bq, e.get() });
        adj[bq].push_back({ a, e.get() });
    }
    wInj.assign(nP, {});
    for (auto& e : elems) {
        if (e->type == ET::Wire || e->type == ET::Ground) continue;
        for (int k = 0; k < e->numTerm(); k++) wInj[getP(e->term(k))].push_back({ e.get(), k });
    }
    wOrder.clear();
    wParent.assign(nP, -1);
    wParentWire.assign(nP, nullptr);
    std::vector<char> vis(nP, 0);
    auto bfs = [&](int r) {
        std::queue<int> q;
        q.push(r); vis[r] = 1;
        while (!q.empty()) {
            int v = q.front(); q.pop();
            wOrder.push_back(v);
            for (auto& [nb, w] : adj[v]) {
                if (vis[nb]) continue;
                vis[nb] = 1;
                wParent[nb] = v;
                wParentWire[nb] = w;
                q.push(nb);
            }
        }
    };
    for (int i = 0; i < nP; i++) if (gnd[i] && !adj[i].empty() && !vis[i]) bfs(i);
    for (int i = 0; i < nP; i++) if (!adj[i].empty() && !vis[i]) bfs(i);
}

Element* Sim::findUid(int uid) const {
    for (auto& e : elems) if (e->uid == uid) return e.get();
    return nullptr;
}

void Sim::reset() {
    t = 0;
    std::fill(x.begin(), x.end(), 0.0);
    for (auto& e : elems) e->reset();
    matDirty = true;
    luValid = false;
    error.clear();
    convFail = 0;
}

bool Sim::step() {
    if (needRebuild) build();
    if (!error.empty()) return false;
    if (N == 0) {
        for (auto& e : elems) e->stepDone(*this);
        t += dt;
        return true;
    }
    if (matDirty) {
        std::fill(Alin.begin(), Alin.end(), 0.0);
        cA = Alin.data(); cB = nullptr;
        for (auto& e : elems) e->stampLin(*this);
        for (int i = 0; i < nNodes - 1; i++) Alin[(size_t)i * N + i] += GMIN;
        matDirty = false;
        luValid = false;
    }
    std::fill(bstep.begin(), bstep.end(), 0.0);
    cA = nullptr; cB = bstep.data();
    for (auto& e : elems) e->stampStep(*this);

    if (!isNonlinear) {
        if (!luValid) {
            A = Alin;
            if (!luFactor(A, N, perm)) {
                error = L"Singulárna matica – skontrolujte skratovaný zdroj napätia alebo paralelné zdroje.";
                return false;
            }
            luValid = true;
        }
        xn = bstep;
        luSolve(A, N, perm, xn);
        x.swap(xn);
    } else {
        bool ok = false;
        for (int it = 0; it < 120; it++) {
            A = Alin;
            b = bstep;
            cA = A.data(); cB = b.data();
            nlConv = true;
            for (Element* e : nlElems) e->stampNL(*this);
            if (!luFactor(A, N, perm)) {
                error = L"Singulárna matica – skontrolujte skratovaný zdroj napätia alebo paralelné zdroje.";
                cA = cB = nullptr;
                return false;
            }
            xn = b;
            luSolve(A, N, perm, xn);
            bool conv = nlConv;
            if (conv) {
                for (int i = 0; i < N; i++) {
                    double d = std::fabs(xn[i] - x[i]);
                    if (d > 1e-6 + 1e-4 * std::fabs(xn[i])) { conv = false; break; }
                }
            }
            x.swap(xn);
            if (conv && it > 0) { ok = true; break; }
        }
        if (!ok) convFail++;
    }
    cA = cB = nullptr;
    for (int i = 0; i < N; i++) {
        if (!std::isfinite(x[i])) {
            error = L"Simulácia zlyhala (nekonečná hodnota). Skúste menší časový krok.";
            std::fill(x.begin(), x.end(), 0.0);
            return false;
        }
    }
    for (auto& e : elems) {
        for (int k = 0; k < (int)e->tv.size(); k++) e->tv[k] = V(e->nodes[k]);
    }
    for (auto& e : elems) e->stepDone(*this);
    t += dt;
    return true;
}

void Sim::syncDisplay() {
    if (needRebuild) return;
    for (auto& e : elems) if (e->type == ET::Wire) e->cur = 0;
    wSub.assign(wpts.size(), 0.0);
    for (size_t i = 0; i < wInj.size(); i++)
        for (auto& [e, k] : wInj[i]) wSub[i] += e->termCur(k);
    for (int idx = (int)wOrder.size() - 1; idx >= 0; idx--) {
        int v = wOrder[idx];
        int p = wParent[v];
        if (p < 0) continue;
        double f = wSub[v];
        Element* w = wParentWire[v];
        w->cur = (w->p2 == wpts[v]) ? f : -f;
        wSub[p] += f;
    }
}

// ---------------------------------------------------------------- subory
static std::string quote(const std::string& s) {
    std::string r = "\"";
    for (char c : s) {
        if (c == '"') r += "\\\"";
        else if (c == '\\') r += "\\\\";
        else if (c == '\n') r += "\\n";
        else if (c == '\r') continue;
        else r += c;
    }
    return r + "\"";
}

std::string Sim::serialize(bool selectedOnly, const std::vector<std::string>& extra) const {
    std::string s = "EleCircuit 1\n";
    char buf[256];
    snprintf(buf, sizeof buf, "$ dt %.10g\n", dt);
    s += buf;
    for (auto& x2 : extra) s += "$ " + x2 + "\n";
    for (auto& e : elems) {
        if (selectedOnly && !e->sel) continue;
        snprintf(buf, sizeof buf, "%s %d %d %d %d %d %d %d ", e->info().key, e->p1.x, e->p1.y, e->p2.x, e->p2.y, e->rot, e->flip ? 1 : 0, e->uid);
        s += buf;
        s += quote(toUtf8(e->name));
        for (auto& p : e->params) {
            s += " " + p.key + "=";
            if (p.kind == PK::Text) s += quote(toUtf8(p.s));
            else { snprintf(buf, sizeof buf, "%.10g", p.v); s += buf; }
        }
        s += "\n";
    }
    return s;
}

static std::vector<std::string> tokenize(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    bool inTok = false, inQ = false;
    for (size_t i = 0; i < line.size(); i++) {
        char c = line[i];
        if (inQ) {
            if (c == '\\' && i + 1 < line.size()) {
                char n = line[++i];
                cur += (n == 'n') ? '\n' : n;
            } else if (c == '"') inQ = false;
            else cur += c;
            continue;
        }
        if (c == '"') { inQ = true; inTok = true; continue; }
        if (c == ' ' || c == '\t' || c == '\r') {
            if (inTok) { out.push_back(cur); cur.clear(); inTok = false; }
            continue;
        }
        cur += c;
        inTok = true;
    }
    if (inTok) out.push_back(cur);
    return out;
}

bool Sim::parse(const std::string& text, std::vector<std::unique_ptr<Element>>& out, std::vector<std::string>& settings) {
    size_t pos = 0;
    bool any = false;
    while (pos < text.size()) {
        size_t e = text.find('\n', pos);
        if (e == std::string::npos) e = text.size();
        std::string line = text.substr(pos, e - pos);
        pos = e + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        if (line.rfind("EleCircuit", 0) == 0) { any = true; continue; }
        if (line[0] == '$') { settings.push_back(line.size() > 2 ? line.substr(2) : ""); continue; }
        auto tk = tokenize(line);
        if (tk.size() < 8) continue;
        ET t = typeFromKey(tk[0]);
        if (t == ET::COUNT) continue;
        auto el = createElement(t);
        el->p1 = { atoi(tk[1].c_str()), atoi(tk[2].c_str()) };
        el->p2 = { atoi(tk[3].c_str()), atoi(tk[4].c_str()) };
        el->rot = atoi(tk[5].c_str()) & 3;
        el->flip = atoi(tk[6].c_str()) != 0;
        el->uid = atoi(tk[7].c_str());
        if (tk.size() > 8) el->name = fromUtf8(tk[8]);
        for (size_t i = 9; i < tk.size(); i++) {
            size_t eq = tk[i].find('=');
            if (eq == std::string::npos) continue;
            std::string k = tk[i].substr(0, eq), v = tk[i].substr(eq + 1);
            Param* p = el->findP(k);
            if (!p) continue;
            if (p->kind == PK::Text) p->s = fromUtf8(v);
            else p->v = atof(v.c_str());
        }
        el->refresh();
        out.push_back(std::move(el));
        any = true;
    }
    return any;
}

// =============================================================================
// qfz_seg.cpp — Segmentação hierárquica por zonas quase-planas (QFZ),
// árvore geradora mínima (MST) e mapa de saliência.
//
// Teoria de Grafos e Computabilidade — PUC Minas 2026/2 — Parte (b)
// Base: Cousty, Najman, Kenmochi & Guimarães, "Hierarchical Segmentations with
// Graphs: Quasi-flat Zones, Minimum Spanning Trees, and Saliency Maps",
// JMIV 60(4):479-502, 2018.
//
// Compilar:  g++ -O2 -std=c++17 qfz_seg.cpp -o qfz_seg                       (Linux/Mac/MinGW)
//            cl /O2 /std:c++17 /EHsc /utf-8 qfz_seg.cpp /Fe:qfz_seg.exe        (Visual Studio)
// Usar:      ./qfz_seg -i foto.png [-t rgb|gray] [-n 4|8] [-a area|dynamics|volume|none]
//                      [-r 10,50,200] [-l 500,5000] [-o out/foto] [--verify]
//
// Pipeline (cada etapa é cronometrada):
//   1. lê o PNG                       5. extinção + QFZ(MST, persistência)  [-a != none]
//   2. monta o grafo G = (V, E, w)    6. LCA: Euler tour + sparse table
//   3. ordena as arestas              7. mapa de saliência Φ(H) via LCA
//   4. Kruskal + Union-Find => BPT    8. grava saliência e partições
// =============================================================================

// stb (Sean Barrett, domínio público): única biblioteca externa, só para ler/gravar PNG.
#define _CRT_SECURE_NO_WARNINGS
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "third_party/stb_image.h"
#include "third_party/stb_image_write.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#if defined(_MSC_VER)
#include <intrin.h>
#endif
#include <memory>
#include <numeric>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using std::string;
using std::vector;
using i32 = std::int32_t;

// ============================================================================
// 1. Grafo de adjacência de pixels G = (V, E, w)
// ============================================================================
// Lista de arestas (src, dst, w): é tudo que o Kruskal precisa, pois ele só
// percorre as arestas em ordem de peso. Cada aresta aparece uma vez: para cada
// pixel p, ligamos p à direita e abaixo (e às duas diagonais de baixo, se 8-viz.).
// Peso = distância euclidiana entre as cores (em cinza, é |I(p) - I(q)|).
struct Graph {
  int W = 0, H = 0;
  vector<i32> src, dst;
  vector<double> w;
  i32 n() const { return W * H; }
  size_t m() const { return src.size(); }
};

Graph build_graph(const vector<std::uint8_t>& px, int W, int H, int C, int adj) {
  Graph g;
  g.W = W;
  g.H = H;
  auto add = [&](i32 p, i32 q) {
    double s = 0;
    for (int c = 0; c < C; ++c) {
      const double d = double(px[size_t(p) * C + c]) - px[size_t(q) * C + c];
      s += d * d;
    }
    g.src.push_back(p);
    g.dst.push_back(q);
    g.w.push_back(std::sqrt(s));  // em cinza: sqrt(d²) = |d|, inteiro exato
  };
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      const i32 p = y * W + x;
      if (x + 1 < W) add(p, p + 1);                          // direita
      if (y + 1 < H) add(p, p + W);                          // baixo
      if (adj == 8 && y + 1 < H) {
        if (x + 1 < W) add(p, p + W + 1);                    // baixo-direita
        if (x > 0) add(p, p + W - 1);                        // baixo-esquerda
      }
    }
  return g;
}

// ============================================================================
// 2. Ordenação das arestas
// ============================================================================
// Counting sort O(m + K) se todos os pesos são inteiros de faixa pequena
// (imagem cinza: K = 256; persistência por área: K <= n). Senão, std::sort
// O(m log m). Empates resolvidos pelo índice: os dois métodos dão a mesma ordem.
vector<i32> sort_edges(const vector<double>& w, bool* used_counting = nullptr) {
  const size_t m = w.size();
  const double limit = std::max<double>(65536.0, 2.0 * m);
  bool integral = true;
  double maxw = 0;
  for (double v : w) {
    if (v < 0 || v != std::floor(v) || v > limit) { integral = false; break; }
    maxw = std::max(maxw, v);
  }
  vector<i32> order(m);
  if (integral) {
    vector<size_t> start(size_t(maxw) + 2, 0);
    for (double v : w) ++start[size_t(v) + 1];
    for (size_t k = 1; k < start.size(); ++k) start[k] += start[k - 1];
    for (size_t e = 0; e < m; ++e) order[start[size_t(w[e])]++] = i32(e);
  } else {
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(),
              [&](i32 a, i32 b) { return w[a] < w[b] || (w[a] == w[b] && a < b); });
  }
  if (used_counting) *used_counting = integral;
  return order;
}

// ============================================================================
// 3. Kruskal + Union-Find => Árvore de Partição Binária (BPTAO) + MST
// ============================================================================
// Folhas 0..n-1 = pixels; nós internos n..2n-2 = fusões; raiz = 2n-2.
// Cada nó interno nasce de UMA aresta da MST e tem altitude = peso dela
// (Teorema 4: a MST basta para representar a hierarquia QFZ).
// Como os nós nascem em ordem crescente de altitude, filho < pai: um "for"
// crescente percorre a árvore das folhas para a raiz, sem recursão.
struct Tree {
  i32 n = 0;
  vector<i32> parent, left, right, mst_edge;  // left/right/mst_edge indexados por (nó - n)
  vector<double> alt;
  i32 size() const { return 2 * n - 1; }
  i32 root() const { return 2 * n - 2; }
  i32 L(i32 v) const { return left[v - n]; }
  i32 R(i32 v) const { return right[v - n]; }
};

Tree build_bpt(i32 n, const vector<i32>& src, const vector<i32>& dst, const vector<double>& w,
               const vector<i32>& order) {
  Tree t;
  t.n = n;
  t.parent.assign(t.size(), -1);
  t.alt.assign(t.size(), 0.0);
  t.left.assign(n - 1, -1);
  t.right.assign(n - 1, -1);
  t.mst_edge.assign(n - 1, -1);

  // Union-Find: união por posto + compressão de caminho (path halving), O(α(n)).
  vector<i32> uf(n), top(n);  // top[raiz do UF] = nó da árvore que representa o conjunto
  vector<std::uint8_t> rank(n, 0);
  std::iota(uf.begin(), uf.end(), 0);
  std::iota(top.begin(), top.end(), 0);
  auto find = [&](i32 x) {
    while (uf[x] != x) x = uf[x] = uf[uf[x]];
    return x;
  };

  i32 next = n;
  for (i32 e : order) {
    if (next == t.size()) break;                 // MST completa (n-1 arestas)
    i32 a = find(src[e]), b = find(dst[e]);
    if (a == b) continue;                        // fecharia ciclo: fora da MST
    t.parent[top[a]] = t.parent[top[b]] = next;
    t.left[next - n] = top[a];
    t.right[next - n] = top[b];
    t.alt[next] = w[e];
    t.mst_edge[next - n] = e;
    if (rank[a] < rank[b]) std::swap(a, b);      // união por posto
    uf[b] = a;
    if (rank[a] == rank[b]) ++rank[a];
    top[a] = next++;
  }
  if (next != t.size()) throw std::runtime_error("grafo desconexo");
  return t;
}

// ============================================================================
// 4. Atributos, mínimos, extinção e persistência (watershed hierárquico, §8.1)
// ============================================================================
enum class Attr { None, Area, Dynamics, Volume };

// area(v)     = nº de pixels da região
// dynamics(v) = alt(pai) - menor altitude da sub-árvore  (profundidade)
// volume(v)   = area(v)·(alt(pai) - alt(v)) + volume dos filhos
// Na raiz, alt(pai) := alt(raiz).
vector<double> attribute(const Tree& t, Attr a) {
  vector<double> area(t.size(), 1.0), res(t.size(), 0.0), minalt(t.size(), INFINITY);
  for (i32 k = t.n; k < t.size(); ++k) {
    area[k] = area[t.L(k)] + area[t.R(k)];
    minalt[k] = std::min({t.alt[k], minalt[t.L(k)], minalt[t.R(k)]});
  }
  if (a == Attr::Area) return area;
  for (i32 k = t.n; k < t.size(); ++k) {
    const double up = t.parent[k] >= 0 ? t.alt[t.parent[k]] : t.alt[k];
    res[k] = a == Attr::Dynamics ? up - minalt[k]
                                 : area[k] * (up - t.alt[k]) + res[t.L(k)] + res[t.R(k)];
  }
  return res;
}

struct Extinction {
  vector<double> persistence;  // por nó interno: novo peso da aresta da MST
  i32 num_minima = 0;
};

Extinction extinction(const Tree& t, const vector<double>& A) {
  const i32 n = t.n, N = t.size();
  // Mínimo regional = nó "plano" (sub-árvore toda na mesma altitude) cujo pai é mais alto.
  vector<std::uint8_t> flat(N, 0), minimum(N, 0);
  for (i32 k = n; k < N; ++k) {
    auto ok = [&](i32 c) { return c < n || (flat[c] && t.alt[c] == t.alt[k]); };
    flat[k] = ok(t.L(k)) && ok(t.R(k));
  }
  for (i32 k = n; k < N; ++k)
    minimum[k] = flat[k] && (t.parent[k] < 0 || t.alt[t.parent[k]] > t.alt[k]);

  // Folhas -> raiz: cada nó herda o mínimo "dominante" dos filhos. Quando os dois
  // filhos têm mínimo, vence o de maior atributo (empate: mais fundo, depois menor
  // índice) e o mínimo do perdedor se extingue com valor = atributo do perdedor.
  Extinction r;
  vector<i32> dom(N, -1);
  vector<double> ext(N, 0.0);
  for (i32 k = n; k < N; ++k) {
    if (minimum[k]) { dom[k] = k; ++r.num_minima; continue; }
    const i32 a = t.L(k), b = t.R(k);
    if (dom[a] < 0 || dom[b] < 0) { dom[k] = std::max(dom[a], dom[b]); continue; }
    bool a_wins = A[a] != A[b] ? A[a] > A[b]
                : t.alt[dom[a]] != t.alt[dom[b]] ? t.alt[dom[a]] < t.alt[dom[b]]
                : dom[a] < dom[b];
    const i32 win = a_wins ? a : b, lose = a_wins ? b : a;
    ext[dom[lose]] = A[lose];
    dom[k] = dom[win];
  }
  ext[dom[t.root()]] = A[t.root()];  // o sobrevivente final recebe o atributo da raiz

  // Extinção de um nó = máxima dos mínimos da sub-árvore;
  // persistência = min(extinção dos dois filhos).
  r.persistence.assign(n - 1, 0.0);
  for (i32 k = n; k < N; ++k) {
    const double el = ext[t.L(k)], er = ext[t.R(k)];
    if (!minimum[k]) ext[k] = std::max(el, er);
    r.persistence[k - n] = std::min(el, er);
  }
  return r;
}

// floor(log2(x)) em O(1), para x > 0 (instrução de hardware em g++/clang e no MSVC).
inline int floor_log2(unsigned x) {
#if defined(_MSC_VER)
  unsigned long i;
  _BitScanReverse(&i, x);
  return int(i);
#else
  return 31 - __builtin_clz(x);
#endif
}

// ============================================================================
// 5. LCA em O(1): Euler tour + sparse table (Bender & Farach-Colton)
// ============================================================================
// O tour registra cada nó ao entrar e ao voltar de cada filho (2N-1 posições).
// LCA(u,v) = nó de menor profundidade entre as 1ªs ocorrências de u e v.
// A sparse table guarda o mínimo de cada janela de tamanho 2^j; uma consulta
// cobre o intervalo com duas janelas sobrepostas => O(1).
// Pré-processamento O(N log N). DFS iterativa: a árvore pode ter altura O(n).
struct LCA {
  vector<i32> first, depth;
  vector<vector<i32>> table;  // table[0] = o próprio Euler tour

  explicit LCA(const Tree& t) : first(t.size()), depth(t.size(), 0) {
    for (i32 k = t.root(); k >= t.n; --k) depth[t.L(k)] = depth[t.R(k)] = depth[k] + 1;
    vector<i32> tour;
    tour.reserve(2 * size_t(t.size()));
    vector<std::pair<i32, int>> stack{{t.root(), 0}};  // (nó, próximo filho a visitar)
    first[t.root()] = 0;
    tour.push_back(t.root());
    while (!stack.empty()) {
      auto [v, s] = stack.back();
      if (v < t.n || s == 2) {
        stack.pop_back();
        if (!stack.empty()) tour.push_back(stack.back().first);  // volta ao pai
        continue;
      }
      stack.back().second = s + 1;
      const i32 c = s == 0 ? t.L(v) : t.R(v);
      first[c] = i32(tour.size());
      tour.push_back(c);
      stack.push_back({c, 0});
    }
    const size_t len = tour.size();
    table.push_back(std::move(tour));
    for (size_t j = 1; (size_t(1) << j) <= len; ++j) {
      const vector<i32>& prev = table[j - 1];
      vector<i32> cur(len - (size_t(1) << j) + 1);
      for (size_t i = 0; i < cur.size(); ++i) cur[i] = min(prev[i], prev[i + (size_t(1) << (j - 1))]);
      table.push_back(std::move(cur));
    }
  }
  i32 min(i32 a, i32 b) const { return depth[a] <= depth[b] ? a : b; }
  i32 query(i32 u, i32 v) const {
    i32 l = first[u], r = first[v];
    if (l > r) std::swap(l, r);
    const int j = floor_log2(unsigned(r - l + 1));
    return min(table[j][l], table[j][r - (1 << j) + 1]);
  }
  size_t bytes() const {
    size_t b = 8 * first.size();
    for (const auto& lv : table) b += 4 * lv.size();
    return b;
  }
};

// Φ_G(H)({x,y}) = altitude do LCA(x, y) na árvore da hierarquia (Algoritmo 1).
vector<double> saliency(const vector<i32>& src, const vector<i32>& dst, const Tree& t, const LCA& lca) {
  vector<double> s(src.size());
  for (size_t e = 0; e < s.size(); ++e) s[e] = t.alt[lca.query(src[e], dst[e])];
  return s;
}

// ============================================================================
// 6. Saídas: mapa de saliência (grade de Khalimsky) e partições
// ============================================================================
// Grade (2W-1)x(2H-1) como na Fig. 5 do artigo: pixels = 0, lados = saliência
// da aresta, cantos = máximo dos lados. Normalização logarítmica para 0..255.
void save_saliency(const string& path, const Graph& g, const vector<double>& sal) {
  const int KW = 2 * g.W - 1, KH = 2 * g.H - 1;
  vector<double> k(size_t(KW) * KH, 0.0);
  auto at = [&](int y, int x) -> double& { return k[size_t(y) * KW + x]; };
  for (size_t e = 0; e < g.m(); ++e) {
    const int x1 = g.src[e] % g.W, y1 = g.src[e] / g.W, x2 = g.dst[e] % g.W, y2 = g.dst[e] / g.W;
    if (y1 == y2) at(2 * y1, 2 * x1 + 1) = sal[e];
    else if (x1 == x2) at(2 * y1 + 1, 2 * x1) = sal[e];
    else at(2 * y1 + 1, 2 * std::min(x1, x2) + 1) = std::max(at(2 * y1 + 1, 2 * std::min(x1, x2) + 1), sal[e]);
  }
  for (int y = 1; y < KH; y += 2)
    for (int x = 1; x < KW; x += 2)
      at(y, x) = std::max({at(y, x), at(y - 1, x), at(y + 1, x), at(y, x - 1), at(y, x + 1)});
  const double top = std::log1p(*std::max_element(k.begin(), k.end()));
  vector<std::uint8_t> out(k.size());
  for (size_t i = 0; i < k.size(); ++i) out[i] = std::uint8_t(top > 0 ? std::lround(255 * std::log1p(k[i]) / top) : 0);
  stbi_write_png(path.c_str(), KW, KH, 1, out.data(), KW);
}

// Corte da hierarquia: funde todo nó interno de índice < limit. Como os nós
// estão em ordem de altitude, isso cobre os dois jeitos de escolher a escala:
//   k regiões  -> limit = n + (n - k)
//   nível λ    -> limit = 1º nó com altitude >= λ (funde arestas com peso < λ)
// Devolve o rótulo de cada pixel (0..regiões-1). Um percurso raiz->folhas, O(n).
vector<i32> cut(const Tree& t, i32 limit, i32* regions) {
  vector<i32> rep(t.size()), id(t.size(), -1), label(t.n);
  for (i32 v = t.size() - 1; v >= 0; --v) {
    const i32 p = t.parent[v];
    rep[v] = (p >= 0 && p < limit) ? rep[p] : v;
  }
  i32 count = 0;
  for (i32 x = 0; x < t.n; ++x) {
    if (id[rep[x]] < 0) id[rep[x]] = count++;
    label[x] = id[rep[x]];
  }
  *regions = count;
  return label;
}
i32 limit_for_k(const Tree& t, i32 k) { return t.n + (t.n - std::clamp(k, 1, t.n)); }
i32 limit_for_lambda(const Tree& t, double lambda) {
  return i32(std::lower_bound(t.alt.begin() + t.n, t.alt.end(), lambda) - t.alt.begin());
}

// Pinta cada região com a sua cor média.
void save_partition(const string& path, const vector<std::uint8_t>& px, int W, int H, int C,
                    const vector<i32>& label, i32 regions) {
  vector<double> sum(size_t(regions) * C, 0.0), cnt(regions, 0.0);
  for (size_t x = 0; x < label.size(); ++x) {
    cnt[label[x]] += 1;
    for (int c = 0; c < C; ++c) sum[size_t(label[x]) * C + c] += px[x * C + c];
  }
  vector<std::uint8_t> out(px.size());
  for (size_t x = 0; x < label.size(); ++x)
    for (int c = 0; c < C; ++c) out[x * C + c] = std::uint8_t(std::lround(sum[size_t(label[x]) * C + c] / cnt[label[x]]));
  stbi_write_png(path.c_str(), W, H, C, out.data(), W * C);
}

// ============================================================================
// 7. Verificação dos teoremas (--verify)
// ============================================================================
bool verify(const Graph& g, const Tree& t0, const Tree& h, const LCA& lca, const vector<double>& sal,
            bool watershed, i32 num_minima) {
  bool all = true;
  auto report = [&](bool ok, const string& what, const string& detail) {
    all &= ok;
    std::cout << "  [" << (ok ? " OK " : "FALHOU") << "] " << what << " — " << detail << '\n';
  };
  auto diff = [](const vector<double>& a, const vector<double>& b) {
    size_t d = 0;
    for (size_t i = 0; i < a.size(); ++i) d += a[i] != b[i];
    return d;
  };
  const i32 n = g.n();
  std::cout << "\n=== Verificação ===\n";

  // V1: LCA O(1) == LCA ingênuo (subindo pelos pais).
  std::mt19937 rng(12345);
  std::uniform_int_distribution<i32> pick(0, h.size() - 1);
  int bad = 0;
  for (int i = 0; i < 20000; ++i) {
    i32 u = pick(rng), v = pick(rng), q = lca.query(u, v);
    while (lca.depth[u] > lca.depth[v]) u = h.parent[u];
    while (lca.depth[v] > lca.depth[u]) v = h.parent[v];
    while (u != v) u = h.parent[u], v = h.parent[v];
    bad += q != u;
  }
  report(bad == 0, "V1 LCA Euler + sparse table", std::to_string(bad) + " erros em 20000 pares");

  // Ψ(w) = saliência da QFZ de w.
  const LCA lca0(t0);
  const vector<double> psi = saliency(g.src, g.dst, t0, lca0);
  size_t v2 = 0, v3 = 0;
  for (size_t e = 0; e < g.m(); ++e) v2 += psi[e] > g.w[e];
  for (i32 e : t0.mst_edge) v3 += psi[e] != g.w[e];
  report(v2 == 0, "V2 Lema 5: Ψ(w) <= w", std::to_string(v2) + " arestas violam");
  report(v3 == 0, "V3 Prop. 11: Ψ(w) = w na MST", std::to_string(v3) + " arestas violam");

  // V4: Teorema 4 — a QFZ da MST é a mesma QFZ do grafo inteiro.
  vector<i32> ms, md;
  vector<double> mw;
  for (i32 e : t0.mst_edge) ms.push_back(g.src[e]), md.push_back(g.dst[e]), mw.push_back(g.w[e]);
  const Tree tm = build_bpt(n, ms, md, mw, sort_edges(mw));
  const size_t v4 = diff(saliency(g.src, g.dst, tm, LCA(tm)), psi);
  report(v4 == 0, "V4 Teorema 4: QFZ(MST) = QFZ(G)", std::to_string(v4) + " arestas diferentes");

  // V5: Teorema 1 — reconstruir a hierarquia a partir da saliência devolve a mesma saliência.
  const Tree ts = build_bpt(n, g.src, g.dst, sal, sort_edges(sal));
  const size_t v5 = diff(saliency(g.src, g.dst, ts, LCA(ts)), sal);
  report(v5 == 0, "V5 Teorema 1: Φ(QFZ(Φ(H))) = Φ(H)", std::to_string(v5) + " arestas diferentes");

  // V6: watershed — no nível 0+ há exatamente uma região por mínimo.
  if (watershed) {
    i32 regions = 0;
    cut(h, limit_for_lambda(h, 1e-300), &regions);
    report(regions == num_minima, "V6 regiões em λ=0+ = mínimos",
           std::to_string(regions) + " vs " + std::to_string(num_minima));
  }
  return all;
}

// ============================================================================
// 8. Linha de comando e pipeline
// ============================================================================
struct Config {
  string input, prefix;
  bool gray = false, verify = false;
  int adj = 4;
  Attr attr = Attr::Area;
  vector<i32> regions;
  vector<double> lambdas;
};

const char* USAGE =
    "Uso: qfz_seg -i entrada.png [opções]\n"
    "  -i PATH                 imagem de entrada (obrigatório)\n"
    "  -o PREFIXO              prefixo das saídas            [out/<nome>]\n"
    "  -t rgb|gray             cor ou tons de cinza          [rgb]\n"
    "  -n 4|8                  vizinhança                    [4]\n"
    "  -a area|dynamics|volume|none  critério de extinção    [area]\n"
    "  -r K1,K2,...            partições com K regiões       [10,50,200]\n"
    "  -l L1,L2,...            partições no nível λ (funde arestas com saliência < λ)\n"
    "  --verify                confere Teoremas 1 e 4, Lema 5, Prop. 11 e o LCA\n";

template <class T>
vector<T> parse_list(const string& s) {
  vector<T> out;
  std::stringstream ss(s);
  for (string item; std::getline(ss, item, ',');)
    if (!item.empty()) out.push_back(T(std::stod(item)));
  return out;
}

Config parse(int argc, char** argv) {
  Config c;
  for (int i = 1; i < argc; ++i) {
    const string a = argv[i];
    auto val = [&]() -> string {
      if (i + 1 >= argc) throw std::invalid_argument(a + " precisa de um valor");
      return argv[++i];
    };
    if (a == "-i") c.input = val();
    else if (a == "-o") c.prefix = val();
    else if (a == "-t") c.gray = val() == "gray";
    else if (a == "-n") c.adj = std::stoi(val());
    else if (a == "-r") c.regions = parse_list<i32>(val());
    else if (a == "-l") c.lambdas = parse_list<double>(val());
    else if (a == "--verify") c.verify = true;
    else if (a == "-a") {
      const string v = val();
      c.attr = v == "none" ? Attr::None : v == "dynamics" ? Attr::Dynamics : v == "volume" ? Attr::Volume
             : v == "area" ? Attr::Area : throw std::invalid_argument("critério inválido: " + v);
    } else throw std::invalid_argument("opção desconhecida: " + a);
  }
  if (c.input.empty()) throw std::invalid_argument("informe a imagem com -i");
  if (c.adj != 4 && c.adj != 8) throw std::invalid_argument("-n deve ser 4 ou 8");
  if (c.regions.empty() && c.lambdas.empty()) c.regions = {10, 50, 200};
  if (c.prefix.empty()) c.prefix = (std::filesystem::path("out") / std::filesystem::path(c.input).stem()).string();
  return c;
}

int run(const Config& cfg) {
  vector<std::pair<string, double>> times;
  auto timed = [&](const string& name, auto&& f) {
    const auto t0 = std::chrono::steady_clock::now();
    f();
    times.emplace_back(name, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
  };

  // 1. Imagem (stb converte RGB -> cinza com Y ≈ 0,299R + 0,587G + 0,114B).
  int W = 0, H = 0, C = cfg.gray ? 1 : 3, orig = 0;
  vector<std::uint8_t> px;
  timed("1. leitura da imagem", [&] {
    std::uint8_t* raw = stbi_load(cfg.input.c_str(), &W, &H, &orig, C);
    if (!raw) throw std::runtime_error("não consegui ler " + cfg.input + ": " + stbi_failure_reason());
    px.assign(raw, raw + size_t(W) * H * C);
    stbi_image_free(raw);
  });
  if (size_t(W) * H < 2) throw std::runtime_error("a imagem precisa ter ao menos 2 pixels");
  const auto dir = std::filesystem::path(cfg.prefix).parent_path();
  if (!dir.empty()) std::filesystem::create_directories(dir);

  // 2-4. Grafo, ordenação, Kruskal.
  Graph g;
  vector<i32> order;
  bool counting = false;
  Tree t0;
  timed("2. grafo G=(V,E,w)", [&] { g = build_graph(px, W, H, C, cfg.adj); });
  timed("3. ordenacao das arestas", [&] { order = sort_edges(g.w, &counting); });
  timed("4. Kruskal + Union-Find (BPT/MST)", [&] { t0 = build_bpt(g.n(), g.src, g.dst, g.w, order); });

  // 5. Watershed hierárquico: novos pesos nas arestas da MST e nova QFZ.
  const bool watershed = cfg.attr != Attr::None;
  Tree ws;
  i32 num_minima = 0;
  if (watershed) {
    Extinction ex;
    timed("5a. atributo + extincao", [&] { ex = extinction(t0, attribute(t0, cfg.attr)); });
    num_minima = ex.num_minima;
    timed("5b. QFZ(MST, persistencia)", [&] {
      vector<i32> ms(g.n() - 1), md(g.n() - 1);
      for (i32 k = 0; k < g.n() - 1; ++k) ms[k] = g.src[t0.mst_edge[k]], md[k] = g.dst[t0.mst_edge[k]];
      ws = build_bpt(g.n(), ms, md, ex.persistence, sort_edges(ex.persistence));
    });
  }
  const Tree& h = watershed ? ws : t0;

  // 6-7. LCA e saliência.
  std::unique_ptr<LCA> lca;
  vector<double> sal;
  timed("6. LCA (Euler tour + sparse table)", [&] { lca = std::make_unique<LCA>(h); });
  timed("7. mapa de saliencia", [&] { sal = saliency(g.src, g.dst, h, *lca); });

  // 8. Saídas.
  vector<std::pair<string, i32>> parts;
  timed("8. gravacao das imagens", [&] {
    save_saliency(cfg.prefix + "_saliency.png", g, sal);
    auto emit = [&](const string& tag, i32 limit) {
      i32 regions = 0;
      const vector<i32> label = cut(h, limit, &regions);
      save_partition(cfg.prefix + "_" + tag + ".png", px, W, H, C, label, regions);
      parts.emplace_back(tag, regions);
    };
    for (i32 k : cfg.regions) emit("k" + std::to_string(k), limit_for_k(h, k));
    for (double l : cfg.lambdas) {
      std::ostringstream tag;
      tag << "t" << l;
      emit(tag.str(), limit_for_lambda(h, l));
    }
  });

  // Relatório.
  double mst = 0;
  size_t qfz = size_t(t0.n);
  for (i32 k = t0.n; k < t0.size(); ++k) {
    mst += t0.alt[k];
    qfz += t0.parent[k] < 0 || t0.alt[t0.parent[k]] != t0.alt[k];
  }
  const char* names[] = {"none", "area", "dynamics", "volume"};
  std::cout << "=== qfz_seg ===\n"
            << "  imagem          : " << cfg.input << " (" << W << "x" << H << ", " << (cfg.gray ? "cinza" : "RGB") << ")\n"
            << "  grafo           : " << g.n() << " vertices, " << g.m() << " arestas, " << cfg.adj << "-vizinhanca\n"
            << "  ordenacao       : " << (counting ? "counting sort" : "std::sort") << "\n"
            << "  peso da MST     : " << std::setprecision(10) << mst << "\n"
            << "  regioes da QFZ  : " << qfz << "\n"
            << "  criterio        : " << names[int(cfg.attr)] << "\n";
  if (watershed) std::cout << "  minimos         : " << num_minima << "\n";
  std::cout << "  LCA             : " << lca->table[0].size() << " posicoes, " << lca->table.size() << " niveis, "
            << std::fixed << std::setprecision(1) << lca->bytes() / 1048576.0 << " MB\n";
  for (const auto& [tag, r] : parts) std::cout << "  particao " << std::left << std::setw(7) << tag << ": " << r << " regioes\n";

  bool ok = true;
  if (cfg.verify) ok = verify(g, t0, h, *lca, sal, watershed, num_minima);

  double total = 0;
  std::cout << "\n=== Tempo por etapa (ms) ===\n" << std::fixed << std::setprecision(3);
  for (const auto& [name, ms] : times) {
    std::cout << "  " << std::left << std::setw(38) << name << std::right << std::setw(10) << ms << "\n";
    total += ms;
  }
  std::cout << "  " << std::left << std::setw(38) << "TOTAL" << std::right << std::setw(10) << total << "\n";
  return ok ? 0 : 2;
}

int main(int argc, char** argv) {
  try {
    if (argc < 2 || string(argv[1]) == "-h" || string(argv[1]) == "--help") {
      std::cout << USAGE;
      return 0;
    }
    return run(parse(argc, argv));
  } catch (const std::exception& e) {
    std::cerr << "Erro: " << e.what() << "\n\n" << USAGE;
    return 1;
  }
}

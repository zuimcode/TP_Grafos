// =============================================================================
//  ift.cpp  --  Segmentação de imagens pela Image Foresting Transform (IFT)
//
//  Artigo base:
//    A. X. Falcão, J. Stolfi, R. A. Lotufo. "The Image Foresting Transform:
//    Theory, Algorithms, and Applications". IEEE TPAMI 26(1):19-29, 2004.
//
//  Trabalho de Teoria de Grafos e Computabilidade -- PUC Minas -- 2026/2
// =============================================================================
//
//  LEIA ISTO ANTES DO CÓDIGO: A IDEIA EM 5 PASSOS
//  ----------------------------------------------
//  1. A imagem vira um GRAFO:
//       - cada pixel é um VÉRTICE;
//       - cada pixel tem ARCOS para os vizinhos (4-vizinhança ou 8-vizinhança);
//       - cada arco (s,t) tem um PESO w(s,t) = "o quanto s e t são diferentes".
//         Peso pequeno = pixels parecidos. Peso grande = provável borda.
//
//  2. O usuário escolhe SEMENTES: alguns pixels marcados com um rótulo
//     (ex.: rótulo 1 = objeto, rótulo 2 = fundo). Por isso a IFT é um método
//     SUPERVISIONADO (ao contrário de Felzenszwalb e de Cousty et al.).
//
//  3. Rodamos um DIJKSTRA COM VÁRIAS ORIGENS: todas as sementes começam com
//     custo 0 ao mesmo tempo. Cada pixel é "conquistado" pela semente que
//     chega até ele pelo caminho de MENOR CUSTO e herda o rótulo dela.
//
//  4. O custo de um caminho NÃO precisa ser a soma dos pesos. O artigo aceita
//     outras funções de custo de caminho. Implementamos duas:
//       f_soma (Eq. 1 do artigo):  custo = SOMA dos pesos      (Dijkstra clássico)
//       f_max  (Eq. 2 do artigo):  custo = MAIOR peso do caminho ("maior degrau")
//     Para segmentação usamos f_max: um pixel só fica do lado de uma semente
//     se existir um caminho até ela que NÃO atravessa nenhuma borda forte.
//
//  5. O resultado é uma FLORESTA DE CAMINHOS ÓTIMOS: uma árvore por semente
//     vencedora. Cada árvore é uma região da segmentação.
//
//  Para cada pixel t, o algoritmo devolve exatamente o que o artigo define:
//       P(t) = predecessor de t no caminho ótimo (-1 se t é raiz)
//       C(t) = custo do caminho ótimo que chega em t
//       L(t) = rótulo da semente (raiz) que conquistou t  -> É A SEGMENTAÇÃO
//
//  COMPILAR
//    Visual Studio (Developer Prompt):
//        cl /O2 /std:c++17 /EHsc /utf-8 ift.cpp /Fe:ift.exe
//    g++ (Linux, Mac, MinGW):
//        g++ -O2 -std=c++17 ift.cpp -o ift
//
//  USAR
//    ift <imagem> <sementes.txt> <prefixo_saida> [opções]
//
//    opções:
//      --cinza          converte a imagem para tons de cinza (compara cinza x cor)
//      --adj 4|8        vizinhança (padrão: 8)
//      --custo max|soma função de custo de caminho (padrão: max)
//      --sigma S        suavização gaussiana antes dos pesos (padrão: 0.8; 0 desliga)
//      --beta B         grafo DIRECIONADO com pesos assimétricos, -1 < B < 1
//                       (padrão: 0 = não direcionado; ver função peso())
//      --verificar      confere se a floresta calculada é realmente ótima
//      --comparar-msf   compara os custos da IFT (f_max) com a floresta geradora
//                       mínima do Kruskal (liga a IFT aos outros dois artigos)
//
//    arquivo de sementes (uma por linha, '#' começa comentário):
//      x y rotulo               -> uma semente num pixel
//      x1 y1 x2 y2 rotulo       -> um traço (linha reta) de sementes
//    Rótulos são inteiros >= 1 (0 significa "não conquistado").
//
//    saídas:
//      <prefixo>_rotulos.png    cada região pintada com a cor do seu rótulo
//      <prefixo>_contorno.png   imagem original com as bordas das regiões em vermelho
//      <prefixo>_custo.png      mapa de custo C(t): escuro = barato, claro = caro
// =============================================================================

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <queue>
#include <sstream>
#include <string>
#include <vector>

// Biblioteca stb (domínio público, só cabeçalho) para ler PNG/JPG/BMP/PPM
// e gravar PNG. Não faz parte do algoritmo, só da entrada e saída.
#define STB_IMAGE_IMPLEMENTATION
#include "third_party/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "third_party/stb_image_write.h"

using namespace std;

// O artigo assume que o conjunto de custos tem um elemento máximo "+infinito".
// É o custo inicial de todo pixel que não é semente.
const double INF = numeric_limits<double>::infinity();

// =============================================================================
//  PARTE 1: A IMAGEM
// =============================================================================
// Guardamos a imagem como um vetor de floats. O pixel (x,y) tem índice
// p = y*W + x. Esse índice p É O NÚMERO DO VÉRTICE no grafo.
struct Imagem {
    int W = 0, H = 0;  // largura e altura
    int C = 0;         // se c for 1, a imagem é preta e branca (vai de 0 a 255) e se c for 3, a imagem é colorida (R,G,B)
    vector<float> v;   // valor do canal c do pixel p fica em v[p*C + c]

    float at(int p, int c) const { return v[(size_t)p * C + c]; } 

    // Luminância (brilho) do pixel, usada no grafo direcionado.
    // Fórmula padrão ITU-R BT.601 para converter RGB em cinza.
    float luminancia(int p) const {
        if (C == 1) return at(p, 0);
        return 0.299f * at(p, 0) + 0.587f * at(p, 1) + 0.114f * at(p, 2);
    }
};

// Lê a imagem do disco. Se forcarCinza = true, converte para 1 canal.
// Isso permite rodar O MESMO método em cinza e em cor, como o enunciado pede.
Imagem carregarImagem(const string& arquivo, bool forcarCinza) {
    int W, H, canaisOriginais;
    // Pedimos sempre 3 canais (RGB); se a imagem for cinza, a stb replica.
    unsigned char* dados = stbi_load(arquivo.c_str(), &W, &H, &canaisOriginais, 3);
    if (!dados) {
        cerr << "Erro: nao consegui abrir a imagem '" << arquivo << "'\n";
        exit(1);
    }
    Imagem im;
    im.W = W;
    im.H = H;
    // A imagem é tratada como cinza se: o usuário pediu (--cinza), o arquivo
    // só tem 1 canal, ou todos os pixels têm R = G = B (cinza salvo como RGB).
    bool rgbIguais = true;
    for (int p = 0; p < W * H && rgbIguais; p++)
        rgbIguais = dados[3 * p] == dados[3 * p + 1] && dados[3 * p] == dados[3 * p + 2];
    bool cinza = forcarCinza || canaisOriginais <= 2 || rgbIguais;
    im.C = cinza ? 1 : 3;
    im.v.resize((size_t)W * H * im.C);
    for (int p = 0; p < W * H; p++) {
        float r = dados[3 * p], g = dados[3 * p + 1], b = dados[3 * p + 2];
        if (cinza) {
            im.v[p] = 0.299f * r + 0.587f * g + 0.114f * b;
        } else {
            im.v[3 * p] = r;
            im.v[3 * p + 1] = g;
            im.v[3 * p + 2] = b;
        }
    }
    stbi_image_free(dados);
    return im;
}

// Suavização gaussiana (filtro separável: horizontal e depois vertical).
// Por que suavizar? Ruído de 1 pixel cria arcos de peso alto "falsos" no
// meio das regiões. Felzenszwalb usa sigma = 0.8 pelo mesmo motivo; usamos o
// mesmo valor para que a comparação entre os 3 métodos seja justa.
void suavizar(Imagem& im, double sigma) {
    if (sigma <= 0) return;
    int r = (int)ceil(4 * sigma);  // raio do filtro: 4 desvios-padrão
    vector<double> k(2 * r + 1);
    double soma = 0;
    for (int i = -r; i <= r; i++) {
        k[i + r] = exp(-(i * i) / (2 * sigma * sigma));
        soma += k[i + r];
    }
    for (double& x : k) x /= soma;  // normaliza: pesos do filtro somam 1

    auto limitar = [](int a, int lo, int hi) { return a < lo ? lo : (a > hi ? hi : a); };
    vector<float> tmp(im.v.size());
    // Passada horizontal: im.v -> tmp
    for (int y = 0; y < im.H; y++)
        for (int x = 0; x < im.W; x++)
            for (int c = 0; c < im.C; c++) {
                double acc = 0;
                for (int i = -r; i <= r; i++) {
                    int xx = limitar(x + i, 0, im.W - 1);
                    acc += k[i + r] * im.v[((size_t)y * im.W + xx) * im.C + c];
                }
                tmp[((size_t)y * im.W + x) * im.C + c] = (float)acc;
            }
    // Passada vertical: tmp -> im.v
    for (int y = 0; y < im.H; y++)
        for (int x = 0; x < im.W; x++)
            for (int c = 0; c < im.C; c++) {
                double acc = 0;
                for (int i = -r; i <= r; i++) {
                    int yy = limitar(y + i, 0, im.H - 1);
                    acc += k[i + r] * tmp[((size_t)yy * im.W + x) * im.C + c];
                }
                im.v[((size_t)y * im.W + x) * im.C + c] = (float)acc;
            }
}

// =============================================================================
//  PARTE 2: O GRAFO
// =============================================================================
// O grafo é IMPLÍCITO: não guardamos lista de adjacência. Os vizinhos de um
// pixel são calculados na hora a partir de (x,y). Isso economiza memória
// (uma imagem de 1000x1000 com 8-vizinhança teria 8 milhões de arcos).
//
// No artigo, isso é a "relação de adjacência A" (Seção 3): um par (s,t)
// está em A se t é vizinho de s. O artigo trata a imagem como um GRAFO
// DIRECIONADO desde o início, e A não precisa ser simétrica.
struct Grafo {
    const Imagem& im;
    vector<int> dx, dy;  // deslocamentos dos vizinhos
    double beta;         // 0 = pesos simétricos (grafo "não direcionado")

    Grafo(const Imagem& imagem, int adjacencia, double b) : im(imagem), beta(b) {
        if (adjacencia == 4) {
            // 4-vizinhança: direita, esquerda, baixo, cima (Fig. 1a do artigo)
            dx = {1, -1, 0, 0};
            dy = {0, 0, 1, -1};
        } else {
            // 8-vizinhança: inclui as diagonais (Fig. 1b do artigo)
            dx = {1, -1, 0, 0, 1, 1, -1, -1};
            dy = {0, 0, 1, -1, 1, -1, 1, -1};
        }
    }

    int numVertices() const { return im.W * im.H; }

    // Chama a função 'visitar(t)' para cada vizinho t do pixel s.
    template <class F>
    void paraCadaVizinho(int s, F visitar) const {
        int x = s % im.W, y = s / im.W;
        for (size_t k = 0; k < dx.size(); k++) {
            int nx = x + dx[k], ny = y + dy[k];
            if (nx >= 0 && nx < im.W && ny >= 0 && ny < im.H) visitar(ny * im.W + nx);
        }
    }

    // PESO DO ARCO s -> t
    // -------------------
    // Caso NÃO direcionado (beta = 0):
    //   w(s,t) = distância euclidiana entre os valores dos pixels.
    //     cinza: w = |I(s) - I(t)|
    //     cor:   w = sqrt((R_s-R_t)^2 + (G_s-G_t)^2 + (B_s-B_t)^2)
    //   Aqui w(s,t) = w(t,s), então o grafo é, na prática, não direcionado.
    //   É o mesmo peso usado por Felzenszwalb e por Cousty et al.
    //
    // Caso DIRECIONADO (beta != 0):
    //   o peso passa a depender do SENTIDO do arco:
    //     descendo (claro -> escuro): w = d * (1 + beta)
    //     subindo  (escuro -> claro): w = d * (1 - beta)
    //   Com beta > 0, ENTRAR numa região escura fica mais caro do que SAIR dela.
    //   Isso protege objetos escuros de serem "invadidos" pela semente do fundo
    //   em bordas fracas. Com beta < 0, a preferência inverte (objetos claros).
    //   Agora w(s,t) != w(t,s): o grafo é DIRECIONADO de verdade.
    //   A IFT continua correta, porque os pesos continuam fixos e >= 0
    //   (f_max e f_soma seguem "monotônicas incrementais", Seção 4.2).
    double peso(int s, int t) const {
        double d2 = 0;
        for (int c = 0; c < im.C; c++) {
            double diff = im.at(s, c) - im.at(t, c);
            d2 += diff * diff;
        }
        double d = sqrt(d2);
        if (beta == 0) return d;
        if (im.luminancia(t) < im.luminancia(s)) return d * (1 + beta);  // descendo
        return d * (1 - beta);                                           // subindo
    }
};

// =============================================================================
//  PARTE 3: AS SEMENTES
// =============================================================================
struct Semente {
    int p;       // índice do pixel (vértice)
    int rotulo;  // rótulo (>= 1)
};

// Lê o arquivo de sementes. Aceita pontos ("x y rotulo") e traços
// ("x1 y1 x2 y2 rotulo"). Traços ajudam muito: uma única semente por objeto
// é frágil, um risco atravessando o objeto é bem mais robusto.
vector<Semente> lerSementes(const string& arquivo, int W, int H) {
    ifstream in(arquivo);
    if (!in) {
        cerr << "Erro: nao consegui abrir o arquivo de sementes '" << arquivo << "'\n";
        exit(1);
    }
    vector<Semente> S;
    string linha;
    int numLinha = 0;
    auto adicionar = [&](int x, int y, int r) {
        if (x >= 0 && x < W && y >= 0 && y < H) S.push_back({y * W + x, r});
    };
    while (getline(in, linha)) {
        numLinha++;
        size_t cerquilha = linha.find('#');
        if (cerquilha != string::npos) linha = linha.substr(0, cerquilha);
        istringstream ss(linha);
        vector<int> nums;
        int a;
        while (ss >> a) nums.push_back(a);
        if (nums.empty()) continue;
        if (nums.size() == 3 && nums[2] >= 1) {
            adicionar(nums[0], nums[1], nums[2]);
        } else if (nums.size() == 5 && nums[4] >= 1) {
            // Traço de (x1,y1) até (x2,y2): algoritmo de Bresenham
            int x1 = nums[0], y1 = nums[1], x2 = nums[2], y2 = nums[3], r = nums[4];
            int ddx = abs(x2 - x1), sx = x1 < x2 ? 1 : -1;
            int ddy = -abs(y2 - y1), sy = y1 < y2 ? 1 : -1;
            int err = ddx + ddy;
            while (true) {
                adicionar(x1, y1, r);
                if (x1 == x2 && y1 == y2) break;
                int e2 = 2 * err;
                if (e2 >= ddy) { err += ddy; x1 += sx; }
                if (e2 <= ddx) { err += ddx; y1 += sy; }
            }
        } else {
            cerr << "Aviso: linha " << numLinha << " do arquivo de sementes ignorada\n";
        }
    }
    if (S.empty()) {
        cerr << "Erro: nenhuma semente valida dentro da imagem\n";
        exit(1);
    }
    return S;
}

// =============================================================================
//  PARTE 4: A IFT (o coração do trabalho)
// =============================================================================
enum class FuncaoCusto { MAX, SOMA };

// Estende o custo de um caminho que termina em s pelo arco (s,t).
// É o operador "⊙" da Seção 4.2 do artigo: f(π·<s,t>) = f(π) ⊙ (s,t).
//   f_max : max(C(s), w(s,t))   -> o "maior degrau" do caminho
//   f_soma: C(s) + w(s,t)       -> Dijkstra clássico
// As duas são "monotônicas incrementais" (MI): (M1) não diminuem se C(s)
// aumenta e (M2) estender um caminho nunca o deixa mais barato.
// É isso que garante que o Dijkstra (guloso) acerta.
inline double estender(FuncaoCusto f, double custoS, double w) {
    return f == FuncaoCusto::MAX ? max(custoS, w) : custoS + w;
}

struct ResultadoIFT {
    vector<int> P;      // predecessor (floresta)
    vector<double> C;   // custo do caminho ótimo
    vector<int> L;      // rótulo (segmentação)
};

// Item da fila de prioridade. 'ordem' é um contador de inserção usado para
// DESEMPATE FIFO (Seção 5 do artigo): entre dois pixels de mesmo custo, sai
// primeiro quem entrou primeiro. Assim, regiões "empatadas" (platôs) são
// divididas de forma mais equilibrada entre as sementes.
struct ItemFila {
    double custo;
    long long ordem;
    int p;
};
struct MenorPrimeiro {
    // priority_queue do C++ é de máximo; invertemos para virar de mínimo.
    bool operator()(const ItemFila& a, const ItemFila& b) const {
        if (a.custo != b.custo) return a.custo > b.custo;
        return a.ordem > b.ordem;
    }
};

// Algoritmo 2 do artigo (versão otimizada do Dijkstra para a IFT).
//
// Complexidade: cada pixel sai da fila uma vez (O(n) remoções) e cada arco é
// examinado uma vez (O(m) relaxamentos). Com heap binário: O((n + m) log n).
// Numa imagem, m <= 8n, então é O(n log n): quase linear.
// (Com custos inteiros dá para usar a fila de baldes de Dial e chegar em
//  O(n + m + K), Seção 4.5 do artigo. Mantivemos o heap por clareza.)
ResultadoIFT ift(const Grafo& g, const vector<Semente>& sementes, FuncaoCusto f) {
    int n = g.numVertices();
    ResultadoIFT R;

    // ---------------------------------------------------------------------
    // PASSO 1 (inicialização)
    //   Para todo pixel t: P(t) = nil, C(t) = +infinito, L(t) = 0.
    //   Para toda semente: C(t) = 0 (custo do caminho trivial <t>),
    //   L(t) = rótulo dela; a semente entra na fila.
    //   No artigo, isso é a função de custo "restrita às sementes" f^S
    //   (Seção 3.2): caminhos que não começam numa semente custam +infinito.
    // ---------------------------------------------------------------------
    R.P.assign(n, -1);
    R.C.assign(n, INF);
    R.L.assign(n, 0);
    vector<char> finalizado(n, 0);  // conjunto F do artigo (custo já definitivo)
    priority_queue<ItemFila, vector<ItemFila>, MenorPrimeiro> Q;
    long long contador = 0;

    for (const Semente& s : sementes) {
        if (R.C[s.p] == 0) continue;  // pixel repetido: vale a primeira semente
        R.C[s.p] = 0;
        R.L[s.p] = s.rotulo;
        Q.push({0.0, contador++, s.p});
    }

    // ---------------------------------------------------------------------
    // PASSO 2 (propagação): enquanto a fila não estiver vazia...
    // ---------------------------------------------------------------------
    while (!Q.empty()) {
        // 2.1: retira o pixel s de MENOR custo.
        //  Invariante (H1 no artigo): quando s sai da fila, C(s) já é o custo
        //  ÓTIMO. Ninguém mais vai achar um caminho mais barato até s.
        ItemFila topo = Q.top();
        Q.pop();
        int s = topo.p;

        // A priority_queue do C++ não permite "remover t da fila" (passo
        // 2.2.2.1 do artigo). Em vez disso, inserimos t de novo com o custo
        // novo e, quando a cópia velha sair, ela é ignorada aqui.
        // Isso se chama "remoção preguiçosa" e dá o mesmo resultado.
        if (finalizado[s]) continue;
        finalizado[s] = 1;

        // 2.2: para cada vizinho t de s ainda não finalizado...
        //  (o artigo testa "C(t) > C(s)"; testar 'finalizado' é equivalente,
        //   porque se t já saiu da fila então C(t) <= C(s) e nada mudaria)
        g.paraCadaVizinho(s, [&](int t) {
            if (finalizado[t]) return;

            // 2.2.1: custo do caminho que vai até s e depois anda o arco (s,t)
            double novo = estender(f, R.C[s], g.peso(s, t));

            // 2.2.2: se esse caminho é MELHOR que o atual de t, t é
            //  "conquistado" por s: guarda o predecessor, o custo e herda o
            //  rótulo (é aqui que a semente "espalha" seu rótulo).
            if (novo < R.C[t]) {
                R.P[t] = s;
                R.C[t] = novo;
                R.L[t] = R.L[s];
                Q.push({novo, contador++, t});
            }
        });
    }
    return R;
}

// =============================================================================
//  PARTE 5: VERIFICAÇÃO DE CORREÇÃO (opção --verificar)
// =============================================================================
// Como provar que a floresta é ÓTIMA, sem confiar no algoritmo?
// Basta checar quatro condições "locais":
//   (a) toda semente tem custo 0 e é raiz; todo pixel com custo finito que é
//       raiz é semente;
//   (b) para todo t que não é raiz: C(t) = C(P(t)) ⊙ w(P(t),t) e
//       L(t) = L(P(t))   (o custo guardado é o custo do caminho da floresta);
//   (c) para TODO arco (s,t): C(t) <= C(s) ⊙ w(s,t)
//       (nenhum vizinho oferece caminho melhor: "condição de Bellman");
//   (d) P não tem ciclos (é mesmo uma floresta).
// Por que isso basta: pegue QUALQUER caminho π = <t1, ..., tk> de uma semente
// até t. Por (a), C(t1) = 0 = f(<t1>). Por (c) e pela monotonicidade (M1), por
// indução C(ti) <= f(<t1..ti>) para todo i. Então C(t) <= custo de qualquer
// caminho. E por (b) e (d), C(t) é exatamente o custo do caminho da floresta
// até t. Logo o caminho da floresta é ótimo.
bool verificar(const Grafo& g, const vector<Semente>& sementes, FuncaoCusto f,
               const ResultadoIFT& R) {
    int n = g.numVertices();
    const double EPS = 1e-6;
    long long erros = 0;
    vector<char> ehSemente(n, 0);
    for (const Semente& s : sementes) ehSemente[s.p] = 1;

    for (int t = 0; t < n; t++) {
        // (a)
        if (ehSemente[t] && (R.C[t] != 0 || R.P[t] != -1)) erros++;
        if (!ehSemente[t] && R.P[t] == -1 && R.C[t] != INF) erros++;
        // (b)
        if (R.P[t] != -1) {
            int s = R.P[t];
            if (fabs(estender(f, R.C[s], g.peso(s, t)) - R.C[t]) > EPS) erros++;
            if (R.L[t] != R.L[s]) erros++;
        }
        // (c)
        g.paraCadaVizinho(t, [&](int u) {
            if (R.C[u] > estender(f, R.C[t], g.peso(t, u)) + EPS) erros++;
        });
    }
    // (d): sobe pelos predecessores marcando estados
    //      0 = não visitado, 1 = no caminho atual, 2 = já sabemos que chega numa raiz
    vector<char> estado(n, 0);
    for (int t = 0; t < n; t++) {
        vector<int> pilha;
        int u = t;
        while (u != -1 && estado[u] == 0) {
            estado[u] = 1;
            pilha.push_back(u);
            u = R.P[u];
        }
        if (u != -1 && estado[u] == 1) erros++;  // voltou ao caminho atual: ciclo
        for (int x : pilha) estado[x] = 2;
    }
    cout << "Verificacao de otimalidade: "
         << (erros == 0 ? "OK (floresta de caminhos otimos)" : "FALHOU") << " -- " << erros
         << " violacoes\n";
    return erros == 0;
}

// =============================================================================
//  PARTE 5b: LIGAÇÃO COM A ÁRVORE GERADORA MÍNIMA (opção --comparar-msf)
// =============================================================================
// Este teste mostra NA PRÁTICA a relação entre a IFT (caminho mínimo) e os
// métodos de Felzenszwalb e Cousty et al. (árvore geradora mínima).
//
// Fato da teoria: com f_max e sementes de custo 0, C(t) é a "distância
// minimax" de t até as sementes: o menor valor possível para o MAIOR peso
// de um caminho que liga uma semente a t.
// Fato clássico da MST: o caminho entre dois vértices DENTRO da MST é
// justamente um caminho minimax (o artigo de Cousty et al. usa isso: as
// quasi-flat zones do grafo e da sua MST são iguais, Teorema 4).
//
// Então: se rodarmos o KRUSKAL juntando todas as sementes num único
// "supervértice" (truque da Seção 4.2 da IFT: um nó fictício ligado às
// sementes com peso 0), obtemos uma FLORESTA GERADORA MÍNIMA enraizada nas
// sementes. O maior peso no caminho de t até a sua semente nessa floresta
// tem que ser igual a C(t) da IFT, para TODO pixel t.
bool compararComMSF(const Grafo& g, const vector<Semente>& sementes, const ResultadoIFT& R) {
    if (g.beta != 0) {
        cout << "Comparacao com MSF: nao se aplica a grafo DIRECIONADO.\n"
             << "  (Kruskal so vale para grafos nao direcionados; no caso direcionado o\n"
             << "   analogo da MST e a arborescencia minima, algoritmo de Chu-Liu/Edmonds.)\n";
        return false;
    }
    int n = g.numVertices();

    // 1. Lista de arestas NÃO direcionadas (cada par {s,t} uma vez só: t > s)
    struct Aresta { double w; int a, b; };
    vector<Aresta> E;
    for (int s = 0; s < n; s++)
        g.paraCadaVizinho(s, [&](int t) {
            if (t > s) E.push_back({g.peso(s, t), s, t});
        });
    // Kruskal, passo 1: ordenar arestas por peso crescente
    sort(E.begin(), E.end(), [](const Aresta& x, const Aresta& y) { return x.w < y.w; });

    // 2. Union-Find (com compressão de caminho)
    vector<int> pai(n);
    for (int i = 0; i < n; i++) pai[i] = i;
    auto achar = [&](int x) {
        while (pai[x] != x) { pai[x] = pai[pai[x]]; x = pai[x]; }
        return x;
    };
    // Truque do supervértice: todas as sementes começam no MESMO conjunto.
    // Assim o Kruskal nunca liga duas sementes, e cada árvore final contém
    // exatamente uma semente (é uma floresta enraizada nas sementes).
    for (size_t i = 1; i < sementes.size(); i++) pai[achar(sementes[i].p)] = achar(sementes[0].p);

    // 3. Kruskal: aceita a aresta se ela liga dois conjuntos diferentes
    vector<vector<pair<int, double>>> arvore(n);
    for (const Aresta& e : E) {
        int ra = achar(e.a), rb = achar(e.b);
        if (ra != rb) {
            pai[ra] = rb;
            arvore[e.a].push_back({e.b, e.w});
            arvore[e.b].push_back({e.a, e.w});
        }
    }

    // 4. Busca em largura a partir das sementes, guardando o maior peso
    //    ("gargalo") no caminho da floresta até cada pixel
    vector<double> gargalo(n, INF);
    vector<char> visitado(n, 0);
    queue<int> fila;
    for (const Semente& s : sementes)
        if (!visitado[s.p]) { visitado[s.p] = 1; gargalo[s.p] = 0; fila.push(s.p); }
    while (!fila.empty()) {
        int u = fila.front(); fila.pop();
        for (auto [v, w] : arvore[u])
            if (!visitado[v]) {
                visitado[v] = 1;
                gargalo[v] = max(gargalo[u], w);
                fila.push(v);
            }
    }

    // 5. Compara com o custo da IFT
    long long diferentes = 0;
    for (int t = 0; t < n; t++)
        if (fabs(gargalo[t] - R.C[t]) > 1e-6) diferentes++;
    cout << "Comparacao IFT (f_max) x floresta geradora minima (Kruskal): "
         << (diferentes == 0 ? "custos IGUAIS em todos os pixels" : "DIFERENTES") << " ("
         << diferentes << " pixels diferentes)\n";
    return diferentes == 0;
}

// =============================================================================
//  PARTE 6: SAÍDAS (imagens de resultado)
// =============================================================================
// Paleta de cores bem distintas para os rótulos 1, 2, 3, ...
const unsigned char PALETA[][3] = {
    {0, 0, 0},       {230, 25, 75},  {60, 180, 75},  {0, 130, 200},  {255, 225, 25},
    {245, 130, 48},  {145, 30, 180}, {70, 240, 240}, {240, 50, 230}, {210, 245, 60},
    {250, 190, 212}, {0, 128, 128},  {170, 110, 40}, {128, 0, 0},    {0, 0, 128}};
const int NCORES = sizeof(PALETA) / sizeof(PALETA[0]);

void salvarPNG(const string& nome, int W, int H, const vector<unsigned char>& rgb) {
    if (!stbi_write_png(nome.c_str(), W, H, 3, rgb.data(), W * 3))
        cerr << "Erro ao salvar " << nome << "\n";
    else
        cout << "  salvo: " << nome << "\n";
}

// Uma região pintada por rótulo.
void salvarRotulos(const string& nome, int W, int H, const vector<int>& L) {
    vector<unsigned char> rgb((size_t)W * H * 3);
    for (int p = 0; p < W * H; p++) {
        int cor = L[p] == 0 ? 0 : 1 + (L[p] - 1) % (NCORES - 1);
        for (int c = 0; c < 3; c++) rgb[3 * p + c] = PALETA[cor][c];
    }
    salvarPNG(nome, W, H, rgb);
}

// A imagem original com as bordas entre regiões em vermelho e as sementes
// em amarelo. É a figura que costuma ir para o relatório.
void salvarContorno(const string& nome, const Imagem& orig, const vector<int>& L,
                    const vector<Semente>& sementes) {
    int W = orig.W, H = orig.H;
    vector<unsigned char> rgb((size_t)W * H * 3);
    for (int p = 0; p < W * H; p++)
        for (int c = 0; c < 3; c++)
            rgb[3 * p + c] = (unsigned char)min(255.0f, orig.at(p, orig.C == 1 ? 0 : c));
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int p = y * W + x;
            // pixel de borda: algum 4-vizinho tem rótulo diferente
            bool borda = (x + 1 < W && L[p] != L[p + 1]) || (x > 0 && L[p] != L[p - 1]) ||
                         (y + 1 < H && L[p] != L[p + W]) || (y > 0 && L[p] != L[p - W]);
            if (borda) { rgb[3 * p] = 255; rgb[3 * p + 1] = 0; rgb[3 * p + 2] = 0; }
        }
    for (const Semente& s : sementes) {
        rgb[3 * s.p] = 255; rgb[3 * s.p + 1] = 255; rgb[3 * s.p + 2] = 0;
    }
    salvarPNG(nome, W, H, rgb);
}

// Mapa de custo C(t), normalizado para 0..255.
// Escuro = pixel alcançado "facilmente" por alguma semente; claro = só com custo alto.
// Com f_max, as bordas fortes aparecem como "muralhas" claras.
void salvarCusto(const string& nome, int W, int H, const vector<double>& C) {
    double maximo = 0;
    for (double c : C)
        if (c != INF) maximo = max(maximo, c);
    if (maximo == 0) maximo = 1;
    vector<unsigned char> rgb((size_t)W * H * 3);
    for (int p = 0; p < W * H; p++) {
        unsigned char v = C[p] == INF ? 255 : (unsigned char)(255.0 * C[p] / maximo);
        rgb[3 * p] = rgb[3 * p + 1] = rgb[3 * p + 2] = v;
    }
    salvarPNG(nome, W, H, rgb);
}

// =============================================================================
//  PARTE 7: main (lê os parâmetros e chama tudo na ordem)
// =============================================================================
int main(int argc, char** argv) {
    if (argc < 4) {
        cerr << "Uso: " << argv[0] << " <imagem> <sementes.txt> <prefixo_saida> [opcoes]\n"
             << "  --cinza  --adj 4|8  --custo max|soma  --sigma S  --beta B\n"
             << "  --verificar  --comparar-msf\n";
        return 1;
    }
    string arqImagem = argv[1], arqSementes = argv[2], prefixo = argv[3];
    bool cinza = false, conferir = false, msf = false;
    int adj = 8;
    double sigma = 0.8, beta = 0;
    FuncaoCusto f = FuncaoCusto::MAX;

    for (int i = 4; i < argc; i++) {
        string a = argv[i];
        if (a == "--cinza") cinza = true;
        else if (a == "--verificar") conferir = true;
        else if (a == "--comparar-msf") msf = true;
        else if (a == "--adj" && i + 1 < argc) adj = atoi(argv[++i]);
        else if (a == "--sigma" && i + 1 < argc) sigma = atof(argv[++i]);
        else if (a == "--beta" && i + 1 < argc) beta = atof(argv[++i]);
        else if (a == "--custo" && i + 1 < argc) {
            string c = argv[++i];
            f = (c == "soma") ? FuncaoCusto::SOMA : FuncaoCusto::MAX;
        } else {
            cerr << "Opcao desconhecida: " << a << "\n";
            return 1;
        }
    }
    if (adj != 4 && adj != 8) { cerr << "--adj deve ser 4 ou 8\n"; return 1; }
    if (beta <= -1 || beta >= 1) { cerr << "--beta deve estar entre -1 e 1\n"; return 1; }

    // 1) Imagem: guardamos uma cópia sem suavização para desenhar o resultado
    Imagem original = carregarImagem(arqImagem, cinza);
    Imagem im = original;
    suavizar(im, sigma);

    // 2) Grafo implícito e sementes
    Grafo g(im, adj, beta);
    vector<Semente> sementes = lerSementes(arqSementes, im.W, im.H);

    cout << "Imagem: " << im.W << "x" << im.H << " (" << (im.C == 1 ? "cinza" : "cor")
         << "), n = " << g.numVertices() << " vertices, " << adj << "-vizinhanca"
         << ", grafo " << (beta == 0 ? "nao direcionado" : "DIRECIONADO (beta = ")
         << (beta == 0 ? "" : to_string(beta) + ")") << "\n"
         << "Funcao de custo: " << (f == FuncaoCusto::MAX ? "f_max" : "f_soma")
         << ", sementes: " << sementes.size() << " pixels\n";

    // 3) IFT, medindo o tempo
    auto t0 = chrono::steady_clock::now();
    ResultadoIFT R = ift(g, sementes, f);
    auto t1 = chrono::steady_clock::now();
    cout << "Tempo da IFT: " << chrono::duration<double, milli>(t1 - t0).count() << " ms\n";

    // 4) Estatística: quantos pixels cada rótulo conquistou
    vector<long long> cont;
    for (int l : R.L) {
        if (l >= (int)cont.size()) cont.resize(l + 1, 0);
        cont[l]++;
    }
    for (size_t l = 1; l < cont.size(); l++)
        if (cont[l]) cout << "  rotulo " << l << ": " << cont[l] << " pixels\n";
    if (!cont.empty() && cont[0]) cout << "  sem rotulo (inalcancavel): " << cont[0] << "\n";

    // 5) Verificação opcional
    if (conferir) verificar(g, sementes, f, R);
    if (msf) {
        if (f == FuncaoCusto::MAX) compararComMSF(g, sementes, R);
        else cout << "Comparacao com MSF: so faz sentido com --custo max\n";
    }

    // 6) Imagens de saída
    salvarRotulos(prefixo + "_rotulos.png", im.W, im.H, R.L);
    salvarContorno(prefixo + "_contorno.png", original, R.L, sementes);
    salvarCusto(prefixo + "_custo.png", im.W, im.H, R.C);
    return 0;
}

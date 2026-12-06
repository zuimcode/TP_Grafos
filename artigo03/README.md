# Artigo 03 — Image Foresting Transform (IFT)

> Segmentação de imagens por **caminhos mínimos em grafos**: sementes marcadas pelo usuário disputam os pixels, como tintas que se espalham.

**Artigo base:** A. X. Falcão, J. Stolfi, R. A. Lotufo. *The Image Foresting Transform: Theory, Algorithms, and Applications.* IEEE TPAMI 26(1):19–29, 2004.

Teoria de Grafos e Computabilidade · PUC Minas · 2026/2

<p align="center">
  <img src="resultados/objetos_max_contorno.png" width="360" alt="Contorno da segmentação">
  <img src="resultados/disco_cor_contorno.png" width="300" alt="Disco segmentado em cor">
</p>

---

## Sumário

1. [A ideia em 5 passos](#a-ideia-em-5-passos)
2. [Estrutura da pasta](#estrutura-da-pasta)
3. [Como compilar](#como-compilar)
4. [Como executar](#como-executar)
5. [Formato do arquivo de sementes](#formato-do-arquivo-de-sementes)
6. [Saídas geradas](#saídas-geradas)
7. [Experimentos e resultados](#experimentos-e-resultados)
8. [Relação com MST e fluxo em rede](#relação-com-mst-e-fluxo-em-rede)
9. [Versão interativa](#versão-interativa)

---

## A ideia em 5 passos

| # | Passo | O que acontece |
|---|-------|----------------|
| 1 | **Imagem → grafo** | Cada pixel é um vértice (`p = y·W + x`), ligado aos 4 ou 8 vizinhos. O peso da aresta é a diferença entre os pixels: `|I(s) − I(t)|` em cinza, distância euclidiana RGB em cor. |
| 2 | **Grafo implícito** | O grafo não é guardado em memória: os vizinhos e pesos são calculados na hora a partir de `(x, y)`. |
| 3 | **Sementes** | O usuário marca pixels (pontos ou traços) com um rótulo: objeto, fundo, etc. Por isso o método é **supervisionado**. |
| 4 | **Dijkstra com várias origens** | Todas as sementes começam com custo 0. O custo de um caminho é o **maior peso** que ele atravessa (`f_max`), ou a soma (`f_soma`). |
| 5 | **Floresta** | Cada pixel fica com o rótulo da semente que chega nele mais barato. O resultado é uma floresta de caminhos ótimos: `P` (predecessor), `C` (custo) e `L` (rótulo = segmentação). |

Antes de montar o grafo, a imagem passa por uma **suavização gaussiana** (σ = 0,8) para reduzir ruído.

---

## Estrutura da pasta

```
artigo03/
├── ift.cpp               # código principal (C++17), comentado passo a passo
├── third_party/          # stb_image.h e stb_image_write.h (leitura e escrita de PNG/JPG)
├── imagens/              # imagens de teste e arquivos de sementes
│   ├── objetos_cinza.png         (240×160, tons de cinza)
│   ├── disco_isoluminante.png    (200×150, colorida)
│   ├── sementes_objetos.txt
│   └── sementes_disco.txt
├── resultados/           # imagens geradas pelos experimentos
├── rodar_testes.bat      # roda os 6 experimentos (Windows)
├── rodar_testes.sh       # roda os 6 experimentos (Linux/Mac)
├── ift-interativo.html   # versão interativa no navegador
└── relatorio/            # seção do relatório (LaTeX) e referências (.bib)
```

### Organização do `ift.cpp`

| Parte | Conteúdo |
|-------|----------|
| 1. Imagem | Leitura (detecta cinza automaticamente), luminância, suavização gaussiana separável |
| 2. Grafo | Grafo implícito: vizinhança 4/8 e peso de cada arco (com `β` no caso direcionado) |
| 3. Sementes | Leitura de pontos e traços (traços desenhados com Bresenham) |
| 4. IFT | Algoritmo 2 do artigo: fila de prioridade, desempate FIFO |
| 5. Verificação | Confere que a floresta é ótima (condição de Bellman em todo arco) |
| 5b. MSF | Compara com Kruskal com as sementes unidas (floresta geradora mínima) |
| 6. Saídas | PNG de rótulos, contorno e custo |
| 7. `main` | Leitura das opções da linha de comando |

---

## Como compilar

Só precisa de um compilador C++17. As bibliotecas `stb` já estão em `third_party/`.

**Linux / Mac / MinGW (g++):**

```bash
g++ -O2 -std=c++17 ift.cpp -o ift
```

**Windows (Visual Studio, pelo *Developer Command Prompt*):**

```bat
cl /O2 /std:c++17 /EHsc /utf-8 ift.cpp /Fe:ift.exe
```

---

## Como executar

```
ift <imagem> <sementes.txt> <prefixo_saida> [opções]
```

| Opção | Padrão | O que faz |
|-------|--------|-----------|
| `--cinza` | desligado | Converte a imagem para tons de cinza (para comparar cinza × cor) |
| `--adj 4\|8` | `8` | Vizinhança de 4 ou 8 pixels |
| `--custo max\|soma` | `max` | Função de custo do caminho: maior degrau ou soma |
| `--sigma S` | `0.8` | Suavização gaussiana antes dos pesos (`0` desliga) |
| `--beta B` | `0` | Grafo **direcionado**, com `-1 < B < 1`: descer de brilho custa `d·(1+β)`, subir custa `d·(1−β)` |
| `--verificar` | desligado | Confere se a floresta calculada é realmente ótima |
| `--comparar-msf` | desligado | Compara os custos da IFT com a floresta geradora mínima (Kruskal) |

**Exemplo:**

```bash
./ift imagens/objetos_cinza.png imagens/sementes_objetos.txt resultados/objetos_max --verificar --comparar-msf
```

Saída no terminal:

```
Imagem: 240x160 (cinza), n = 38400 vertices, 8-vizinhanca, grafo nao direcionado
Funcao de custo: f_max, sementes: 514 pixels
Tempo da IFT: 30.8265 ms
  rotulo 1: 4509 pixels
  rotulo 2: 4977 pixels
  rotulo 3: 28914 pixels
Verificacao de otimalidade: OK (floresta de caminhos otimos) -- 0 violacoes
Comparacao IFT (f_max) x floresta geradora minima (Kruskal): custos IGUAIS em todos os pixels (0 pixels diferentes)
```

**Todos os experimentos de uma vez:**

```bash
./rodar_testes.sh        # Linux / Mac
rodar_testes.bat         # Windows
```

---

## Formato do arquivo de sementes

Uma semente por linha. Tudo depois de `#` é comentário.

```
# ponto:  x y rotulo
# traço:  x1 y1 x2 y2 rotulo

50 80 80 80 1        # traço dentro do círculo (objeto 1)
160 80 180 80 2      # traço dentro do retângulo (objeto 2)
5 5 235 5 3          # traço no topo (fundo)
5 155 235 155 3      # traço na base (fundo)
```

Várias sementes podem ter o mesmo rótulo. Traços costumam dar resultados mais estáveis do que pontos isolados.

---

## Saídas geradas

Para um prefixo `resultados/exemplo`, o programa gera:

| Arquivo | O que mostra |
|---------|--------------|
| `exemplo_rotulos.png` | Cada região com uma cor (o mapa `L`, a segmentação) |
| `exemplo_contorno.png` | Imagem original com as bordas em vermelho e as sementes em amarelo |
| `exemplo_custo.png` | Mapa de custo `C`: quanto mais claro, mais caro foi chegar ao pixel |

---

## Experimentos e resultados

Todos os experimentos passaram na verificação de otimalidade (**0 violações**).

| # | Experimento | Comando (opções) | Rótulo 1 | Rótulo 2 | Rótulo 3 |
|---|-------------|------------------|---------:|---------:|---------:|
| 1 | Cinza, `f_max` | *(padrão)* | 4509 | 4977 | 28914 |
| 2 | Cinza, `f_soma` | `--custo soma` | 4543 | 5162 | 28695 |
| 3 | Cinza, 4-vizinhança | `--adj 4` | 4509 | 4977 | 28914 |
| 4 | Disco em **cor** | *(padrão)* | 6349 | 23651 | — |
| 5 | Disco em **cinza** | `--cinza` | 4009 | 25991 | — |
| 6 | **Direcionado**, β = 0,5 | `--beta 0.5` | 4691 | 5123 | 28586 |

### Cor × cinza

O disco é **isoluminante**: tem cor diferente do fundo, mas o mesmo brilho. Em cor, a distância RGB cria uma borda forte e a IFT acha o disco. Em cinza, as duas cores viram o mesmo número e a borda some.

<p align="center">
  <img src="resultados/disco_cor_contorno.png" width="300" alt="Disco em cor">
  <img src="resultados/disco_cinza_contorno.png" width="300" alt="Disco em cinza">
</p>

### Grafo direcionado

Com `--beta 0.5`, ir do claro para o escuro custa mais caro do que ir do escuro para o claro. As sementes do objeto escuro avançam com mais facilidade, e a região 1 cresce de 4509 para 4691 pixels.

<p align="center">
  <img src="resultados/objetos_max_contorno.png" width="360" alt="Não direcionado">
  <img src="resultados/objetos_dir_contorno.png" width="360" alt="Direcionado, beta 0.5">
</p>

---

## Relação com MST e fluxo em rede

- **Árvore geradora mínima:** com `f_max`, o custo de cada pixel é o "maior degrau" do caminho minimax, que é o caminho na MST. Rodar Kruskal com todas as sementes unidas num único vértice dá a mesma floresta (`--comparar-msf` confirma: **0 pixels diferentes**). Os três artigos do trabalho cortam a mesma MST: Felzenszwalb por uma regra adaptativa, Cousty et al. por um limiar (hierarquia) e a IFT pelas sementes.
- **Fluxo em rede:** o *graph cuts* (Boykov e Jolly, 2001) recebe a mesma entrada (sementes de objeto ligadas à fonte e de fundo ao sorvedouro) e resolve por fluxo máximo / corte mínimo. O corte mínimo minimiza a **soma** das capacidades cortadas; a IFT minimiza o **maior** degrau.
- **Caso direcionado:** não existe MST. O análogo é a arborescência geradora mínima (Chu-Liu/Edmonds). A IFT continua funcionando, porque Dijkstra aceita arcos de mão única.

---

## Versão interativa

Abra `ift-interativo.html` no navegador. Lá dá para:

- carregar qualquer foto;
- marcar sementes com o mouse;
- ver a propagação animada, os pesos, o mapa de custo, a floresta e o contorno;
- rodar o verificador e a comparação com Kruskal.

Não precisa de instalação nem de internet.

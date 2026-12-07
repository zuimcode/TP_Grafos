# Artigo 02 — Zonas quase-planas, MST e mapas de saliência

> Segmentação **hierárquica** com grafos: em vez de uma divisão só, o programa guarda todas as divisões da imagem numa árvore, da mais detalhada até a imagem inteira, e o nível de detalhe é escolhido depois.

**Artigo base:** J. Cousty, L. Najman, Y. Kenmochi, S. J. F. Guimarães. *Hierarchical Segmentations with Graphs: Quasi-flat Zones, Minimum Spanning Trees, and Saliency Maps.* Journal of Mathematical Imaging and Vision 60(4):479–502, 2018.

Teoria de Grafos e Computabilidade · PUC Minas · 2026/2

<p align="center">
  <img src="resultados/astronauta_area_k50.png" width="300" alt="Imagem colorida segmentada em 50 regiões">
  <img src="resultados/fotografo_volume_k50.png" width="300" alt="Imagem em cinza segmentada em 50 regiões">
</p>

---

## Sumário

1. [A ideia em 6 passos](#a-ideia-em-6-passos)
2. [Estrutura da pasta](#estrutura-da-pasta)
3. [Como compilar](#como-compilar)
4. [Como executar](#como-executar)
5. [Saídas geradas](#saídas-geradas)
6. [Experimentos e resultados](#experimentos-e-resultados)
7. [Verificação dos teoremas](#verificação-dos-teoremas)
8. [Complexidade](#complexidade)
9. [Relação com MST e grafos direcionados](#relação-com-mst-e-grafos-direcionados)
10. [Versão interativa](#versão-interativa)

---

## A ideia em 6 passos

| # | Passo | O que acontece |
|---|-------|----------------|
| 1 | **Imagem → grafo** | Cada pixel é um vértice (`p = y·W + x`), ligado aos 4 ou 8 vizinhos. O peso da aresta é a diferença entre os pixels: `|I(p) − I(q)|` em cinza, distância euclidiana RGB em cor. O grafo é guardado como lista de arestas. |
| 2 | **Ordenação** | As arestas são ordenadas da mais leve para a mais pesada: *counting sort* quando os pesos são inteiros (cinza), `std::sort` quando são reais (RGB). |
| 3 | **Kruskal + Union-Find** | Percorre as arestas em ordem e junta as regiões que cada uma liga. Ao mesmo tempo monta a **árvore geradora mínima (MST)** e a **árvore de fusões** (BPTAO): cada junção vira um nó cuja altura é o peso da aresta usada. Essa árvore é a hierarquia de **zonas quase-planas** (Teorema 4: a MST basta). |
| 4 | **Extinção (opcional)** | Dá um novo peso a cada aresta da MST conforme a importância das regiões que ela separa: **área**, **dinâmica** (contraste) ou **volume**. O resultado é o *watershed* hierárquico da Seção 8.1 do artigo. |
| 5 | **Mapa de saliência** | Para cada aresta `{x, y}`, a saliência é a altura em que `x` e `y` entram na mesma região: o **menor ancestral comum** (LCA) dos dois na árvore. Com Euler tour + *sparse table*, cada consulta custa O(1). |
| 6 | **Corte = segmentação** | Cortar a árvore num nível `λ`, ou em exatamente `k` regiões, dá a segmentação naquela escala. |

O método é **não supervisionado**: não precisa de sementes nem de parâmetro de escala na hora de construir; a escala só é escolhida no corte.

---

## Estrutura da pasta

```
artigo02/
├── qfz_seg.cpp           # código principal (C++17), um arquivo só, comentado por seção
├── third_party/          # stb_image.h e stb_image_write.h (leitura e escrita de PNG)
├── imagens/              # imagens de teste
│   ├── astronauta.png            (512×512, colorida)
│   ├── fotografo.png             (512×512, tons de cinza)
│   ├── cafe.png                  (600×400, colorida)
│   ├── disco_isoluminante.png    (200×150, colorida; a mesma do artigo 03)
│   ├── objetos_cinza.png         (240×160, tons de cinza; a mesma do artigo 03)
│   ├── sintetica.png             (80×60, 3 blocos de cor com ruído)
│   └── degrade.png               (256×64, degradê: gera uma árvore muito profunda)
├── resultados/           # imagens geradas pelos experimentos
├── rodar_testes.bat      # roda os 8 experimentos (Windows)
├── rodar_testes.sh       # roda os 8 experimentos (Linux/Mac)
├── qfz-interativo.html   # versão interativa no navegador
└── relatorio/            # seção do relatório (LaTeX), figura e referências (.bib)
```

`astronauta.png`, `fotografo.png` e `cafe.png` são imagens de teste de uso livre da biblioteca scikit-image. As demais são sintéticas.

### Organização do `qfz_seg.cpp`

| Parte | Conteúdo |
|-------|----------|
| 1. Grafo | Grafo de grade com vizinhança 4/8 e peso de cada aresta |
| 2. Ordenação | *Counting sort* ou `std::sort`, com o mesmo desempate (pelo índice da aresta) |
| 3. Kruskal + Union-Find | MST e árvore de fusões (BPTAO) construídas juntas |
| 4. Extinção | Área, dinâmica e volume; mínimos regionais; valores de extinção e persistência |
| 5. LCA | Euler tour iterativo + *sparse table*, consulta O(1); mapa de saliência (Algoritmo 1 do artigo) |
| 6. Saídas | Mapa de saliência na grade de Khalimsky; cortes por `λ` ou por `k` regiões |
| 7. Verificação | Confere o LCA e os Teoremas 1 e 4 na própria imagem (`--verify`) |
| 8. `main` | Opções da linha de comando, pipeline e tempo por etapa |

---

## Como compilar

Só precisa de um compilador C++17. As bibliotecas `stb` já estão em `third_party/`.

**Linux / Mac / MinGW (g++):**

```bash
g++ -O2 -std=c++17 qfz_seg.cpp -o qfz_seg
```

**Windows (Visual Studio, pelo *Developer Command Prompt*):**

```bat
cl /O2 /std:c++17 /EHsc /utf-8 qfz_seg.cpp /Fe:qfz_seg.exe
```

---

## Como executar

```
qfz_seg -i <imagem.png> [opções]
```

| Opção | Padrão | O que faz |
|-------|--------|-----------|
| `-i PATH` | obrigatório | Imagem de entrada (PNG) |
| `-o PREFIXO` | `out/<nome>` | Prefixo dos arquivos de saída (as pastas são criadas) |
| `-t rgb\|gray` | `rgb` | Grafo em cor ou em tons de cinza |
| `-n 4\|8` | `4` | Vizinhança de 4 ou 8 pixels |
| `-a area\|dynamics\|volume\|none` | `area` | Critério de extinção; `none` = hierarquia de zonas quase-planas pura |
| `-r K1,K2,...` | `10,50,200` | Gera uma segmentação com exatamente `K` regiões para cada valor |
| `-l L1,L2,...` | — | Gera a segmentação no nível `λ` (junta as arestas com saliência < `λ`) |
| `--verify` | desligado | Confere o LCA, o Lema 5, a Propriedade 11 e os Teoremas 1 e 4 na imagem |

**Exemplo:**

```bash
./qfz_seg -i imagens/astronauta.png -t rgb -a area -r 10,50,200 -o resultados/astronauta_area --verify
```

Saída no terminal:

```
=== qfz_seg ===
  imagem          : imagens/astronauta.png (512x512, RGB)
  grafo           : 262144 vertices, 523264 arestas, 4-vizinhanca
  ordenacao       : std::sort
  peso da MST     : 1535091.161
  regioes da QFZ  : 426692
  criterio        : area
  minimos         : 61329
  LCA             : 1048573 posicoes, 20 niveis, 80.0 MB
  particao k10    : 10 regioes
  particao k50    : 50 regioes
  particao k200   : 200 regioes

=== Verificação ===
  [ OK ] V1 LCA Euler + sparse table — 0 erros em 20000 pares
  [ OK ] V2 Lema 5: Ψ(w) <= w — 0 arestas violam
  [ OK ] V3 Prop. 11: Ψ(w) = w na MST — 0 arestas violam
  [ OK ] V4 Teorema 4: QFZ(MST) = QFZ(G) — 0 arestas diferentes
  [ OK ] V5 Teorema 1: Φ(QFZ(Φ(H))) = Φ(H) — 0 arestas diferentes
  [ OK ] V6 regiões em λ=0+ = mínimos — 61329 vs 61329

=== Tempo por etapa (ms) ===
  1. leitura da imagem                       6.158
  2. grafo G=(V,E,w)                         9.927
  3. ordenacao das arestas                  56.733
  4. Kruskal + Union-Find (BPT/MST)         15.729
  5a. atributo + extincao                   13.589
  5b. QFZ(MST, persistencia)                10.682
  6. LCA (Euler tour + sparse table)        52.982
  7. mapa de saliencia                      22.174
  8. gravacao das imagens                  115.450
  TOTAL                                    303.425
```

**Todos os experimentos de uma vez:**

```bash
./rodar_testes.sh        # Linux / Mac
rodar_testes.bat         # Windows
```

---

## Saídas geradas

Para um prefixo `resultados/exemplo`, o programa gera:

| Arquivo | O que mostra |
|---------|--------------|
| `exemplo_saliency.png` | Mapa de saliência na grade de Khalimsky, tamanho (2W−1)×(2H−1), como na Fig. 5 do artigo. Quanto mais clara a linha, mais alto na hierarquia a fronteira sobrevive. |
| `exemplo_k<K>.png` | Segmentação com `K` regiões, cada uma pintada com a sua cor média |
| `exemplo_t<λ>.png` | Segmentação no nível `λ` (só com a opção `-l`) |

---

## Experimentos e resultados

Todos os experimentos passaram em todas as verificações (**0 erros**). Tempos medidos numa máquina Linux com g++ `-O2`, incluindo a gravação dos PNGs.

| # | Experimento | Opções | Arestas | Mínimos | Tempo |
|---|-------------|--------|--------:|--------:|------:|
| 1 | Colorida, área | `-t rgb -a area` | 523.264 | 61.329 | 303 ms |
| 2 | Colorida, área, 8-vizinhança | `-t rgb -n 8 -a area` | 1.045.506 | 60.471 | 453 ms |
| 3 | Cinza, área | `-t gray -a area` | 523.264 | 48.050 | 255 ms |
| 4 | Cinza, dinâmica | `-t gray -a dynamics` | 523.264 | 48.050 | 234 ms |
| 5 | Cinza, volume | `-t gray -a volume` | 523.264 | 48.050 | 243 ms |
| 6 | Cinza, QFZ pura | `-t gray -a none` | 523.264 | — | 186 ms |
| 7 | Disco em **cor** | `-t rgb -r 2` | 59.650 | 7.215 | 26 ms |
| 8 | Disco em **cinza** | `-t gray -r 2` | 59.650 | 7.212 | 20 ms |

Experimentos 1 e 2 usam `astronauta.png`; 3 a 6, `fotografo.png`; 7 e 8, `disco_isoluminante.png`.

### Cor × cinza

O disco é **isoluminante**: tem cor diferente do fundo, mas o mesmo brilho. Em cor, a distância RGB cria uma borda forte, e o corte em 2 regiões separa exatamente o disco (6.349 pixels) do fundo (23.651 pixels). É o mesmo resultado da IFT no artigo 03, só que aqui sem nenhuma semente. Em cinza, as duas cores viram quase o mesmo número, a borda some e as 2 regiões saem sem relação com o disco.

<p align="center">
  <img src="resultados/disco_cor_k2.png" width="300" alt="Disco em cor, 2 regiões">
  <img src="resultados/disco_cinza_k2.png" width="300" alt="Disco em cinza, 2 regiões">
</p>

### Critério de extinção

Mesma imagem, mesma MST, mesmo corte em 50 regiões; muda só o critério que decide quais fusões importam:

<p align="center">
  <img src="resultados/fotografo_area_k50.png" width="200" alt="Área">
  <img src="resultados/fotografo_dinamica_k50.png" width="200" alt="Dinâmica">
  <img src="resultados/fotografo_volume_k50.png" width="200" alt="Volume">
  <img src="resultados/fotografo_qfz_k50.png" width="200" alt="QFZ pura">
</p>

- **Área** (1ª): sobrevivem as regiões grandes; o fotógrafo, o céu e o gramado ficam bem separados.
- **Dinâmica** (2ª): sobrevivem as regiões de maior contraste, mesmo pequenas. As pernas do tripé e alguns detalhes resistem, mas o fotógrafo se funde com o fundo.
- **Volume** (3ª): mistura tamanho e contraste; mantém o fotógrafo e também o tripé.
- **QFZ pura** (4ª): sem extinção, aparece o **efeito de encadeamento**: transições suaves ligam quase tudo numa região só, e as outras 49 regiões têm de 1 a 3 pixels cada.

### Vizinhança 4 × 8

Com 8 vizinhos, o grafo tem o dobro de arestas e a MST fica mais leve (peso 1.157.995 contra 1.535.091), porque as diagonais oferecem caminhos mais suaves. As segmentações ficam parecidas. O tempo extra vem principalmente da ordenação, que passa de 57 para 124 ms com o dobro de arestas.

---

## Verificação dos teoremas

A opção `--verify` confere, na própria imagem processada, os resultados do artigo:

| Teste | O que confere |
|-------|---------------|
| V1 | O LCA em O(1) dá o mesmo resultado que subir pelos pais, em 20.000 pares sorteados |
| V2 | Lema 5: a saliência da QFZ nunca passa do peso original da aresta |
| V3 | Propriedade 11: nas arestas da MST, saliência = peso |
| V4 | Teorema 4: a hierarquia construída só com a MST é igual à construída com o grafo inteiro |
| V5 | Teorema 1: reconstruir a hierarquia a partir do mapa de saliência devolve o mesmo mapa |
| V6 | Watershed: no nível 0⁺ há exatamente uma região por mínimo regional |

Se alguma falhar, o programa termina com código de saída 2.

---

## Complexidade

`n` = pixels, `m` = arestas (≈ 2n com 4 vizinhos, ≈ 4n com 8), `K` = faixa dos pesos inteiros.

| Etapa | Tempo | Memória |
|-------|-------|---------|
| Grafo | O(m) | O(m) |
| Ordenação | O(m + K) com *counting sort*, O(m log m) com `std::sort` | O(m) |
| Kruskal + Union-Find | O(m·α(n)) | O(n) |
| Extinção | O(n) | O(n) |
| LCA: pré-processamento / consulta | O(n log n) / O(1) | O(n log n) |
| Mapa de saliência | O(m) | O(m) |
| Cada segmentação | O(n) | O(n) |

Total: O(m log m + n log n). A *sparse table* do LCA é a parte que mais ocupa memória (80 MB numa imagem de 512×512).

---

## Relação com MST e grafos direcionados

- **Árvore geradora mínima:** o Teorema 4 do artigo mostra que as MSTs são exatamente os menores subgrafos que preservam a hierarquia de zonas quase-planas. Por isso o Kruskal constrói, num único passe, a MST e a hierarquia inteira. Os três artigos do trabalho cortam a mesma MST: Felzenszwalb por uma regra adaptativa, Cousty et al. por todos os limiares `λ` (hierarquia) e a IFT pelas sementes.
- **Saliência = maior degrau:** a saliência de uma aresta é o maior peso no caminho da MST entre as duas pontas, o mesmo "maior degrau" que aparece no custo `f_max` da IFT. Por isso o disco isoluminante dá exatamente a mesma divisão nos dois métodos.
- **Caso direcionado:** o artigo supõe arestas não direcionadas. Num grafo direcionado não existe MST; o análogo é a arborescência geradora mínima (Chu-Liu/Edmonds). O Kruskal com Union-Find deixa de valer, porque unir conjuntos ignora o sentido dos arcos, e o Teorema 4 deixa de valer.

---

## Versão interativa

Abra `qfz-interativo.html` no navegador. Ele roda a mesma lógica do `qfz_seg.cpp` (os números batem com o C++ na mesma imagem). Lá dá para:

- carregar qualquer imagem (reduzida para até 220 px);
- ver os pesos do grafo, a segmentação, as regiões, o contorno e o mapa de saliência;
- arrastar a linha de corte na árvore de fusões e ver a segmentação mudar de escala;
- assistir ao Kruskal juntando as regiões;
- clicar em dois pixels e ver o LCA deles na árvore;
- trocar o critério de extinção e rodar as verificações V1 a V6.

Não precisa de instalação nem de internet.

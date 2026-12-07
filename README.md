# TP Grafos — Segmentação de Imagens com Grafos

Trabalho final da disciplina **Teoria de Grafos e Computabilidade** · PUC Minas · 2026/2
Prof. Silvio Jamil F. Guimarães

Este repositório reúne as implementações em **C++** de três métodos de segmentação de imagens baseados em grafos. Em todos eles, a imagem vira um grafo: cada pixel é um vértice, as arestas ligam pixels vizinhos e o peso de cada aresta mede o quanto os dois pixels são diferentes.

| Pasta | Artigo | Ideia central | Tópico de grafos |
|-------|--------|---------------|------------------|
| [`artigo01/`](artigo01/) | Felzenszwalb e Huttenlocher, *Efficient Graph-Based Image Segmentation* (IJCV, 2004) | Junta regiões vizinhas em ordem crescente de peso, com um critério adaptativo para cada região | Árvore geradora mínima (Kruskal) |
| [`artigo02/`](artigo02/) | Cousty, Najman, Kenmochi e Guimarães, *Hierarchical Segmentations with Graphs: Quasi-flat Zones, Minimum Spanning Trees, and Saliency Maps* (JMIV, 2018) | Gera uma hierarquia inteira de segmentações e a representa num mapa de saliência | Árvore geradora mínima, componentes conexas |
| [`artigo03/`](artigo03/) | Falcão, Stolfi e Lotufo, *The Image Foresting Transform: Theory, Algorithms, and Applications* (TPAMI, 2004) | Sementes marcadas pelo usuário disputam os pixels por caminhos de custo mínimo | Caminho mínimo (Dijkstra), relação com AGM e fluxo em rede |
| [`relatorio/`](Relatorio/) | Relatório final | Documento completo do trabalho (`Relatorio.pdf`) | — |

Cada pasta tem o seu próprio README, com instruções de compilação e execução, opções e resultados.

---

## Como os três métodos se relacionam

Os três partem do mesmo grafo de pixels e, no fundo, da mesma **árvore geradora mínima (AGM)**. O que muda é quem decide onde cortar:

- **Artigo 01:** uma regra adaptativa decide sozinha onde cortar (parâmetro `k`).
- **Artigo 02:** todos os cortes possíveis, um para cada limiar λ, organizados numa hierarquia.
- **Artigo 03:** o corte é definido pelas sementes que o usuário marca.

O "maior degrau" de um caminho na AGM aparece nos três: é a variação interna do artigo 01, a saliência do artigo 02 e o custo `f_max` da IFT no artigo 03.

---

## Equipe e divisão de tarefas

### Metodologia geral

1. **Leitura conjunta:** todos os integrantes leram os três artigos.
2. **Reunião inicial (on-line):** cada um contou o que entendeu e quais pontos achou mais importantes.
3. **Divisão em subgrupos:** um subgrupo por artigo, com três dias para estudá-lo a fundo, implementá-lo e preparar uma explicação para os colegas.
4. **Validação:** cada subgrupo testou o seu método em imagens adicionais escolhidas aleatoriamente.
5. **Reunião final:** cada subgrupo deu uma aula sobre o seu artigo aos outros dois, respondeu às dúvidas e fez testes ao vivo com imagens de comportamentos diferentes. A análise comparativa e a conclusão do relatório foram escritas em conjunto.

### Grupo 01 — Felzenszwalb e Huttenlocher, *Efficient Graph-Based Image Segmentation* (IJCV, 2004) (`artigo01/`)

| Integrante | O que fez |
|------------|-----------|
| **Nayron Soares** | Implementou em C++ o algoritmo de Felzenszwalb e Huttenlocher e escreveu o `Makefile` para compilar o projeto. |
| **João Paulo Saraiva** | Conduziu os experimentos, variando o parâmetro `k`, o tamanho mínimo de região (`min_size`), a vizinhança e a suavização `σ`, em imagens em tons de cinza e coloridas. |
| **Júlia Carmo** | Analisou os resultados dos experimentos e redigiu a parte do relatório em LaTeX. |

### Grupo 02 — Cousty, Najman, Kenmochi e Guimarães, *Hierarchical Segmentations with Graphs: Quasi-flat Zones, Minimum Spanning Trees, and Saliency Maps* (JMIV, 2018) (`artigo02/`)

| Integrante | O que fez |
|------------|-----------|
| **Vitor Luis** | Estudou o artigo e buscou implementações de referência; finalizou os códigos para a entrega; revisou o relatório e propôs mudanças. Também desenvolveu uma interface interativa (qfz-interativo) para ilustrar como o código funciona na prática.|
| **Gabriel Lucas** | Estudou o artigo e buscou implementações de referência; finalizou os códigos para a entrega; revisou o relatório e propôs mudanças. |
| **Bruno Bicalho** | Estudou o artigo e buscou exemplos práticos; testou e corrigiu os códigos; organizou as informações e redigiu o relatório em LaTeX. |
| **Guilherme Zuim** | Estudou o artigo e buscou exemplos práticos; testou e corrigiu os códigos; organizou as informações e redigiu o relatório em LaTeX. |

O grupo inteiro discutiu o que deveria entrar no trabalho e construiu, com o auxílio de LLMs, ferramentas de visualização interativas para explicar os conceitos do artigo (zonas quase planas, hierarquias e mapas de saliência) aos outros grupos.

### Grupo 03 — Falcão, Stolfi e Lotufo, *The Image Foresting Transform: Theory, Algorithms, and Applications* (TPAMI, 2004) (`artigo03/`)

| Integrante | O que fez |
|------------|-----------|
| **Ane Madjarian** | Fez a sua própria implementação da IFT e participou da junção no código final e dos testes; redigiu a parte do relatório a partir dos tópicos levantados pelo grupo. |
| **Camila Menezes** | Fez a sua própria implementação da IFT e participou da junção no código final e dos testes; desenvolveu os materiais didáticos para a reunião final: uma página interativa (`ift-interativo.html`), em que se carrega uma foto, marca as sementes e acompanha a propagação da IFT, e uma apresentação de slides. |
| **Isabel Borges** | Fez a sua própria implementação da IFT e participou da junção no código final e dos testes; pesquisou a fundo a relação da IFT com a árvore geradora mínima e com fluxo em rede. |

O grupo seguiu estes passos:

1. Cada integrante estudou o artigo e tentou implementá-lo sozinha.
2. Numa reunião, o grupo comparou as três versões seção por seção e montou o código final.
3. O grupo rodou os testes em conjunto e os conferiu numa reunião no dia seguinte.
4. Os resultados foram validados em mais 10 imagens escolhidas aleatoriamente.
5. Ao longo do estudo, o grupo percorreu todos os tópicos do artigo e anotou os pontos principais, que viraram a base do relatório.

---

## Como executar

Só é preciso um compilador **C++17** (g++, clang ou Visual Studio). Os comandos de cada método estão no README da pasta dele:

- [`artigo01/README.md`](artigo01/README.md)
- [`artigo02/README.md`](artigo02/README.md)
- [`artigo03/README.md`](artigo03/README.md)

Exemplo rápido com a IFT (artigo 03):

```bash
cd artigo03
g++ -O2 -std=c++17 ift.cpp -o ift
./ift imagens/objetos_cinza.png imagens/sementes_objetos.txt resultados/teste --verificar
```

---

## Referências

- P. F. Felzenszwalb, D. P. Huttenlocher. *Efficient Graph-Based Image Segmentation.* International Journal of Computer Vision, 59(2):167–181, 2004.
- J. Cousty, L. Najman, Y. Kenmochi, S. J. F. Guimarães. *Hierarchical Segmentations with Graphs: Quasi-flat Zones, Minimum Spanning Trees, and Saliency Maps.* Journal of Mathematical Imaging and Vision, 60:479–502, 2018.
- A. X. Falcão, J. Stolfi, R. A. Lotufo. *The Image Foresting Transform: Theory, Algorithms, and Applications.* IEEE Transactions on Pattern Analysis and Machine Intelligence, 26(1):19–29, 2004.
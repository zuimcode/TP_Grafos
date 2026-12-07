# Segmentação de imagens — Felzenszwalb e Huttenlocher (2004)

Este projeto contém somente a implementação do **Artigo 01: Efficient Graph-Based Image Segmentation**, de Pedro F. Felzenszwalb e Daniel P. Huttenlocher.

A implementação foi desenvolvida em C++ e utiliza OpenCV para leitura, suavização e gravação das imagens. A organização e algumas ideias de estrutura foram inspiradas no repositório de referência, mas o código foi escrito de forma independente.

## 1. Como o algoritmo funciona

1. Cada pixel da imagem é tratado como um vértice de um grafo.
2. Pixels vizinhos são ligados por arestas. O peso representa a diferença entre os pixels.
3. As arestas são ordenadas em ordem crescente de peso.
4. Cada pixel começa em seu próprio componente.
5. O algoritmo percorre as arestas e decide se une dois componentes usando a diferença interna de cada componente e o parâmetro `k`.
6. Uma etapa opcional de pós-processamento une componentes menores que `min_size` às regiões vizinhas.
7. Cada componente recebe uma cor para produzir uma imagem de visualização.

A regra principal de união é:

`peso(C1, C2) <= min(Int(C1) + k/|C1|, Int(C2) + k/|C2|)`

- `Int(C)`: maior peso de aresta da árvore geradora mínima do componente.
- `|C|`: quantidade de pixels do componente.
- `k`: parâmetro de escala. Valores maiores tendem a permitir regiões maiores.
- `min_size`: tamanho mínimo aplicado no pós-processamento.

## 2. Arquivos

- `src/segmentacao_felzenszwalb.cpp`: contém o programa e todas as funções.
- `Makefile`: automatiza a compilação.
- `LEIA-ME.md`: este guia.

## 3. Principais funções

| Função/classe | Responsabilidade |
|---|---|
| `Aresta` | Guarda pixel de origem, destino e peso da ligação. |
| `UnionFind` | Mantém os componentes; usa compressão de caminho e união por tamanho. |
| `calcularPeso()` | Calcula a diferença entre dois pixels. Em cinza usa diferença absoluta; em cor usa distância euclidiana BGR. |
| `construirGrafo()` | Cria as arestas da vizinhança de 4 ou 8 pixels, sem duplicar ligações não direcionadas. |
| `segmentar()` | Ordena as arestas, aplica a regra principal e o pós-processamento `min_size`. |
| `criarImagemSegmentada()` | Atribui uma cor a cada componente para visualizar a segmentação. |
| `main()` | Lê parâmetros, carrega a imagem, aplica suavização, executa o algoritmo e grava o resultado. |

## 4. Requisitos

- Windows com MSYS2 no ambiente **UCRT64**.
- GCC/G++.
- GNU Make.
- OpenCV instalado no ambiente UCRT64.
- `pkg-config` reconhecendo o pacote `opencv5`.

Se ainda não instalou o Make, no terminal **MSYS2 UCRT64** execute:

```bash
pacman -S mingw-w64-ucrt-x86_64-make
```

Os pacotes de compilador e OpenCV usados anteriormente são:

```bash
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-opencv mingw-w64-ucrt-x86_64-pkgconf
```

## 5. Compilar com Make

Abra o terminal **MSYS2 UCRT64**, entre na pasta do projeto e execute:

```bash
make
```

O executável será criado em `build/segmentacao.exe`.

Para ver os comandos disponíveis:

```bash
make help
```

Para apagar o executável e recompilar do zero:

```bash
make clean
make
```

## 6. Executar

Formato:

```bash
./build/segmentacao.exe entrada.jpg saida.png [k] [min_size] [conectividade] [sigma]
```

Exemplo:

```bash
./build/segmentacao.exe foto.jpg resultado.png 300 20 8 0.8
```

Parâmetros:

| Parâmetro | Significado | Padrão |
|---|---|---:|
| `entrada.jpg` | Imagem de entrada | obrigatório |
| `saida.png` | Caminho da imagem segmentada | obrigatório |
| `k` | Escala da segmentação | 300 |
| `min_size` | Tamanho mínimo no pós-processamento | 20 |
| `conectividade` | `4` ou `8` vizinhos | 8 |
| `sigma` | Desvio padrão da suavização Gaussiana; `0` desativa | 0.8 |

Exemplos de comparação de `k`:

```bash
./build/segmentacao.exe foto.jpg k100.png 100 20 8 0.8
./build/segmentacao.exe foto.jpg k300.png 300 20 8 0.8
./build/segmentacao.exe foto.jpg k600.png 600 20 8 0.8
```

Também é possível executar com conectividade 4:

```bash
./build/segmentacao.exe foto.jpg resultado4.png 300 20 4 0.8
```

Imagens em tons de cinza (um canal) e coloridas (três canais) são aceitas. Imagens com transparência (quatro canais) são convertidas para BGR.

## 7. Observações sobre a implementação

- A distância entre pixels coloridos é a distância euclidiana entre os canais BGR. A ordem BGR não altera o valor da distância em relação a RGB.
- Para imagens em tons de cinza, o peso é a diferença absoluta entre intensidades.
- A suavização Gaussiana é aplicada com OpenCV nas duas dimensões.
- `min_size` é um pós-processamento prático e separado da regra principal do artigo.
- A imagem de saída usa cores artificiais para distinguir componentes; não representa as cores originais.
- A conectividade, o valor de `k`, `min_size` e `sigma` influenciam o resultado. Para comparar experimentos, altere um parâmetro por vez.
- A complexidade dominante é a ordenação das arestas, aproximadamente `O(E log E)`, com operações Union-Find quase constantes amortizadas. Para uma imagem com número de pixels `V`, o número de arestas `E` é proporcional a `V` para vizinhanças fixas.

## 8. Referência

FELZENSZWALB, Pedro F.; HUTTENLOCHER, Daniel P. Efficient Graph-Based Image Segmentation. *International Journal of Computer Vision*, v. 59, p. 167–181, 2004.

#!/bin/sh
# Roda todos os experimentos da IFT e salva as imagens em resultados/
# (compile antes: g++ -O2 -std=c++17 ift.cpp -o ift)
cd "$(dirname "$0")" || exit 1
mkdir -p resultados

echo "=== 1. Imagem em cinza, f_max (watershed por sementes) ==="
./ift imagens/objetos_cinza.png imagens/sementes_objetos.txt resultados/objetos_max --verificar --comparar-msf

echo "=== 2. Mesma imagem, f_soma (Dijkstra classico) ==="
./ift imagens/objetos_cinza.png imagens/sementes_objetos.txt resultados/objetos_soma --custo soma --verificar

echo "=== 3. Mesma imagem, 4-vizinhanca ==="
./ift imagens/objetos_cinza.png imagens/sementes_objetos.txt resultados/objetos_adj4 --adj 4 --verificar

echo "=== 4. Imagem colorida em COR ==="
./ift imagens/disco_isoluminante.png imagens/sementes_disco.txt resultados/disco_cor --verificar --comparar-msf

echo "=== 5. Mesma imagem convertida para CINZA ==="
./ift imagens/disco_isoluminante.png imagens/sementes_disco.txt resultados/disco_cinza --cinza --verificar

echo "=== 6. Grafo DIRECIONADO (pesos assimetricos, beta = 0.5) ==="
./ift imagens/objetos_cinza.png imagens/sementes_objetos.txt resultados/objetos_dir --beta 0.5 --verificar --comparar-msf

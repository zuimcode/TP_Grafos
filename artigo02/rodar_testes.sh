#!/bin/sh
# Roda todos os experimentos do artigo 02 e salva as imagens em resultados/
# (compile antes: g++ -O2 -std=c++17 qfz_seg.cpp -o qfz_seg)
cd "$(dirname "$0")" || exit 1
mkdir -p resultados

echo "=== 1. Imagem colorida, extincao por area, 4-vizinhanca ==="
./qfz_seg -i imagens/astronauta.png -t rgb -n 4 -a area -r 10,50,200 -o resultados/astronauta_area --verify

echo "=== 2. Mesma imagem, 8-vizinhanca ==="
./qfz_seg -i imagens/astronauta.png -t rgb -n 8 -a area -r 10,50,200 -o resultados/astronauta_area_adj8 --verify

echo "=== 3. Imagem em cinza, extincao por area ==="
./qfz_seg -i imagens/fotografo.png -t gray -a area -r 10,50,200 -o resultados/fotografo_area --verify

echo "=== 4. Mesma imagem, extincao por dinamica ==="
./qfz_seg -i imagens/fotografo.png -t gray -a dynamics -r 10,50,200 -o resultados/fotografo_dinamica --verify

echo "=== 5. Mesma imagem, extincao por volume ==="
./qfz_seg -i imagens/fotografo.png -t gray -a volume -r 10,50,200 -o resultados/fotografo_volume --verify

echo "=== 6. Mesma imagem, QFZ pura (sem filtro) ==="
./qfz_seg -i imagens/fotografo.png -t gray -a none -r 10,50,200 -o resultados/fotografo_qfz --verify

echo "=== 7. Disco isoluminante em COR ==="
./qfz_seg -i imagens/disco_isoluminante.png -t rgb -a area -r 2 -o resultados/disco_cor --verify

echo "=== 8. Mesmo disco convertido para CINZA ==="
./qfz_seg -i imagens/disco_isoluminante.png -t gray -a area -r 2 -o resultados/disco_cinza --verify

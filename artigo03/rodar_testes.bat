@echo off
REM Roda todos os experimentos da IFT e salva as imagens em resultados\
REM (compile antes: cl /O2 /std:c++17 /EHsc /utf-8 ift.cpp /Fe:ift.exe)
REM entra na pasta onde este .bat esta (evita problemas com pastas com acento)
cd /d "%~dp0"
if not exist resultados mkdir resultados

echo === 1. Imagem em cinza, f_max (watershed por sementes) ===
"%~dp0ift.exe" imagens\objetos_cinza.png imagens\sementes_objetos.txt resultados\objetos_max --verificar --comparar-msf

echo === 2. Mesma imagem, f_soma (Dijkstra classico) ===
"%~dp0ift.exe" imagens\objetos_cinza.png imagens\sementes_objetos.txt resultados\objetos_soma --custo soma --verificar

echo === 3. Mesma imagem, 4-vizinhanca ===
"%~dp0ift.exe" imagens\objetos_cinza.png imagens\sementes_objetos.txt resultados\objetos_adj4 --adj 4 --verificar

echo === 4. Imagem colorida em COR ===
"%~dp0ift.exe" imagens\disco_isoluminante.png imagens\sementes_disco.txt resultados\disco_cor --verificar --comparar-msf

echo === 5. Mesma imagem convertida para CINZA ===
"%~dp0ift.exe" imagens\disco_isoluminante.png imagens\sementes_disco.txt resultados\disco_cinza --cinza --verificar

echo === 6. Grafo DIRECIONADO (pesos assimetricos, beta = 0.5) ===
"%~dp0ift.exe" imagens\objetos_cinza.png imagens\sementes_objetos.txt resultados\objetos_dir --beta 0.5 --verificar --comparar-msf

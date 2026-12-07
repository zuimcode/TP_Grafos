#include <opencv2/opencv.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

struct Aresta {
    int origem;
    int destino;
    float peso;
};

class UnionFind {
private:
    std::vector<int> pai;
    std::vector<int> tamanho;
    std::vector<float> diferencaInterna;

public:
    explicit UnionFind(int quantidade) {
        pai.resize(quantidade);
        tamanho.assign(quantidade, 1);
        diferencaInterna.assign(quantidade, 0.0f);
        std::iota(pai.begin(), pai.end(), 0);
    }

    int find(int elemento) {
        if (pai[elemento] != elemento) {
            pai[elemento] = find(pai[elemento]);
        }
        return pai[elemento];
    }

    bool unite(int a, int b, float peso) {
        a = find(a);
        b = find(b);

        if (a == b) {
            return false;
        }

        // União por tamanho: mantém as árvores do Union-Find menores.
        if (tamanho[a] < tamanho[b]) {
            std::swap(a, b);
        }

        pai[b] = a;
        tamanho[a] += tamanho[b];
        diferencaInterna[a] = peso;
        return true;
    }

    int getTamanho(int elemento) {
        return tamanho[find(elemento)];
    }

    float getDiferencaInterna(int elemento) {
        return diferencaInterna[find(elemento)];
    }

    int quantidadeComponentes() {
        int quantidade = 0;
        for (int i = 0; i < static_cast<int>(pai.size()); ++i) {
            if (find(i) == i) {
                ++quantidade;
            }
        }
        return quantidade;
    }
};

static float calcularPeso(const cv::Mat& imagem,
                          int y1, int x1, int y2, int x2) {
    if (imagem.channels() == 1) {
        const float diferenca =
            static_cast<float>(imagem.at<unsigned char>(y1, x1)) -
            static_cast<float>(imagem.at<unsigned char>(y2, x2));
        return std::abs(diferenca);
    }

    const cv::Vec3b p1 = imagem.at<cv::Vec3b>(y1, x1);
    const cv::Vec3b p2 = imagem.at<cv::Vec3b>(y2, x2);

    const float db = static_cast<float>(p1[0]) - p2[0];
    const float dg = static_cast<float>(p1[1]) - p2[1];
    const float dr = static_cast<float>(p1[2]) - p2[2];

    return std::sqrt(db * db + dg * dg + dr * dr);
}

static std::vector<Aresta> construirGrafo(const cv::Mat& imagem,
                                          int conectividade) {
    const int altura = imagem.rows;
    const int largura = imagem.cols;
    std::vector<Aresta> arestas;

    // Cada aresta nao direcionada e adicionada uma unica vez.
    const int dx8[] = {1, -1, 0, 1};
    const int dy8[] = {0, 1, 1, 1};
    const int dx4[] = {1, 0};
    const int dy4[] = {0, 1};

    const int quantidadeDirecoes = conectividade == 4 ? 2 : 4;

    for (int y = 0; y < altura; ++y) {
        for (int x = 0; x < largura; ++x) {
            const int origem = y * largura + x;

            for (int d = 0; d < quantidadeDirecoes; ++d) {
                const int nx = x + (conectividade == 4 ? dx4[d] : dx8[d]);
                const int ny = y + (conectividade == 4 ? dy4[d] : dy8[d]);

                if (nx < 0 || nx >= largura || ny < 0 || ny >= altura) {
                    continue;
                }

                Aresta aresta;
                aresta.origem = origem;
                aresta.destino = ny * largura + nx;
                aresta.peso = calcularPeso(imagem, y, x, ny, nx);
                arestas.push_back(aresta);
            }
        }
    }

    return arestas;
}

static void segmentar(const cv::Mat& imagem,
                      float k,
                      int tamanhoMinimo,
                      int conectividade,
                      UnionFind& conjuntos,
                      std::vector<Aresta>& arestas) {
    std::sort(arestas.begin(), arestas.end(),
              [](const Aresta& a, const Aresta& b) {
                  return a.peso < b.peso;
              });

    // Etapa principal de Felzenszwalb-Huttenlocher.
    for (const Aresta& aresta : arestas) {
        const int componenteA = conjuntos.find(aresta.origem);
        const int componenteB = conjuntos.find(aresta.destino);

        if (componenteA == componenteB) {
            continue;
        }

        const float limiteA =
            conjuntos.getDiferencaInterna(componenteA) +
            k / conjuntos.getTamanho(componenteA);

        const float limiteB =
            conjuntos.getDiferencaInterna(componenteB) +
            k / conjuntos.getTamanho(componenteB);

        const float limite = std::min(limiteA, limiteB);

        if (aresta.peso <= limite) {
            conjuntos.unite(componenteA, componenteB, aresta.peso);
        }
    }

    // Etapa opcional de pos-processamento para reduzir componentes muito pequenos.
    // As arestas continuam em ordem crescente de peso.
    if (tamanhoMinimo > 1) {
        for (const Aresta& aresta : arestas) {
            const int componenteA = conjuntos.find(aresta.origem);
            const int componenteB = conjuntos.find(aresta.destino);

            if (componenteA == componenteB) {
                continue;
            }

            if (conjuntos.getTamanho(componenteA) < tamanhoMinimo ||
                conjuntos.getTamanho(componenteB) < tamanhoMinimo) {
                conjuntos.unite(componenteA, componenteB, aresta.peso);
            }
        }
    }

    (void)imagem;
    (void)conectividade;
}

static cv::Mat criarImagemSegmentada(const cv::Mat& imagem,
                                     UnionFind& conjuntos) {
    cv::Mat resultado(imagem.size(), CV_8UC3);
    const int quantidadePixels = imagem.rows * imagem.cols;

    std::vector<cv::Vec3b> cores(quantidadePixels, cv::Vec3b(0, 0, 0));
    std::vector<bool> corDefinida(quantidadePixels, false);

    for (int y = 0; y < imagem.rows; ++y) {
        for (int x = 0; x < imagem.cols; ++x) {
            const int pixel = y * imagem.cols + x;
            const int raiz = conjuntos.find(pixel);

            if (!corDefinida[raiz]) {
                unsigned int valor =
                    static_cast<unsigned int>(raiz) * 1234567u + 890123u;
                valor = (valor ^ (valor >> 13)) * 1274126177u;
                valor ^= (valor >> 16);

                cores[raiz] = cv::Vec3b(
                    static_cast<unsigned char>(50 + valor % 206),
                    static_cast<unsigned char>(50 + (valor / 7) % 206),
                    static_cast<unsigned char>(50 + (valor / 17) % 206));
                corDefinida[raiz] = true;
            }

            resultado.at<cv::Vec3b>(y, x) = cores[raiz];
        }
    }

    return resultado;
}

static void mostrarAjuda(const char* programa) {
    std::cout
        << "Uso:\n  " << programa
        << " <imagem_entrada> <imagem_saida> [k] [min_size] [conectividade] [sigma]\n\n"
        << "Parametros opcionais:\n"
        << "  k              Escala do algoritmo (padrao: 300)\n"
        << "  min_size       Tamanho minimo apos a segmentacao (padrao: 20)\n"
        << "  conectividade  4 ou 8 vizinhos (padrao: 8)\n"
        << "  sigma          Suavizacao Gaussiana (padrao: 0.8; use 0 para desativar)\n\n"
        << "Exemplo:\n  " << programa
        << " foto.jpg resultado.png 300 20 8 0.8\n";
}

int main(int argc, char* argv[]) {
    if (argc == 2 && std::string(argv[1]) == "--help") {
        mostrarAjuda(argv[0]);
        return 0;
    }

    if (argc < 3 || argc > 7) {
        mostrarAjuda(argv[0]);
        return 1;
    }

    try {
        const std::string caminhoEntrada = argv[1];
        const std::string caminhoSaida = argv[2];

        const float k = argc >= 4 ? std::stof(argv[3]) : 300.0f;
        const int tamanhoMinimo = argc >= 5 ? std::stoi(argv[4]) : 20;
        const int conectividade = argc >= 6 ? std::stoi(argv[5]) : 8;
        const double sigma = argc >= 7 ? std::stod(argv[6]) : 0.8;

        if (k < 0.0f || tamanhoMinimo < 1 ||
            (conectividade != 4 && conectividade != 8) || sigma < 0.0) {
            throw std::invalid_argument(
                "Parametros invalidos: k >= 0, min_size >= 1, "
                "conectividade 4 ou 8 e sigma >= 0.");
        }

        cv::Mat imagem = cv::imread(caminhoEntrada, cv::IMREAD_UNCHANGED);
        if (imagem.empty()) {
            throw std::runtime_error("Nao foi possivel abrir a imagem: " +
                                     caminhoEntrada);
        }

        if (imagem.channels() == 4) {
            cv::cvtColor(imagem, imagem, cv::COLOR_BGRA2BGR);
        } else if (imagem.channels() != 1 && imagem.channels() != 3) {
            throw std::runtime_error(
                "A imagem deve possuir 1 canal (cinza), 3 canais (BGR) "
                "ou 4 canais (BGRA).");
        }

        if (imagem.depth() != CV_8U) {
            cv::Mat imagemConvertida;
            imagem.convertTo(imagemConvertida, CV_8U);
            imagem = imagemConvertida;
        }

        const auto inicio = std::chrono::steady_clock::now();

        cv::Mat imagemSuavizada;
        if (sigma > 0.0) {
            cv::GaussianBlur(imagem, imagemSuavizada, cv::Size(0, 0),
                             sigma, sigma, cv::BORDER_REPLICATE);
        } else {
            imagemSuavizada = imagem;
        }

        std::vector<Aresta> arestas =
            construirGrafo(imagemSuavizada, conectividade);

        const int quantidadePixels = imagem.rows * imagem.cols;
        UnionFind conjuntos(quantidadePixels);

        segmentar(imagemSuavizada, k, tamanhoMinimo,
                  conectividade, conjuntos, arestas);

        const int quantidadeSegmentos = conjuntos.quantidadeComponentes();
        cv::Mat resultado = criarImagemSegmentada(imagem, conjuntos);

        if (!cv::imwrite(caminhoSaida, resultado)) {
            throw std::runtime_error("Nao foi possivel salvar: " + caminhoSaida);
        }

        const auto fim = std::chrono::steady_clock::now();
        const double tempoMs =
            std::chrono::duration<double, std::milli>(fim - inicio).count();

        std::cout << "\nSegmentacao concluida!\n"
                  << "Dimensoes: " << imagem.cols << " x " << imagem.rows << '\n'
                  << "Pixels: " << quantidadePixels << '\n'
                  << "Arestas: " << arestas.size() << '\n'
                  << "Conectividade: " << conectividade << '\n'
                  << "K: " << k << '\n'
                  << "Tamanho minimo: " << tamanhoMinimo << '\n'
                  << "Sigma: " << sigma << '\n'
                  << "Segmentos encontrados: " << quantidadeSegmentos << '\n'
                  << "Tempo: " << tempoMs << " ms\n"
                  << "Imagem salva em: " << caminhoSaida << "\n\n";
    } catch (const std::exception& erro) {
        std::cerr << "Erro: " << erro.what() << '\n';
        return 1;
    }

    return 0;
}

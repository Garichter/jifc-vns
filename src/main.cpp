#include "jardim.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using jardim::Instancia;
using jardim::Resultado;
using jardim::Setor;
using jardim::Valor;

Instancia lerInstancia(std::istream& entrada) {
    int n, palacio;
    std::int64_t m;
    Valor capacidade;
    if (!(entrada >> n >> m >> palacio >> capacidade) || n <= 0 || m < 0 ||
        palacio < 1 || palacio > n || capacidade < 0 ||
        m > static_cast<std::int64_t>(n) * (n - 1) / 2) {
        throw std::runtime_error("cabecalho invalido (n m p H)");
    }

    Instancia g{palacio - 1, capacidade, std::vector<Setor>(n),
                std::vector<std::vector<int>>(n)};
    Valor esplendorTotal = 0;
    for (auto& s : g.setores) {
        if (!(entrada >> s.esplendor >> s.normal >> s.adicional) ||
            s.esplendor < 0 || s.normal < 0 || s.adicional < 0) {
            throw std::runtime_error("atributos de setor invalidos (e a f)");
        }
        if (s.esplendor > std::numeric_limits<Valor>::max() - esplendorTotal) {
            throw std::runtime_error("soma dos esplendores excede 64 bits com sinal");
        }
        esplendorTotal += s.esplendor;
    }
    for (std::int64_t i = 0; i < m; ++i) {
        int u, v;
        if (!(entrada >> u >> v) || u < 1 || u > n || v < 1 || v > n || u == v) {
            throw std::runtime_error("portao invalido (i j)");
        }
        g.adj[u - 1].push_back(v - 1);
        g.adj[v - 1].push_back(u - 1);
    }
    for (auto& vizinhos : g.adj) {
        std::sort(vizinhos.begin(), vizinhos.end());
        if (std::adjacent_find(vizinhos.begin(), vizinhos.end()) != vizinhos.end()) {
            throw std::runtime_error("portao duplicado");
        }
    }
    entrada >> std::ws;
    if (!entrada.eof()) {
        throw std::runtime_error("dados excedentes apos os portoes");
    }
    return g;
}

double limitePadrao(std::size_t n) {
    if (n <= 100) {
        return 60;
    }
    return n <= 1000 ? 180 : 600;
}

void escreverResultado(const std::string& arquivo, std::uint32_t semente, double limite,
                       const Resultado& r) {
    std::cout << '"';
    for (char c : arquivo) {
        if (c == '"') {
            std::cout << '"';
        }
        std::cout << c;
    }
    std::cout << '"' << ',' << semente << ',' << limite << ',' << r.segundos << ','
              << r.parada << ',' << r.ciclosSemMelhora << ',' << r.melhorias << ',';
    if (r.melhor) {
        std::cout << r.melhor->esplendor() << ',' << r.melhor->agua() << ','
                  << r.melhor->selecionados().size() << ',';
        const char* separador = "";
        for (int v : r.melhor->selecionados()) {
            std::cout << separador << v + 1;
            separador = " ";
        }
    } else {
        std::cout << ",,,";
    }
    std::cout << '\n' << std::flush;
}

void uso(std::ostream& saida) {
    saida << "Uso: jardim [--seed N] [--time SEGUNDOS] instancia.dat [outra.dat ...]\n"
          << "Sem --seed, executa as dez sementes de 42 a 51. Use - para ler da entrada padrao.\n";
}
} // namespace

int main(int argc, char* argv[]) {
    try {
        std::vector<std::string> arquivos;
        std::optional<std::uint32_t> semente;
        std::optional<double> limite;
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--help" || arg == "-h") {
                uso(std::cout);
                return 0;
            }
            if (arg == "--seed" || arg == "--time") {
                if (++i == argc) {
                    throw std::runtime_error("faltou um valor para " + arg);
                }
                const std::string valor = argv[i];
                if (arg == "--seed") {
                    std::uint32_t numero;
                    const char* fim = valor.data() + valor.size();
                    const auto conversao = std::from_chars(valor.data(), fim, numero);
                    if (conversao.ec != std::errc{} || conversao.ptr != fim) {
                        throw std::runtime_error("semente deve ser um inteiro de 0 a 4294967295");
                    }
                    semente = numero;
                } else {
                    std::size_t lidos = 0;
                    const double numero = std::stod(valor, &lidos);
                    if (lidos != valor.size() || !std::isfinite(numero) || numero <= 0) {
                        throw std::runtime_error("limite deve ser um numero positivo e finito");
                    }
                    limite = numero;
                }
            } else if (arg.rfind("--", 0) == 0) {
                throw std::runtime_error("opcao desconhecida: " + arg);
            } else {
                arquivos.push_back(arg);
            }
        }
        if (arquivos.empty()) {
            uso(std::cerr);
            return 1;
        }

        std::cout << std::setprecision(9)
                  << "instancia,semente,limite_s,tempo_s,parada,ciclos_sem_melhora,"
                     "melhorias_vns,esplendor,agua_robusta,num_setores,setores\n";
        for (const auto& nome : arquivos) {
            try {
                std::ifstream arquivo;
                if (nome != "-") {
                    arquivo.open(nome);
                    if (!arquivo) {
                        throw std::runtime_error("nao foi possivel abrir a instancia");
                    }
                }
                const auto g = lerInstancia(nome == "-" ? std::cin : arquivo);
                const double segundos = limite.value_or(limitePadrao(g.setores.size()));
                const auto primeira = semente.value_or(42);
                const int repeticoes = semente ? 1 : 10;
                for (int i = 0; i < repeticoes; ++i) {
                    const auto atual = primeira + static_cast<std::uint32_t>(i);
                    escreverResultado(nome, atual, segundos, jardim::resolverVns(g, atual, segundos));
                }
            } catch (const std::exception& erro) {
                throw std::runtime_error(nome + ": " + erro.what());
            }
        }
    } catch (const std::exception& erro) {
        std::cerr << "Erro: " << erro.what() << '\n';
        return 1;
    }
    return 0;
}

#include "jardim.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace {
using jardim::Instancia;
using jardim::Resultado;
using jardim::Setor;
using jardim::Valor;

Instancia lerInstancia(std::istream& entrada) {
    int n, m, palacio;
    Valor capacidade;
    entrada >> n >> m >> palacio >> capacidade;

    Instancia g{palacio - 1, capacidade, std::vector<Setor>(n),
                std::vector<std::vector<int>>(n)};
    for (Setor& s : g.setores) {
        entrada >> s.esplendor >> s.normal >> s.adicional;
    }
    for (int i = 0; i < m; ++i) {
        int u, v;
        entrada >> u >> v;
        g.adj[u - 1].push_back(v - 1);
        g.adj[v - 1].push_back(u - 1);
    }
    for (auto& vizinhos : g.adj) {
        std::sort(vizinhos.begin(), vizinhos.end());
    }
    return g;
}

double limitePadrao(std::size_t n) {
    if (n <= 100) {
        return 60.0;
    }
    return n <= 1000 ? 180.0 : 600.0;
}

std::string formatarLinha(std::uint32_t semente, double limite, const Resultado& r) {
    std::ostringstream out;
    out << std::setprecision(9) << semente << ',' << limite << ',' << r.segundos << ','
        << r.parada << ',' << r.ciclosSemMelhora << ',' << r.melhorias << ',';
    if (r.melhor) {
        out << r.esplendorInicial << ',' << r.melhor->esplendor() << ',' << r.melhor->agua() << ','
            << r.melhor->selecionados().size() << ',';
        const char* sep = "";
        for (int v : r.melhor->selecionados()) {
            out << sep << v + 1;
            sep = " ";
        }
    } else {
        out << ",,,,";
    }
    out << '\n';
    return out.str();
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Uso: jardim arquivo_saida [--seed N] [--time SEGUNDOS] < instancia.dat\n";
        return 1;
    }

    std::string caminhoSaida = argv[1];
    std::optional<std::uint32_t> semente;
    std::optional<double> limite;

    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--seed" && i + 1 < argc) {
            semente = static_cast<std::uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--time" && i + 1 < argc) {
            limite = std::stod(argv[++i]);
        }
    }

    Instancia g = lerInstancia(std::cin);
    double segundos = limite.value_or(limitePadrao(g.setores.size()));
    std::uint32_t primeira = semente.value_or(42);
    int repeticoes = semente ? 1 : 10;

    std::ofstream saida(caminhoSaida);
    const char* cabecalho =
        "semente,limite_s,tempo_s,parada,ciclos_sem_melhora,"
        "melhorias_vns,esplendor_inicial,esplendor,agua_robusta,num_setores,setores\n";
    std::cout << cabecalho;
    saida << cabecalho;

    for (int i = 0; i < repeticoes; ++i) {
        std::uint32_t atual = primeira + static_cast<std::uint32_t>(i);
        std::string linha = formatarLinha(atual, segundos, jardim::resolverVns(g, atual, segundos));
        std::cout << linha << std::flush;
        saida << linha << std::flush;
    }
    return 0;
}

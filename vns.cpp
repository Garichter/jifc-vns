#include "jardim.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <random>
#include <tuple>
#include <utility>

namespace jardim {
namespace {

constexpr int maxSetoresCaminho = 3;
constexpr std::size_t maxDestinos = 20;
constexpr int maxCiclosSemMelhora = 100;

// DFS iterativa de Tarjan no subgrafo induzido. O palácio nunca é removido.
std::vector<int> removiveis(const Solucao& sol, const Prazo& prazo) {
    const auto& g = sol.grafo();
    const auto n = g.setores.size();
    struct Quadro {
        int v;
        int pai;
        std::size_t proximo = 0;
    };
    std::vector<int> descoberta(n, -1), baixo(n);
    std::vector<bool> articulacao(n);
    std::vector<Quadro> pilha{{g.palacio, -1}};
    descoberta[g.palacio] = baixo[g.palacio] = 0;
    int ordem = 1;

    while (!pilha.empty()) {
        if (prazo.acabou()) {
            return {};
        }
        auto& quadro = pilha.back();
        const auto [v, pai, proximo] = quadro;
        if (proximo == g.adj[v].size()) {
            pilha.pop_back();
            if (pai >= 0) {
                baixo[pai] = std::min(baixo[pai], baixo[v]);
                if (baixo[v] >= descoberta[pai]) {
                    articulacao[pai] = true;
                }
            }
            continue;
        }
        const int u = g.adj[v][quadro.proximo++];
        if (!sol.contem(u) || u == pai) {
            continue;
        }
        if (descoberta[u] < 0) {
            descoberta[u] = baixo[u] = ordem++;
            pilha.push_back({u, v});
        } else {
            baixo[v] = std::min(baixo[v], descoberta[u]);
        }
    }

    std::vector<int> setores;
    for (int v : sol.selecionados()) {
        if (prazo.acabou()) {
            return {};
        }
        if (v != g.palacio && !articulacao[v]) {
            setores.push_back(v);
        }
    }
    return setores;
}

// Movimentos de melhoria do VND.
bool melhorarAdicao(Solucao& sol, const Prazo& prazo) {
    const auto& g = sol.grafo();
    const Valor segundo = sol.maioresAdicionais().second;
    const Valor folga = g.capacidade - sol.agua();
    for (int v : sol.fronteira()) {
        if (prazo.acabou()) {
            break;
        }
        if (g.setores[v].esplendor > 0 && sol.custoViavel(v, segundo, folga)) {
            sol.adicionar(v);
            return true;
        }
    }
    return false;
}

struct Troca {
    int sai;
    int entra;
};

// O visitante retorna true para encerrar a enumeração após encontrar uma troca.
template <typename Visitante>
void enumerarTrocas(Solucao& sol, const Prazo& prazo, bool exigirMelhora, Visitante visitar) {
    const auto& g = sol.grafo();
    for (int u : removiveis(sol, prazo)) {
        if (prazo.acabou()) {
            return;
        }
        sol.remover(u);
        const Valor segundo = sol.maioresAdicionais().second;
        const Valor folga = g.capacidade - sol.agua();
        bool parar = false;
        for (int v : sol.fronteira()) {
            if (prazo.acabou()) {
                parar = true;
                break;
            }
            if (v != u && (!exigirMelhora || g.setores[v].esplendor > g.setores[u].esplendor) &&
                sol.custoViavel(v, segundo, folga) && visitar(Troca{u, v})) {
                parar = true;
                break;
            }
        }
        sol.adicionar(u);
        if (parar) {
            return;
        }
    }
}

void aplicarTroca(Solucao& sol, Troca troca) {
    sol.remover(troca.sai);
    sol.adicionar(troca.entra);
}

bool melhorarTroca(Solucao& sol, const Prazo& prazo) {
    std::optional<Troca> escolha;
    enumerarTrocas(sol, prazo, true, [&](Troca troca) {
        escolha = troca;
        return true;
    });
    if (!escolha) {
        return false;
    }
    aplicarTroca(sol, *escolha);
    return true;
}

bool melhorarCaminho(Solucao& sol, const Prazo& prazo) {
    const auto& g = sol.grafo();
    const auto n = g.setores.size();
    std::vector<int> distancia(n, -1), predecessor(n, -1);
    std::vector<int> fila, destinos;
    for (int v : sol.selecionados()) {
        if (prazo.acabou()) {
            return false;
        }
        fila.push_back(v);
        distancia[v] = 0;
    }
    for (std::size_t i = 0; i < fila.size(); ++i) {
        const int u = fila[i];
        if (distancia[u] == maxSetoresCaminho) {
            break;
        }
        for (int v : g.adj[u]) {
            if (prazo.acabou()) {
                return false;
            }
            if (distancia[v] >= 0) {
                continue;
            }
            distancia[v] = distancia[u] + 1;
            predecessor[v] = u;
            fila.push_back(v);
            if (distancia[v] >= 2 && g.setores[v].esplendor > 0) {
                destinos.push_back(v);
            }
        }
    }

    const auto quantidade = std::min(maxDestinos, destinos.size());
    const auto fim = destinos.begin() + quantidade;
    std::partial_sort(destinos.begin(), fim, destinos.end(), [&](int u, int v) {
        const auto& a = g.setores[u];
        const auto& b = g.setores[v];
        return std::tuple{-a.esplendor, a.adicional, a.normal, u} <
               std::tuple{-b.esplendor, b.adicional, b.normal, v};
    });

    for (auto it = destinos.begin(); it != fim; ++it) {
        if (prazo.acabou()) {
            return false;
        }
        int caminho[maxSetoresCaminho];
        const int tamanho = distancia[*it];
        int v = *it;
        for (int i = tamanho - 1; i >= 0; --i) {
            caminho[i] = v;
            v = predecessor[v];
        }

        auto [primeiro, segundo] = sol.maioresAdicionais();
        Valor folga = g.capacidade - sol.agua();
        int i = 0;
        for (; i < tamanho; ++i) {
            v = caminho[i];
            const auto custo = sol.custoViavel(v, segundo, folga);
            if (!custo) {
                break;
            }
            folga -= *custo;
            const Valor adicional = g.setores[v].adicional;
            segundo = std::max(segundo, std::min(primeiro, adicional));
            primeiro = std::max(primeiro, adicional);
        }
        if (i == tamanho) {
            for (int j = 0; j < tamanho; ++j) {
                sol.adicionar(caminho[j]);
            }
            return true;
        }
    }
    return false;
}

void vnd(Solucao& sol, const Prazo& prazo) {
    using Vizinhanca = bool (*)(Solucao&, const Prazo&);
    constexpr Vizinhanca vizinhancas[]{melhorarAdicao, melhorarTroca, melhorarCaminho};
    for (std::size_t j = 0; j < std::size(vizinhancas) && !prazo.acabou();) {
        j = vizinhancas[j](sol, prazo) ? 0 : j + 1;
    }
}

// k = 1 sorteia uma remoção segura. k = 2 sorteia entre todas as trocas viáveis.
bool perturbar(Solucao& sol, int k, const Prazo& prazo, std::mt19937& rng) {
    if (k == 1) {
        const auto candidatos = removiveis(sol, prazo);
        if (candidatos.empty() || prazo.acabou()) {
            return false;
        }
        std::uniform_int_distribution<std::size_t> sortear(0, candidatos.size() - 1);
        sol.remover(candidatos[sortear(rng)]);
        return true;
    }

    std::optional<Troca> escolha;
    std::uint64_t total = 0;
    enumerarTrocas(sol, prazo, false, [&](Troca troca) {
        // A q-ésima troca substitui a amostra com probabilidade 1/q.
        std::uniform_int_distribution<std::uint64_t> sortear(1, ++total);
        if (sortear(rng) == 1) {
            escolha = troca;
        }
        return false;
    });
    if (!escolha || prazo.acabou()) {
        return false;
    }
    aplicarTroca(sol, *escolha);
    return true;
}

} // namespace

Resultado resolverVns(const Instancia& g, std::uint32_t semente, double limite) {
    const Prazo prazo{Relogio::now(), limite};
    std::mt19937 rng(semente);
    Resultado resultado;
    resultado.melhor = construirGulosa(g, prazo);
    if (resultado.melhor) {
        auto& melhor = *resultado.melhor;
        vnd(melhor, prazo);
        int k = 1;
        while (!prazo.acabou() && resultado.ciclosSemMelhora < maxCiclosSemMelhora) {
            Solucao tentativa = melhor;
            if (perturbar(tentativa, k, prazo, rng)) {
                vnd(tentativa, prazo);
                if (tentativa.esplendor() > melhor.esplendor()) {
                    melhor = std::move(tentativa);
                    ++resultado.melhorias;
                    resultado.ciclosSemMelhora = 0;
                    k = 1;
                    continue;
                }
            }
            if (prazo.acabou()) {
                break;
            }
            if (++k > 2) {
                k = 1;
                ++resultado.ciclosSemMelhora;
            }
        }
        resultado.parada = resultado.ciclosSemMelhora == maxCiclosSemMelhora
                               ? "estagnacao"
                               : "tempo";
    }
    resultado.segundos = prazo.segundos();
    return resultado;
}

} // namespace jardim

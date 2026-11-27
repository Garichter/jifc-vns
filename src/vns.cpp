#include "jardim.hpp"

#include <algorithm>
#include <cstddef>
#include <random>
#include <tuple>
#include <utility>
#include <vector>

namespace jardim {
namespace {

constexpr int maxSetoresCaminho = 3;
constexpr std::size_t maxDestinos = 20;
constexpr int maxCiclosSemMelhora = 100;

struct Troca {
    int sai;
    int entra;
};

// DFS iterativa de Tarjan no subgrafo induzido para achar setores que não são articulação.
std::vector<int> removiveis(const Solucao& sol, const Prazo& prazo) {
    const Instancia& g = sol.grafo();
    std::size_t n = g.setores.size();
    struct Quadro {
        int v;
        int pai;
        std::size_t proximo = 0;
    };

    std::vector<int> descoberta(n, -1), baixo(n);
    std::vector<bool> articulacao(n, false);
    std::vector<Quadro> pilha{{g.palacio, -1, 0}};
    descoberta[g.palacio] = baixo[g.palacio] = 0;
    int ordem = 1;

    while (!pilha.empty()) {
        if (prazo.acabou()) {
            return {};
        }
        Quadro& q = pilha.back();
        int v = q.v;
        if (q.proximo == g.adj[v].size()) {
            int pai = q.pai;
            pilha.pop_back();
            if (pai >= 0) {
                baixo[pai] = std::min(baixo[pai], baixo[v]);
                if (baixo[v] >= descoberta[pai]) {
                    articulacao[pai] = true;
                }
            }
            continue;
        }
        int u = g.adj[v][q.proximo++];
        if (!sol.contem(u) || u == q.pai) {
            continue;
        }
        if (descoberta[u] < 0) {
            descoberta[u] = baixo[u] = ordem++;
            pilha.push_back({u, v, 0});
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

bool melhorarAdicao(Solucao& sol, const Prazo& prazo) {
    const Instancia& g = sol.grafo();
    Valor segundo = sol.maioresAdicionais().second;
    Valor folga = g.capacidade - sol.agua();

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

// Percorre trocas viáveis (u sai, v entra). Se visitar(Troca) retornar true, encerra a busca.
template <typename Visitante>
void enumerarTrocas(Solucao& sol, const Prazo& prazo, bool exigirMelhora, Visitante visitar) {
    const Instancia& g = sol.grafo();
    for (int u : removiveis(sol, prazo)) {
        if (prazo.acabou()) {
            return;
        }
        sol.remover(u);
        Valor segundo = sol.maioresAdicionais().second;
        Valor folga = g.capacidade - sol.agua();
        bool parar = false;

        for (int v : sol.fronteira()) {
            if (prazo.acabou()) {
                parar = true;
                break;
            }
            bool melhora = !exigirMelhora || g.setores[v].esplendor > g.setores[u].esplendor;
            if (v != u && melhora && sol.custoViavel(v, segundo, folga) && visitar(Troca{u, v})) {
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

bool melhorarTroca(Solucao& sol, const Prazo& prazo) {
    std::optional<Troca> escolha;
    enumerarTrocas(sol, prazo, true, [&](Troca t) {
        escolha = t;
        return true;
    });
    if (!escolha) {
        return false;
    }
    sol.remover(escolha->sai);
    sol.adicionar(escolha->entra);
    return true;
}

bool melhorarCaminho(Solucao& sol, const Prazo& prazo) {
    const Instancia& g = sol.grafo();
    std::size_t n = g.setores.size();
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
        int u = fila[i];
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

    auto fim = destinos.begin() + std::min(maxDestinos, destinos.size());
    std::partial_sort(destinos.begin(), fim, destinos.end(), [&](int u, int v) {
        const Setor& a = g.setores[u];
        const Setor& b = g.setores[v];
        return std::tuple{-a.esplendor, a.adicional, a.normal, u} <
               std::tuple{-b.esplendor, b.adicional, b.normal, v};
    });

    for (auto it = destinos.begin(); it != fim; ++it) {
        if (prazo.acabou()) {
            return false;
        }
        int caminho[maxSetoresCaminho];
        int tamanho = distancia[*it];
        for (int v = *it, i = tamanho - 1; i >= 0; --i) {
            caminho[i] = v;
            v = predecessor[v];
        }

        auto [primeiro, segundo] = sol.maioresAdicionais();
        Valor folga = g.capacidade - sol.agua();
        bool viavel = true;
        for (int i = 0; i < tamanho; ++i) {
            int v = caminho[i];
            auto custo = sol.custoViavel(v, segundo, folga);
            if (!custo) {
                viavel = false;
                break;
            }
            folga -= *custo;
            Valor adicional = g.setores[v].adicional;
            segundo = std::max(segundo, std::min(primeiro, adicional));
            primeiro = std::max(primeiro, adicional);
        }
        if (viavel) {
            for (int i = 0; i < tamanho; ++i) {
                sol.adicionar(caminho[i]);
            }
            return true;
        }
    }
    return false;
}

void vnd(Solucao& sol, const Prazo& prazo) {
    int j = 1;
    while (j <= 3 && !prazo.acabou()) {
        bool melhorou = false;
        if (j == 1) {
            melhorou = melhorarAdicao(sol, prazo);
        } else if (j == 2) {
            melhorou = melhorarTroca(sol, prazo);
        } else {
            melhorou = melhorarCaminho(sol, prazo);
        }
        j = melhorou ? 1 : j + 1;
    }
}

// k = 1: remoção segura uniforme; k = 2: troca viável uniforme (amostragem por reservatório).
bool perturbar(Solucao& sol, int k, const Prazo& prazo, std::mt19937& rng) {
    if (k == 1) {
        auto candidatos = removiveis(sol, prazo);
        if (candidatos.empty() || prazo.acabou()) {
            return false;
        }
        std::uniform_int_distribution<std::size_t> sortear(0, candidatos.size() - 1);
        sol.remover(candidatos[sortear(rng)]);
        return true;
    }

    std::optional<Troca> escolha;
    std::uint64_t total = 0;
    enumerarTrocas(sol, prazo, false, [&](Troca t) {
        std::uniform_int_distribution<std::uint64_t> sortear(1, ++total);
        if (sortear(rng) == 1) {
            escolha = t;
        }
        return false;
    });
    if (!escolha || prazo.acabou()) {
        return false;
    }
    sol.remover(escolha->sai);
    sol.adicionar(escolha->entra);
    return true;
}

} // namespace

Resultado resolverVns(const Instancia& g, std::uint32_t semente, double limite) {
    Prazo prazo{Relogio::now(), limite};
    std::mt19937 rng(semente);
    Resultado res;
    res.melhor = construirGulosa(g, prazo);
    if (!res.melhor) {
        res.segundos = prazo.segundos();
        return res;
    }

    Solucao& melhor = *res.melhor;
    res.esplendorInicial = melhor.esplendor();
    vnd(melhor, prazo);

    int k = 1;
    while (!prazo.acabou() && res.ciclosSemMelhora < maxCiclosSemMelhora) {
        Solucao tentativa = melhor;
        if (perturbar(tentativa, k, prazo, rng)) {
            vnd(tentativa, prazo);
            if (tentativa.esplendor() > melhor.esplendor()) {
                melhor = std::move(tentativa);
                ++res.melhorias;
                res.ciclosSemMelhora = 0;
                k = 1;
                continue;
            }
        }
        if (prazo.acabou()) {
            break;
        }
        if (++k > 2) {
            k = 1;
            ++res.ciclosSemMelhora;
        }
    }

    res.parada = (res.ciclosSemMelhora == maxCiclosSemMelhora) ? "estagnacao" : "tempo";
    res.segundos = prazo.segundos();
    return res;
}

} // namespace jardim

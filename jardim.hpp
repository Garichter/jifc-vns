#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace jardim {

using Valor = std::int64_t;
using Relogio = std::chrono::steady_clock;

struct Setor {
    Valor esplendor;
    Valor normal;
    Valor adicional;
};

struct Instancia {
    int palacio;
    Valor capacidade;
    std::vector<Setor> setores;
    std::vector<std::vector<int>> adj;
};

struct Prazo {
    Relogio::time_point inicio;
    double limite;

    double segundos() const {
        return std::chrono::duration<double>(Relogio::now() - inicio).count();
    }
    bool acabou() const { return segundos() >= limite; }
};

class Solucao {
public:
    explicit Solucao(const Instancia& g)
        : g_(&g), dentro_(g.setores.size()), vizinhosSelecionados_(g.setores.size()) {}

    const Instancia& grafo() const { return *g_; }
    bool contem(int v) const { return dentro_[v]; }
    Valor esplendor() const { return esplendor_; }
    const std::set<int>& selecionados() const { return selecionados_; }
    const std::set<int>& fronteira() const { return fronteira_; }

    std::pair<Valor, Valor> maioresAdicionais() const {
        if (adicionais_.empty()) {
            return {0, 0};
        }
        auto it = adicionais_.rbegin();
        const Valor primeiro = it->first;
        ++it;
        const Valor segundo = it == adicionais_.rend() ? 0 : it->first;
        return {primeiro, segundo};
    }

    Valor agua() const {
        const auto [primeiro, segundo] = maioresAdicionais();
        return aguaNormal_ + primeiro + segundo;
    }

    // Recebe o segundo maior adicional e a folga do conjunto de partida.
    std::optional<Valor> custoViavel(int v, Valor segundo, Valor folga) const {
        const auto& s = g_->setores[v];
        const Valor extra = std::max(Valor{0}, s.adicional - segundo);
        if (extra > folga || s.normal > folga - extra) {
            return std::nullopt;
        }
        return s.normal + extra;
    }

    void adicionar(int v) {
        const auto& s = g_->setores[v];
        dentro_[v] = true;
        selecionados_.insert(v);
        fronteira_.erase(v);
        aguaNormal_ += s.normal;
        esplendor_ += s.esplendor;
        adicionais_.emplace(s.adicional, v);
        for (int u : g_->adj[v]) {
            if (++vizinhosSelecionados_[u] == 1 && !contem(u)) {
                fronteira_.insert(u);
            }
        }
    }

    void remover(int v) {
        const auto& s = g_->setores[v];
        dentro_[v] = false;
        selecionados_.erase(v);
        aguaNormal_ -= s.normal;
        esplendor_ -= s.esplendor;
        adicionais_.erase({s.adicional, v});
        if (vizinhosSelecionados_[v] > 0) {
            fronteira_.insert(v);
        }
        for (int u : g_->adj[v]) {
            if (--vizinhosSelecionados_[u] == 0) {
                fronteira_.erase(u);
            }
        }
    }

private:
    const Instancia* g_;
    std::vector<bool> dentro_;
    std::vector<int> vizinhosSelecionados_;
    std::set<int> selecionados_;
    std::set<int> fronteira_;
    // O ID distingue setores com o mesmo consumo adicional.
    std::set<std::pair<Valor, int>> adicionais_;
    Valor aguaNormal_ = 0;
    Valor esplendor_ = 0;
};

struct Resultado {
    std::optional<Solucao> melhor;
    double segundos = 0;
    int ciclosSemMelhora = 0;
    std::uint64_t melhorias = 0;
    const char* parada = "inviavel";
};

std::optional<Solucao> construirGulosa(const Instancia& g, const Prazo& prazo);
Resultado resolverVns(const Instancia& g, std::uint32_t semente, double limite);

} // namespace jardim

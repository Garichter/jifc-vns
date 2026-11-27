#include "jardim.hpp"

#include <algorithm>
#include <tuple>

namespace jardim {
namespace {

// Compara frações não negativas sem multiplicar valores de 64 bits.
int compararFracoes(Valor a, Valor b, Valor c, Valor d) {
    int sentido = 1;
    for (;;) {
        const Valor quocienteA = a / b;
        const Valor quocienteB = c / d;
        if (quocienteA != quocienteB) {
            return quocienteA > quocienteB ? sentido : -sentido;
        }
        const Valor r = a % b;
        const Valor s = c % d;
        if (r == 0 || s == 0) {
            return r == s ? 0 : (r == 0 ? -sentido : sentido);
        }
        // Com partes inteiras iguais, comparar os recíprocos dos restos inverte a ordem.
        a = b;
        b = r;
        c = d;
        d = s;
        sentido = -sentido;
    }
}

bool prefereGuloso(const Instancia& g, int v, Valor custo, int melhor, Valor outroCusto) {
    const auto& s = g.setores[v];
    const auto& outro = g.setores[melhor];
    const bool infinito = custo == 0 && s.esplendor > 0;
    const bool outroInfinito = outroCusto == 0 && outro.esplendor > 0;
    if (infinito != outroInfinito) {
        return infinito;
    }
    if (!infinito) {
        const int comparacao = compararFracoes(s.esplendor, std::max(Valor{1}, custo),
                                               outro.esplendor, std::max(Valor{1}, outroCusto));
        if (comparacao != 0) {
            return comparacao > 0;
        }
    }
    return std::tuple{-s.esplendor, custo, s.adicional, v} <
           std::tuple{-outro.esplendor, outroCusto, outro.adicional, melhor};
}

} // namespace

std::optional<Solucao> construirGulosa(const Instancia& g, const Prazo& prazo) {
    Solucao sol(g);
    if (!sol.custoViavel(g.palacio, 0, g.capacidade)) {
        return std::nullopt;
    }
    sol.adicionar(g.palacio);
    while (!prazo.acabou()) {
        const Valor segundo = sol.maioresAdicionais().second;
        const Valor folga = g.capacidade - sol.agua();
        int melhor = -1;
        Valor melhorCusto = 0;
        for (int v : sol.fronteira()) {
            if (prazo.acabou()) {
                return sol;
            }
            const auto custo = sol.custoViavel(v, segundo, folga);
            if (custo && (melhor < 0 || prefereGuloso(g, v, *custo, melhor, melhorCusto))) {
                melhor = v;
                melhorCusto = *custo;
            }
        }
        if (melhor < 0) {
            break;
        }
        sol.adicionar(melhor);
    }
    return sol;
}

} // namespace jardim

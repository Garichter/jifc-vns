"""Modelo linear inteiro para o Jardim Imperial das Flores Caprichosas (HiGHS).

Formulação matemática implementada (equivalente às equações 24 a 32 da proposta):

Conjuntos e parâmetros:
  - S = {0, ..., n - 1}: setores do jardim, com Palácio Imperial em p in S
  - E: portões não direcionados {u, v}; A = {(u, v), (v, u) : {u, v} in E}: arcos
  - e_i >= 0: esplendor do setor i
  - a_i >= 0: consumo normal de água do setor i
  - f_i >= 0: consumo adicional de água do setor i em florescimento caprichoso
  - H >= 0: capacidade hídrica do aqueduto
  - M: limite superior fortalecido para o fluxo máximo (maior quantidade de setores
       i != p de menor consumo a_i que cabem na folga H - (a_p + f_p); substitui n - 1)

Variáveis de decisão:
  - x_i in {0, 1} para i in S: 1 se o setor i é cultivado, 0 caso contrário (31)
  - q_{ij} in [0, M] para (i, j) in A: fluxo artificial de conectividade no arco (i, j) (32)
    (contínuas pela unimodularidade total do subproblema de fluxo para x binário fixo)
  - z >= 0 e w_i >= 0 para i in S: variáveis duais da restrição robusta de capacidade
    hídrica para até 2 setores em florescimento simultâneo (Bertsimas & Sim, 2004)

Objetivo (24):
  max  sum_{i in S} e_i * x_i

Restrições:
  1. Cultivo obrigatório e viabilidade do palácio (25):
       x_p = 1   (se a_p + f_p > H, impõe-se também x_p = 0, tornando o modelo inviável)

  2. Conservação de fluxo artificial em cada setor i != p (28):
       sum_{j : (j, i) in A} q_{ji} - sum_{j : (i, j) in A} q_{ij} - x_i = 0,   para todo i in S \ {p}
     (a equação 27 no palácio é a soma negada das equações 28 e é omitida por redundância linear)

  3. Bloqueio de retorno ao palácio e capacidade anti-simétrica nos portões (29)--(30):
       q_{ip} = 0,                        para todo (i, p) in A
       q_{uv} + q_{vu} - M * x_u <= 0,    para todo {u, v} in E
       q_{uv} + q_{vu} - M * x_v <= 0,    para todo {u, v} in E

  4. Capacidade hídrica robusta (dual exato da família quadrática de cenários 26):
       sum_{i in S} a_i * x_i + 2 * z + sum_{i in S} w_i <= H
       f_i * x_i - z - w_i <= 0,          para todo i in S com f_i > 0
"""
import argparse
import json
import math
from pathlib import Path
import sys
from time import perf_counter
import highspy


class HighsSemConsole(highspy.Highs):
    def enableCallbacks(self):
        self.setOptionValue("log_to_console", False)
        super().enableCallbacks()


def ler_instancia():
    dados = iter(map(int, sys.stdin.read().split()))
    n, m, palacio, capacidade = (next(dados) for _ in range(4))
    setores = [tuple(next(dados) for _ in range(3)) for _ in range(n)]
    arestas = [(next(dados) - 1, next(dados) - 1) for _ in range(m)]
    return n, palacio - 1, capacidade, setores, arestas


def calcular_fluxo_maximo(n, palacio, capacidade, setores):
    """Maior quantidade de setores além do palácio que cabem na capacidade hídrica."""
    _, agua_palacio, flor_palacio = setores[palacio]
    acumulado = agua_palacio + flor_palacio
    max_setores = 0
    consumos_normais = sorted(setores[i][1] for i in range(n) if i != palacio)
    for normal in consumos_normais:
        if acumulado + normal > capacidade:
            break
        acumulado += normal
        max_setores += 1
    return max_setores


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("saida", type=Path, help="Arquivo da solucao; instancia via stdin.")
    parser.add_argument("--time-limit", type=float, default=600)
    parser.add_argument("--mip-rel-gap", type=float, default=0)
    parser.add_argument("--threads", type=int, default=1)
    args = parser.parse_args()

    n, palacio, capacidade, setores, arestas = ler_instancia()
    esplendor = [s[0] for s in setores]
    normal = [s[1] for s in setores]
    adicional = [s[2] for s in setores]

    args.saida.parent.mkdir(parents=True, exist_ok=True)
    h = HighsSemConsole()
    h.setOptionValue("time_limit", args.time_limit)
    h.setOptionValue("mip_rel_gap", args.mip_rel_gap)
    h.setOptionValue("mip_abs_gap", 0.0)
    h.setOptionValue("threads", args.threads)
    h.setOptionValue("log_file", f"{args.saida}.log")

    M = calcular_fluxo_maximo(n, palacio, capacidade, setores)
    arcos = [(i, j) for u, v in arestas for i, j in ((u, v), (v, u))]

    # Variáveis de decisão: x[i] binária (setor cultivado), q[i, j] fluxo, z e w[i] dual hídrico.
    x = h.addVariables(n, ub=1, type=highspy.HighsVarType.kInteger)
    q = h.addVariables(arcos, ub=M)
    z = h.addVariable()
    w = h.addVariables(n)

    # O palácio deve ser cultivado (25).
    h.changeColBounds(palacio, 1.0, 1.0)

    entradas = [[] for _ in range(n)]
    saidas = [[] for _ in range(n)]
    for (i, j), fluxo in q.items():
        saidas[i].append(fluxo)
        entradas[j].append(fluxo)

    restricoes = []
    if normal[palacio] + adicional[palacio] > capacidade:
        restricoes.append(x[palacio] == 0)

    # Conservação de fluxo artificial para conectividade ao palácio (28).
    for i in range(n):
        if i != palacio:
            restricoes.append(sum(entradas[i], 0 * x[i]) - sum(saidas[i]) - x[i] == 0)

    # Capacidade dos arcos somente entre setores cultivados (29)--(30).
    for u, v in arestas:
        if v == palacio:
            restricoes.append(q[u, v] == 0)
        elif u == palacio:
            restricoes.append(q[v, u] == 0)
        restricoes.append(q[u, v] + q[v, u] - M * x[u] <= 0)
        restricoes.append(q[u, v] + q[v, u] - M * x[v] <= 0)

    # Capacidade hídrica robusta para até dois setores em florescimento (26).
    agua_normal = sum(normal[i] * x[i] for i in range(n))
    agua_florescimento = 2 * z + sum(w[i] for i in range(n))
    restricoes.append(agua_normal + agua_florescimento <= capacidade)
    for i in range(n):
        if adicional[i] > 0:
            restricoes.append(adicional[i] * x[i] - z - w[i] <= 0)

    h.addConstrs(restricoes)

    inicio = perf_counter()
    h.maximize(sum(esplendor[i] * x[i] for i in range(n)))
    tempo = perf_counter() - inicio

    info = h.getInfo()
    viavel = info.primal_solution_status == highspy.SolutionStatus.kSolutionStatusFeasible
    escolhidos = [i for i in range(n) if h.val(x[i]) > 0.5] if viavel else []

    resultado = {
        "status": h.modelStatusToString(h.getModelStatus()),
        "esplendor": sum(esplendor[i] for i in escolhidos) if viavel else None,
        "setores": [i + 1 for i in escolhidos] if viavel else None,
        "melhor_limite": info.mip_dual_bound if math.isfinite(info.mip_dual_bound) else None,
        "gap_relativo": info.mip_gap if math.isfinite(info.mip_gap) else None,
        "tempo_solver_s": tempo,
    }
    texto = json.dumps(resultado, indent=2, allow_nan=False) + "\n"
    args.saida.write_text(texto, encoding="utf-8")
    print(texto, end="")


if __name__ == "__main__":
    main()

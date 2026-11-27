# Modelo inteiro com HiGHS

O programa `src/modelo_highs.py` implementa a formulação matemática (24) a (32) da proposta com reformulações equivalentes que reduzem o tamanho do modelo de $O(n^2 + m)$ para $O(n + m)$ restrições:

1. **Dualização da capacidade robusta (26):** a família quadrática de $\binom{n}{2} + n + 1$ restrições $\sum_{i \in S} a_i x_i + \max_{|U| \le 2} \sum_{i \in U} f_i x_i \le H$ é substituída por sua reformulação dual compacta de Bertsimas e Sim (2004), introduzindo as variáveis auxiliares contínuas $z \ge 0$ e $w_i \ge 0$ ($i \in S$) com a restrição $\sum_{i \in S} a_i x_i + 2z + \sum_{i \in S} w_i \le H$ e as $n$ restrições $z + w_i \ge f_i x_i$. A projeção no espaço de $x$ é exata tanto para soluções inteiras quanto na relaxação linear.
2. **Conectividade e fortalecimento de limites (27)--(32):** a equação (27) no palácio é omitida por ser a soma linearmente dependente das equações (28) nos demais setores. Arcos que entram no palácio são fixados em zero ($q_{ip} = 0$). O limite superior de fluxo $n - 1$ é fortalecido para o maior número possível $M$ de setores adicionais que cabem no orçamento hídrico $H - (a_p + f_p)$ ordenando os menores consumos normais $a_i$. Para cada portão $\{u, v\}$ entre setores distintos do palácio, as restrições (29) e (30) são fortalecidas na forma anti-simétrica $q_{uv} + q_{vu} \le M x_u$ e $q_{uv} + q_{vu} \le M x_v$. Pela unimodularidade total do subproblema de fluxo para $x \in \{0, 1\}^n$ fixo, as variáveis de fluxo $q$ são declaradas contínuas sem perda de integralidade.

O primeiro argumento é o arquivo da solução, e a instância vem de stdin. O mesmo JSON é gravado no arquivo e em stdout: status, esplendor, setores, melhor limite, gap e tempo da chamada ao solver. Sem incumbente, esplendor e setores são `null`. O log fica no caminho da saída acrescido de `.log`.

Os parâmetros são `--time-limit` (segundos, padrão 600), `--mip-rel-gap` (fração, padrão zero) e `--threads` (padrão 1). O limite de tempo não inclui a construção do modelo.

Os testes comparam o resultado com enumeração de subconjuntos em instâncias pequenas. Execute `python -m unittest discover -s tests -v` com o ambiente instalado.

Esta implementação e sua documentação foram preparadas com assistência de IA (Codex e Antigravity), na tradução da formulação, otimização do modelo e verificação dos resultados.

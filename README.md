# Jardim Imperial das Flores Caprichosas

Implementação em C++17 da busca em vizinhanças variáveis (VNS) descrita na [proposta](docs/proposta-vns.pdf) para o problema do Jardim Imperial da [definição dos problemas](especificacao/definicao-problemas.pdf).

## Organização da pasta

```text
especificacao/
    requisitos.txt           Regras, prazos e entregáveis do trabalho
    definicao-problemas.pdf  Enunciado dos problemas e valores de referência
docs/
    proposta-vns.pdf         Proposta de implementação e formulação matemática
src/
    main.cpp                Entrada, parâmetros e saída CSV
    jardim.hpp              Estruturas de dados e interfaces
    gulosa.cpp              Construção da solução inicial
    vns.cpp                 Busca local, perturbações e VNS
dados/
    jifc/
        README.md           Formato das instâncias
        jifc01.dat ... jifc12.dat
build/                      Executáveis gerados (ignorado pelo Git)
tmp/                        Arquivos temporários (ignorado pelo Git)
```

Os nomes de arquivos e pastas usam minúsculas, sem espaços ou acentos, com hífens para separar palavras. Os identificadores oficiais das instâncias são preservados. Novos documentos do projeto ficam em `docs/`; especificações fornecidas pela disciplina ficam em `especificacao/`. Os arquivos em `dados/` são entradas, e não resultados de execução.

## Compilação e execução

Execute os comandos na raiz do projeto. No PowerShell, com GCC:

```powershell
New-Item -ItemType Directory -Force build | Out-Null
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic src/main.cpp src/gulosa.cpp src/vns.cpp -o build/jardim.exe
.\build\jardim.exe dados/jifc/jifc01.dat
.\build\jardim.exe --seed 42 --time 2 dados/jifc/jifc01.dat
New-Item -ItemType Directory -Force resultados | Out-Null
.\build\jardim.exe dados/jifc/jifc01.dat dados/jifc/jifc02.dat > resultados/vns.csv
```

No Linux ou macOS:

```sh
mkdir -p build resultados
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic src/main.cpp src/gulosa.cpp src/vns.cpp -o build/jardim
./build/jardim --seed 42 --time 2 dados/jifc/jifc01.dat
./build/jardim --seed 42 --time 2 - < dados/jifc/jifc01.dat > resultados/vns.csv
```

Use `-` como nome da instância para ler da entrada padrão. O programa usa apenas a biblioteca padrão de C++. Guarde os CSVs, logs e soluções dos experimentos em `resultados/`, criada pelos comandos acima. Essa pasta não é ignorada pelo Git, para permitir versionar os dados experimentais.

### Entrada

O programa lê diretamente o [formato das instâncias oficiais](https://github.com/mrpritt/co-datasets/tree/main/jifc). O cabeçalho contém `n m p H` (setores, portões, palácio e capacidade). Em seguida vêm as `n` linhas `e a f` (esplendor, água normal e água adicional) em ordem de setor, e as `m` linhas `i j` (portões bidirecionais). Os identificadores começam em 1. Os valores e a soma dos esplendores devem caber em inteiros de 64 bits com sinal.

### Saída

A saída é um CSV com uma linha por instância e semente. Registra o limite e o tempo de busca em segundos, o motivo da parada, os ciclos consecutivos sem melhora, as melhorias aceitas no laço principal do VNS, o esplendor, a água robusta e a lista de setores selecionados. A lista usa espaços e está em ordem crescente. Se o palácio sozinho exceder a capacidade, a parada é `inviavel` e os campos referentes à solução ficam vazios.

Por padrão, cada instância é executada com as sementes de 42 a 51. O limite de tempo por execução é 60 s para até 100 setores, 180 s para 101 a 1.000 setores e 600 s acima disso. `--seed N` executa uma única semente e `--time SEGUNDOS` substitui o limite padrão.

## Projeto da solução

- [src/main.cpp](src/main.cpp) lê as instâncias e opções, executa as sementes e escreve o CSV.
- [src/gulosa.cpp](src/gulosa.cpp) constrói a solução inicial e aplica os desempates entre candidatos.
- [src/vns.cpp](src/vns.cpp) implementa as vizinhanças do VND, as perturbações e o laço principal do VNS.
- [src/jardim.hpp](src/jardim.hpp) reúne as estruturas de dados e as interfaces compartilhadas.

1. **Representação e viabilidade.** A solução inclui o palácio e mantém os setores selecionados, a soma de esplendor, o consumo normal, os consumos adicionais ordenados e a fronteira. A água robusta é o consumo normal somado aos dois maiores adicionais, contando empates entre setores diferentes. Para uma inserção, o custo marginal é o consumo normal do setor mais o excesso de seu adicional sobre o segundo maior adicional atual.
2. **Construção gulosa.** A partir do palácio, o algoritmo insere o setor viável da fronteira com maior razão entre esplendor e custo marginal. A comparação das razões é exata. Empates favorecem maior esplendor, menor custo marginal, menor adicional e menor identificador, nessa ordem. Setores de esplendor zero podem abrir acesso a outros setores.
3. **Busca local (VND).** O algoritmo procura a primeira melhoria estrita na ordem adição, troca e expansão por caminho. A troca remove um setor diferente do palácio que a DFS de Tarjan identifica como removível e consulta a fronteira depois da remoção. O caminho vem de uma BFS com todos os setores selecionados como origem. São avaliados até 20 destinos de esplendor positivo, com 2 ou 3 setores novos por caminho, na ordem definida na proposta. Uma melhoria reinicia a busca na adição.
4. **Perturbação e parada.** O VNS alterna remoção segura uniforme e troca viável uniforme. A troca usa amostragem por reservatório e descarta a amostra se o tempo interromper a enumeração. Cada solução perturbada passa pelo VND. Uma melhora estrita substitui a incumbente e reinicia o ciclo. A busca termina ao atingir o limite de tempo ou completar 100 ciclos consecutivos sem melhora. A solução retornada é a melhor encontrada pela heurística.

"""Executa os experimentos do VNS e do solver HiGHS nas 12 instâncias JIFC
e gera a tabela consolidada exigida em requisitos.txt.

Uso típico (modo padrão: ~40 min no total):
  .venv\\Scripts\\python.exe scripts\\executar_experimentos.py

Modo rápido (para validação do pipeline em ~3 min):
  .venv\\Scripts\\python.exe scripts\\executar_experimentos.py --vns-time 2 --vns-seeds 5 --highs-time 10

Modo completo (orçamento da proposta):
  .venv\\Scripts\\python.exe scripts\\executar_experimentos.py --vns-time 60 --vns-seeds 10 --highs-time 600
"""
import argparse
import csv
import json
from pathlib import Path
import statistics
import subprocess
import sys

RAIZ = Path(__file__).resolve().parents[1]
DADOS_DIR = RAIZ / "dados" / "jifc"
RESULTADOS_DIR = RAIZ / "resultados"

# Melhores valores conhecidos (BKV) informados em definicao-problemas.pdf.
BKV = {
    "jifc01": 88063,
    "jifc02": 136257,
    "jifc03": 186418,
    "jifc04": 209722,
    "jifc05": 62273,
    "jifc06": 103748,
    "jifc07": 118878,
    "jifc08": 141621,
    "jifc09": 45345,
    "jifc10": 59368,
    "jifc11": 76498,
    "jifc12": 88180,
}


def localizar_executavel_vns():
    for nome in ("jardim.exe", "jardim"):
        caminho = RAIZ / "build" / nome
        if caminho.is_file():
            return caminho
    raise FileNotFoundError(
        "Executavel do VNS nao encontrado em build/. Compile antes com g++."
    )


def rodar_vns(executavel, instancia_path, saida_csv, sementes, tempo_s):
    """Executa o VNS para cada semente e grava todas as replicações em saida_csv."""
    saida_csv.parent.mkdir(parents=True, exist_ok=True)
    conteudo_instancia = instancia_path.read_text(encoding="utf-8")
    linhas = []

    for semente in sementes:
        tmp_csv = saida_csv.with_suffix(f".s{semente}.csv")
        subprocess.run(
            [str(executavel), str(tmp_csv), "--seed", str(semente), "--time", str(tempo_s)],
            input=conteudo_instancia,
            text=True,
            capture_output=True,
            check=True,
        )
        with tmp_csv.open(encoding="utf-8", newline="") as f:
            for row in csv.DictReader(f):
                linhas.append(row)
        tmp_csv.unlink()

    campos = list(linhas[0].keys())
    with saida_csv.open("w", encoding="utf-8", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=campos)
        writer.writeheader()
        writer.writerows(linhas)
    return linhas


def rodar_highs(instancia_path, saida_json, tempo_s, threads):
    """Executa src/modelo_highs.py na instância e retorna o JSON gerado."""
    saida_json.parent.mkdir(parents=True, exist_ok=True)
    conteudo_instancia = instancia_path.read_text(encoding="utf-8")
    subprocess.run(
        [
            sys.executable,
            str(RAIZ / "src" / "modelo_highs.py"),
            str(saida_json),
            "--time-limit",
            str(tempo_s),
            "--threads",
            str(threads),
        ],
        input=conteudo_instancia,
        text=True,
        capture_output=True,
        check=True,
    )
    return json.loads(saida_json.read_text(encoding="utf-8"))


def fmt(valor, casas=2):
    if valor is None:
        return ""
    return f"{valor:.{casas}f}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--vns-time",
        type=float,
        default=15.0,
        help="Limite de tempo (s) por semente do VNS (padrao: 15s).",
    )
    parser.add_argument(
        "--vns-seeds",
        type=int,
        default=5,
        help="Numero de replicacoes do VNS a partir da semente 42 (minimo 5; padrao: 5).",
    )
    parser.add_argument(
        "--highs-time",
        type=float,
        default=120.0,
        help="Limite de tempo (s) por instancia no HiGHS (padrao: 120s).",
    )
    parser.add_argument(
        "--highs-threads",
        type=int,
        default=1,
        help="Numero de threads do HiGHS (padrao: 1).",
    )
    parser.add_argument(
        "--out-dir",
        type=Path,
        default=RESULTADOS_DIR,
        help="Diretorio de saida para os protocolos e tabela (padrao: resultados/).",
    )
    parser.add_argument(
        "--skip-vns",
        action="store_true",
        help="Nao executa o VNS; reaproveita os CSVs ja salvos em <out-dir>/vns/ ou resultados/vns/.",
    )
    parser.add_argument(
        "--skip-highs",
        action="store_true",
        help="Nao executa o HiGHS; reaproveita resultados/highs/ se existir.",
    )
    parser.add_argument(
        "--instancias",
        nargs="+",
        default=list(BKV.keys()),
        help="Subconjunto de instancias a rodar (padrao: jifc01..jifc12).",
    )
    args = parser.parse_args()

    executavel = None if args.skip_vns else localizar_executavel_vns()
    sementes = list(range(42, 42 + args.vns_seeds))
    out_dir = args.out_dir
    vns_dir = out_dir / "vns"
    highs_dir = out_dir / "highs"
    tabela_csv = out_dir / "tabela_resultados.csv"

    linhas_tabela = []
    for nome in args.instancias:
        instancia_path = DADOS_DIR / f"{nome}.dat"
        vns_csv_out = vns_dir / f"{nome}.csv"
        vns_csv_padrao = RESULTADOS_DIR / "vns" / f"{nome}.csv"
        if args.skip_vns:
            origem_vns = vns_csv_out if vns_csv_out.is_file() else vns_csv_padrao
            with origem_vns.open(encoding="utf-8", newline="") as f:
                vns_rows = list(csv.DictReader(f))
        else:
            print(f"[{nome}] Rodando VNS ({len(sementes)} sementes x {args.vns_time}s)...", flush=True)
            vns_rows = rodar_vns(executavel, instancia_path, vns_csv_out, sementes, args.vns_time)

        si = int(vns_rows[0]["esplendor_inicial"])
        sf_valores = [int(r["esplendor"]) for r in vns_rows]
        tempos_vns = [float(r["tempo_s"]) for r in vns_rows]
        sf_melhor = max(sf_valores)
        sf_media = statistics.mean(sf_valores)
        sf_desvio = statistics.stdev(sf_valores) if len(sf_valores) > 1 else 0.0
        tempo_vns_medio = statistics.mean(tempos_vns)

        bkv = BKV[nome]
        # Maximização: melhoria sobre SI = (SF - SI)/SI * 100; desvio ao BKV = (BKV - SF)/BKV * 100.
        melhoria_pct = ((sf_melhor - si) / si * 100.0) if si > 0 else 0.0
        desvio_bkv_pct = ((bkv - sf_melhor) / bkv * 100.0) if bkv > 0 else 0.0

        highs_json_padrao = RESULTADOS_DIR / "highs" / f"{nome}.json"
        if args.skip_highs and highs_json_padrao.is_file():
            highs = json.loads(highs_json_padrao.read_text(encoding="utf-8"))
        elif args.skip_highs:
            highs = {"status": "", "esplendor": None, "melhor_limite": None, "gap_relativo": None, "tempo_solver_s": None}
        else:
            print(f"[{nome}] Rodando HiGHS ({args.highs_time}s, {args.highs_threads} thread(s))...", flush=True)
            highs = rodar_highs(instancia_path, highs_dir / f"{nome}.json", args.highs_time, args.highs_threads)
        gap_pct = highs["gap_relativo"] * 100.0 if highs["gap_relativo"] is not None else None

        linhas_tabela.append({
            "instancia": nome,
            "SI": si,
            "SF_melhor": sf_melhor,
            "SF_media": fmt(sf_media, 2),
            "SF_desvio": fmt(sf_desvio, 2),
            "BKV": bkv,
            "melhoria_SI_pct": fmt(melhoria_pct, 2),
            "desvio_BKV_pct": fmt(desvio_bkv_pct, 2),
            "tempo_vns_medio_s": fmt(tempo_vns_medio, 3),
            "solver_status": highs["status"],
            "solver_solucao": highs["esplendor"] if highs["esplendor"] is not None else "",
            "solver_limite": fmt(highs["melhor_limite"], 2),
            "solver_gap_pct": fmt(gap_pct, 2),
            "tempo_solver_s": fmt(highs["tempo_solver_s"], 3),
        })

        # Salva incrementalmente a cada instância para não perder progresso em execuções longas.
        out_dir.mkdir(parents=True, exist_ok=True)
        with tabela_csv.open("w", encoding="utf-8", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=list(linhas_tabela[0].keys()))
            writer.writeheader()
            writer.writerows(linhas_tabela)

        print(
            f"[{nome}] Concluido | SI={si} SF={sf_melhor} BKV={bkv} "
            f"(melhoria={melhoria_pct:.2f}%, desvio_BKV={desvio_bkv_pct:.2f}%) | "
            f"HiGHS={highs['esplendor']} limite={highs['melhor_limite']} gap={fmt(gap_pct)}%",
            flush=True,
        )

    print(f"\nTabela consolidada salva em: {tabela_csv}")


if __name__ == "__main__":
    main()

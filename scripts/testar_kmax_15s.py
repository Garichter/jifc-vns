"""Executa os experimentos do VNS variando k_max com limite de 15s por semente
nas 12 instâncias JIFC, salvando em pasta separada (resultados/kmax_15s/)
para preservar os resultados existentes em resultados/kmax/.

Uso padrão (k_max in [1, 2, 3, 4], 5 sementes x 15s):
  .venv\\Scripts\\python.exe scripts\\testar_kmax_15s.py

Exemplo para um único k_max ou subconjunto de instâncias:
  .venv\\Scripts\\python.exe scripts\\testar_kmax_15s.py --kmax-list 2 --instancias jifc01 jifc02
"""
import argparse
import csv
import json
from pathlib import Path
import statistics
import subprocess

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


def rodar_vns(executavel, instancia_path, saida_csv, sementes, tempo_s, k_max):
    """Executa o VNS para cada semente com --kmax e grava todas as replicações em saida_csv."""
    saida_csv.parent.mkdir(parents=True, exist_ok=True)
    conteudo_instancia = instancia_path.read_text(encoding="utf-8")
    linhas = []

    for semente in sementes:
        tmp_csv = saida_csv.with_suffix(f".s{semente}.csv")
        subprocess.run(
            [
                str(executavel),
                str(tmp_csv),
                "--seed",
                str(semente),
                "--time",
                str(tempo_s),
                "--kmax",
                str(k_max),
            ],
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


def carregar_highs(nome):
    highs_json = RESULTADOS_DIR / "highs" / f"{nome}.json"
    if highs_json.is_file():
        return json.loads(highs_json.read_text(encoding="utf-8"))
    return {
        "status": "",
        "esplendor": None,
        "melhor_limite": None,
        "gap_relativo": None,
        "tempo_solver_s": None,
    }


def fmt(valor, casas=2):
    if valor is None:
        return ""
    return f"{valor:.{casas}f}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--kmax-list",
        type=int,
        nargs="+",
        default=[1, 2, 3, 4],
        help="Lista de valores de k_max a testar (padrao: 1 2 3 4).",
    )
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
        help="Numero de replicacoes do VNS a partir da semente 42 (padrao: 5).",
    )
    parser.add_argument(
        "--out-dir",
        type=Path,
        default=RESULTADOS_DIR / "kmax_15s",
        help="Diretorio de saida separado (padrao: resultados/kmax_15s/).",
    )
    parser.add_argument(
        "--instancias",
        nargs="+",
        default=list(BKV.keys()),
        help="Subconjunto de instancias a rodar (padrao: jifc01..jifc12).",
    )
    args = parser.parse_args()

    executavel = localizar_executavel_vns()
    sementes = list(range(42, 42 + args.vns_seeds))
    out_dir = args.out_dir
    tabela_csv = out_dir / "tabela_kmax_15s.csv"
    linhas_tabela = []

    for k_max in args.kmax_list:
        for nome in args.instancias:
            instancia_path = DADOS_DIR / f"{nome}.dat"
            vns_csv_out = out_dir / f"k{k_max}" / f"{nome}.csv"
            print(
                f"[15s | k_max={k_max} | {nome}] Rodando VNS ({len(sementes)} sementes x {args.vns_time}s)...",
                flush=True,
            )
            vns_rows = rodar_vns(executavel, instancia_path, vns_csv_out, sementes, args.vns_time, k_max)

            si = int(vns_rows[0].get("initial_splendor") or vns_rows[0]["esplendor_inicial"])
            sf_valores = [int(r.get("splendor") or r["esplendor"]) for r in vns_rows]
            tempos_vns = [float(r.get("time_s") or r["tempo_s"]) for r in vns_rows]
            melhorias_vns = [
                int(r.get("vns_improvements") or r["melhorias_vns"]) for r in vns_rows
            ]

            sf_melhor = max(sf_valores)
            sf_media = statistics.mean(sf_valores)
            sf_desvio = statistics.stdev(sf_valores) if len(sf_valores) > 1 else 0.0
            tempo_vns_medio = statistics.mean(tempos_vns)
            melhorias_medias = statistics.mean(melhorias_vns)

            bkv = BKV[nome]
            melhoria_pct = ((sf_melhor - si) / si * 100.0) if si > 0 else 0.0
            desvio_bkv_pct = ((bkv - sf_melhor) / bkv * 100.0) if bkv > 0 else 0.0

            highs = carregar_highs(nome)
            gap_pct = highs["gap_relativo"] * 100.0 if highs["gap_relativo"] is not None else None

            linhas_tabela.append({
                "k_max": k_max,
                "instancia": nome,
                "SI": si,
                "SF_melhor": sf_melhor,
                "SF_media": fmt(sf_media, 2),
                "SF_desvio": fmt(sf_desvio, 2),
                "BKV": bkv,
                "melhoria_SI_pct": fmt(melhoria_pct, 2),
                "desvio_BKV_pct": fmt(desvio_bkv_pct, 2),
                "melhorias_vns_media": fmt(melhorias_medias, 2),
                "tempo_vns_medio_s": fmt(tempo_vns_medio, 3),
                "solver_status": highs["status"],
                "solver_solucao": highs["esplendor"] if highs["esplendor"] is not None else "",
                "solver_limite": fmt(highs["melhor_limite"], 2),
                "solver_gap_pct": fmt(gap_pct, 2),
            })

            out_dir.mkdir(parents=True, exist_ok=True)
            with tabela_csv.open("w", encoding="utf-8", newline="") as f:
                writer = csv.DictWriter(f, fieldnames=list(linhas_tabela[0].keys()))
                writer.writeheader()
                writer.writerows(linhas_tabela)

            print(
                f"[15s | k_max={k_max} | {nome}] Concluido | SI={si} SF={sf_melhor} "
                f"(media={sf_media:.2f}) BKV={bkv} (desvio={desvio_bkv_pct:.2f}%)",
                flush=True,
            )

    print(f"\nTabela consolidada (15s) salva em: {tabela_csv}")


if __name__ == "__main__":
    main()

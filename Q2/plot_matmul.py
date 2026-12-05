#!/usr/bin/env python3
# plot_matmul.py — gera os 2 gráficos exigidos na Q2
# Uso: python3 plot_matmul.py bench_mm_maquina2_2cpu.csv
# Requisitos: pip install pandas matplotlib
import sys
import pandas as pd
import matplotlib.pyplot as plt

csv  = sys.argv[1] if len(sys.argv) > 1 else "bench_mm_maquina1.csv"
df   = pd.read_csv(csv)
base = csv.replace(".csv", "")

# ---- Gráfico 1: Tempo vs N (curva seq + curva por nº de threads) ----
fig, ax = plt.subplots(figsize=(9, 6))
seq = df.groupby("size")["time_seq_s"].first().sort_index()
ax.plot(seq.index, seq.values, "k-o", linewidth=2, label="Sequencial")
for nt in sorted(df["threads"].unique()):
    sub = df[df["threads"] == nt].groupby("size")["time_par_s"].first().sort_index()
    ax.plot(sub.index, sub.values, "--", marker="x",
            label=f"Paralelo ({nt} thread{'s' if nt>1 else ''})")
ax.set_xscale("log", base=2); ax.set_yscale("log")
ax.set_xlabel("Tamanho da matriz (N)")
ax.set_ylabel("Tempo de execução (s)")
ax.set_title(f"Q2 — Tempo vs N ({csv})")
ax.grid(True, which="both", alpha=0.3); ax.legend()
plt.tight_layout(); plt.savefig(f"grafico_mm_tempo_{base}.png", dpi=150)

# ---- Gráfico 2: Speedup vs Nº de threads (para o maior N) ----
size_big = int(df["size"].max())
sub = df[df["size"] == size_big].sort_values("threads")
fig, ax = plt.subplots(figsize=(7, 5))
ax.plot(sub["threads"], sub["speedup"], "b-o", label="Speedup medido")
ax.plot(sub["threads"], sub["threads"], "r--", label="Speedup linear ideal")
ax.set_xlabel("Nº de threads")
ax.set_ylabel("Speedup  Sₚ = Tₛ / Tₚ")
ax.set_title(f"Q2 — Speedup vs threads (N = {size_big})")
ax.grid(True, alpha=0.3); ax.legend()
plt.tight_layout(); plt.savefig(f"grafico_mm_speedup_{base}.png", dpi=150)

print(f"Gráficos gerados: grafico_mm_tempo_{base}.png e grafico_mm_speedup_{base}.png")
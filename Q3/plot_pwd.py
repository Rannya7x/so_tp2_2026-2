#!/usr/bin/env python3
# plot_pwd.py — gera gráficos da Q3
# Uso: python3 plot_pwd.py bench_pwd_maquina2_2cpu.csv
import sys
import pandas as pd
import matplotlib.pyplot as plt

csv  = sys.argv[1] if len(sys.argv) > 1 else "bench_pwd_maquina1.csv"
df   = pd.read_csv(csv)
base = csv.replace(".csv", "")

# Gráfico 1: tempo vs threads
fig, ax = plt.subplots(figsize=(8, 5))
ax.plot(df["threads"], df["time_seq_s"], "k--", label="Sequencial")
ax.plot(df["threads"], df["time_par_s"], "b-o", label="Paralelo")
ax.set_xlabel("Nº de threads"); ax.set_ylabel("Tempo (s)")
ax.set_title(f"Q3 — Tempo vs threads ({csv})")
ax.grid(True, alpha=0.3); ax.legend()
plt.tight_layout(); plt.savefig(f"grafico_pwd_tempo_{base}.png", dpi=150)

# Gráfico 2: speedup vs threads
fig, ax = plt.subplots(figsize=(8, 5))
ax.plot(df["threads"], df["speedup"], "b-o", label="Speedup medido")
ax.plot(df["threads"], df["threads"], "r--", label="Speedup linear ideal")
ax.set_xlabel("Nº de threads"); ax.set_ylabel("Speedup  Sₚ = Tₛ/Tₚ")
ax.set_title(f"Q3 — Speedup vs threads ({csv})")
ax.grid(True, alpha=0.3); ax.legend()
plt.tight_layout(); plt.savefig(f"grafico_pwd_speedup_{base}.png", dpi=150)

print(f"Gráficos: grafico_pwd_tempo_{base}.png e grafico_pwd_speedup_{base}.png")
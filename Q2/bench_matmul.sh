#!/bin/bash
# bench_matmul.sh — benchmark da Q2 (matrizes) e geração de CSV.
# Uso: ./bench_matmul.sh <nome_maquina>
#   Ex.: ./bench_matmul.sh maquina2_2cpu
# Saída: bench_mm_<maquina>.csv
#        colunas: machine,threads,size,time_seq_s,time_par_s,speedup,gflops_par
set -e

MACHINE="${1:-maquina1}"
NPROC=$(nproc)

# Tamanhos das matrizes. 2048 é opcional (descomente se tiver tempo):
SIZES="256 512 1024 2048"
THREADS="1 2 4 8"
REPS=3                   # matriz é caro; 3 repetições já bastam
OUT="bench_mm_${MACHINE}.csv"

echo "machine,threads,size,time_seq_s,time_par_s,speedup,gflops_par" > "$OUT"
echo "NPROC visivel: $NPROC  |  saida: $OUT"

extract_time() { awk '/^Tempo/ {print $2; exit}'; }
extract_checksum() { awk '/^Checksum/ {print $2; exit}'; }

run_min() {
    local -a cmds=("$@")
    for ((r=0; r<REPS; r++)); do "${cmds[@]}" | extract_time; done | sort -g | head -1
}

# ---- warm-up (uma execução pequena descartada de cada binário) ----
./matmul_seq 64  > /dev/null
./matmul_par 1 64 > /dev/null

for n in $SIZES; do
    echo ""
    echo ">>> N = $n"
    ts=$(run_min ./matmul_seq "$n")
    # verificação de corretude (checksum bate entre seq e par?)
    cs_seq=$(./matmul_seq "$n"     | extract_checksum)
    cs_par=$(./matmul_par 2 "$n"   | extract_checksum)
    if [ "$cs_seq" != "$cs_par" ]; then
        echo "  [AVISO] checksum divergente: seq=$cs_seq par=$cs_par" >&2
    fi

    for nt in $THREADS; do
        tp=$(run_min ./matmul_par "$nt" "$n")
        sp=$(awk -v a="$ts" -v b="$tp" 'BEGIN{printf "%.4f", a/b}')
        # GFLOP/s da versão paralela: 2*N^3 (mult+add) / tempo / 1e9
        gflops=$(awk -v n="$n" -v t="$tp" 'BEGIN{printf "%.4f", 2.0*n*n*n/t/1e9}')
        echo "$MACHINE,$nt,$n,$ts,$tp,$sp,$gflops" >> "$OUT"
        printf "  threads=%d  seq=%.4fs  par=%.4fs  speedup=%.3fx  %.2f GFLOP/s\n" \
               "$nt" "$ts" "$tp" "$sp" "$gflops"
    done
done

echo ""
echo "==> Resultados salvos em $OUT"
#!/bin/bash
# bench_pwd.sh — benchmark da Q3 (quebrador MD5).
# Uso: ./bench_pwd.sh <nome_maquina> <senha_alvo> <max_len>
#   Ex.: ./bench_pwd.sh maquina2_2cpu zzzz 4
# Saída: bench_pwd_<maquina>.csv
#        colunas: machine,threads,size,time_seq_s,time_par_s,speedup
#        (size = max_len, mantendo formato do CSV de Q1/Q2)
set -e

MACHINE="${1:-maquina1}"
PWD_ALVO="${2:-zzzz}"
MAXLEN="${3:-4}"
THREADS="1 2 4 8"
REPS=3
OUT="bench_pwd_${MACHINE}.csv"

echo "machine,threads,size,time_seq_s,time_par_s,speedup" > "$OUT"
echo "NPROC visivel: $(nproc)  |  alvo='$PWD_ALVO'  maxlen=$MAXLEN  |  saida: $OUT"

extract_time() { awk '/^Tempo/ {print $2; exit}'; }

# Warm-up
./app_seq "$MAXLEN" "$PWD_ALVO" > /dev/null
./app_par 1 "$MAXLEN" "$PWD_ALVO" > /dev/null

# Mede tempo sequencial (REPS vezes, menor tempo)
ts_arr=()
for ((r=0; r<REPS; r++)); do
    ts_arr+=("$(./app_seq "$MAXLEN" "$PWD_ALVO" | extract_time)")
done
ts=$(printf "%s\n" "${ts_arr[@]}" | sort -g | head -1)
echo "  SEQ  = ${ts}s"

for nt in $THREADS; do
    tp_arr=()
    for ((r=0; r<REPS; r++)); do
        tp_arr+=("$(./app_par "$nt" "$MAXLEN" "$PWD_ALVO" | extract_time)")
    done
    tp=$(printf "%s\n" "${tp_arr[@]}" | sort -g | head -1)
    sp=$(awk -v a="$ts" -v b="$tp" 'BEGIN{printf "%.4f", a/b}')
    echo "$MACHINE,$nt,$MAXLEN,$ts,$tp,$sp" >> "$OUT"
    printf "  threads=%d  seq=%.4fs  par=%.4fs  speedup=%.3fx\n" "$nt" "$ts" "$tp" "$sp"
done

echo "==> Resultados salvos em $OUT"
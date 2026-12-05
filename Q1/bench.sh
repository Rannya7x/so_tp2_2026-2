#!/bin/bash
# bench.sh — roda o benchmark da Q1 e gera CSV.
# Uso: ./bench.sh <nome_maquina>
#   Ex.: ./bench.sh maquina1
# Saída: bench_<maquina>.csv com colunas machine,threads,size,time_seq_s,time_par_s,speedup
# Requisitos: bash, awk (já vem no Linux). NÃO depende de bc.
set -e

MACHINE="${1:-maquina1}"
SIZES="1000 10000 100000 1000000 10000000 50000000"
THREADS="1 2 4 8"
REPS=5                       # executa 5x e pega o MENOR tempo (reduz ruído)
OUT="bench_${MACHINE}.csv"

echo "machine,threads,size,time_seq_s,time_par_s,speedup" > "$OUT"

# Extrai o valor numérico da linha "Tempo: X"
extract_time() {
    awk '/^Tempo/ {print $2; exit}'
}

# Executa N vezes e retorna o menor tempo (sort -g ordena numericamente)
run_min() {
    local -a cmds=("$@")
    for ((r=0; r<REPS; r++)); do "${cmds[@]}" | extract_time; done | sort -g | head -1
}

for size in $SIZES; do
    ts=$(run_min ./produto_escalar_seq "$size")
    for nt in $THREADS; do
        tp=$(run_min ./produto_escalar_par "$nt" "$size")
        sp=$(awk -v a="$ts" -v b="$tp" 'BEGIN{printf "%.4f", a/b}')
        echo "$MACHINE,$nt,$size,$ts,$tp,$sp" >> "$OUT"
        echo "  size=$size threads=$nt  seq=${ts}s  par=${tp}s  speedup=${sp}x"
    done
done

echo "==> Resultados salvos em $OUT"
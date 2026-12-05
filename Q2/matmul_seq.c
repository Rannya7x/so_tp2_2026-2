/*
 * matmul_seq.c — Multiplicação de matrizes quadradas N×N (sequencial) — Q2
 * Compilação: gcc -O2 -Wall matmul_seq.c -o matmul_seq
 * Uso:        ./matmul_seq <N>
 *
 * Algoritmo: triple loop na ORDEM ikj (i-k-j), em vez da ordem ingênua ijk.
 *
 * Por que ikj é melhor que ijk?
 *   - Matrizes são armazenadas linha a linha (row-major): A[i][j] fica em A[i*N+j].
 *   - Na ordem ijk, o acesso a B[k][j] salta N posições por iteração do laço
 *     mais interno (j) → péssimo para cache (B é lido "em coluna").
 *   - Na ordem ikj, o produto aik (escalar) é fixado em A[i][k] e o laço
 *     mais interno percorre B[k][j] e C[i][j] SEQUENCIALMENTE → cache-friendly.
 *   - Resultado: ganho típico de 2-5× em versão sequencial, sem mudar a
 *     complexidade O(N³) nem o resultado final.
 *   - Importante: a versão PARALELA usa a MESMA ordem ikj, então o speedup
 *     medido é JUSTO (compara versões equivalentes em aritmética, só difere
 *     em concorrência).
 *
 * Preenchimento DETERMINÍSTICO (mesma LCG na versão paralela) garante que
 * as duas versões produzam exatamente o mesmo resultado numérico.
 * Imprime o checksum (soma de todos os elementos de C) para verificação.
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double agora_segundos(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

/* LCG determinístico — o MESMO usado na versão paralela. */
static unsigned long lcg_state;
static void lcg_seed(unsigned long s) { lcg_state = s; }
static double lcg_next(void) {
    lcg_state = lcg_state * 1103515245UL + 12345UL;
    return ((lcg_state >> 16) & 0x7FFF) / 32768.0;
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "Uso: %s <N>\n", argv[0]); return 1; }
    int n = atoi(argv[1]);
    if (n <= 0) { fprintf(stderr, "N invalido.\n"); return 1; }

    size_t sz = (size_t)n * n;
    double *A = malloc(sz * sizeof(double));
    double *B = malloc(sz * sizeof(double));
    double *C = malloc(sz * sizeof(double));
    if (!A || !B || !C) { fprintf(stderr, "Erro de alocacao.\n"); return 1; }

    lcg_seed(12345UL);
    for (size_t i = 0; i < sz; i++) A[i] = lcg_next();
    for (size_t i = 0; i < sz; i++) B[i] = lcg_next();
    for (size_t i = 0; i < sz; i++) C[i] = 0.0;

    double t0 = agora_segundos();
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < n; k++) {
            double aik = A[(size_t)i * n + k];
            const double *Bk = &B[(size_t)k * n];
            double *Ci     = &C[(size_t)i * n];
            for (int j = 0; j < n; j++) Ci[j] += aik * Bk[j];
        }
    }
    double t1 = agora_segundos();

    double checksum = 0.0;
    for (size_t i = 0; i < sz; i++) checksum += C[i];

    printf("N: %d\n", n);
    printf("Checksum: %.6f\n", checksum);
    printf("Tempo: %.9f\n", t1 - t0);

    free(A); free(B); free(C);
    return 0;
}
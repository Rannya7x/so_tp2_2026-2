/*
 * produto_escalar_seq.c — Produto escalar sequencial (Q1)
 * Compilação: gcc -O2 -Wall produto_escalar_seq.c -o produto_escalar_seq
 * Uso:        ./produto_escalar_seq <tamanho_vetor>
 *
 * Gera dois vetores com valores determinísticos (mesmos da versão paralela),
 * calcula o produto escalar e imprime o tempo de execução.
 * Método de medição: clock_gettime(CLOCK_MONOTONIC) — relógio monotônico,
 * insensível a ajustes do sistema, adequado para medir intervalos curtos.
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double agora_segundos(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Uso: %s <tamanho_vetor>\n", argv[0]);
        return 1;
    }
    long n = atol(argv[1]);
    if (n <= 0) { fprintf(stderr, "Tamanho invalido.\n"); return 1; }

    double *a = malloc((size_t)n * sizeof(double));
    double *b = malloc((size_t)n * sizeof(double));
    if (!a || !b) { fprintf(stderr, "Erro de alocacao.\n"); free(a); free(b); return 1; }

    /* Preenchimento DETERMINÍSTICO — a versão paralela usa a mesma regra,
     * garantindo que ambas computem exatamente o mesmo resultado. */
    for (long i = 0; i < n; i++) {
        a[i] = 1.0 + (double)(i % 100) * 0.01;
        b[i] = 0.5 + (double)(i % 50)  * 0.02;
    }

    double t0 = agora_segundos();
    double soma = 0.0;
    for (long i = 0; i < n; i++) soma += a[i] * b[i];
    double t1 = agora_segundos();

    printf("Tamanho: %ld\n", n);
    printf("Resultado: %.6f\n", soma);
    printf("Tempo: %.9f\n", t1 - t0);   /* apenas o número, para o parser do script */

    free(a); free(b);
    return 0;
}
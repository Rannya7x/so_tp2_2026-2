/*
 * matmul_par.c — Multiplicação de matrizes paralela com pthreads — Q2
 * Compilação: gcc -O2 -Wall -pthread matmul_par.c -o matmul_par
 * Uso:        ./matmul_par <n_threads> <N>
 *
 * ESTRATÉGIA: divisão por LINHAS de C.
 *   Cada thread t recebe o bloco de linhas [start_t, end_t) de C e calcula
 *   APENAS esse bloco, lendo A nas mesmas linhas e B inteira.
 *
 * Por que divisão por linhas?
 *   1. NÃO há condição de corrida: cada thread escreve em linhas distintas
 *      de C → nenhum mutex necessário na fase quente. Ganho enorme.
 *   2. Cada thread lê B INTEIRA (N² doubles) repetidamente — mas B fica
 *      quente em cache compartilhado entre threads (L3), e a leitura é
 *      sequencial dentro do loop ikj.
 *   3. A divisão de trabalho é trivial e balanceada: start = t*N/T,
 *      end = (t+1)*N/T. O resto (quando N % T ≠ 0) vai para as primeiras
 *      threads, mesma técnica da Q1.
 *
 * Alternativas consideradas (e descartadas):
 *   - Divisão por COLUNAS de C: pior cache locality — cada thread escreveria
 *     em colunas espalhadas (stride N), gerando cache misses em C. Evitado.
 *   - Divisão por BLOCOS (tiles 2D): mais equilibrada em cargas irregulares,
 *     porém com overhead de gerenciamento e sem ganho real quando as linhas
 *     já são N e T << N (caso aqui). Escolhemos simplicidade + desempenho.
 *   - Divisão por elementos de k (reduction): exigiria mutex ou reduction
 *     explícita em C → condição de corrida ou sincronização pesada. Evitado.
 *
 * O loop interno usa a mesma ordem ikj da versão sequencial, para que a
 * comparação de speedup seja justa.
 */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>

typedef struct {
    int start_row, end_row;  /* [start_row, end_row) */
    int n;
    const double *A, *B;
    double *C;
} ThreadArg;

static void *worker(void *arg) {
    ThreadArg *t = (ThreadArg *)arg;
    int n = t->n;
    const double * __restrict A = t->A;
    const double * __restrict B = t->B;
    double       * __restrict C = t->C;
    for (int i = t->start_row; i < t->end_row; i++) {
        const double *Ai = &A[(size_t)i * n];
        double       *Ci = &C[(size_t)i * n];
        for (int k = 0; k < n; k++) {
            double aik = Ai[k];
            const double *Bk = &B[(size_t)k * n];
            for (int j = 0; j < n; j++) Ci[j] += aik * Bk[j];
        }
    }
    return NULL;
}

static double agora_segundos(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static unsigned long lcg_state;
static void lcg_seed(unsigned long s) { lcg_state = s; }
static double lcg_next(void) {
    lcg_state = lcg_state * 1103515245UL + 12345UL;
    return ((lcg_state >> 16) & 0x7FFF) / 32768.0;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "Uso: %s <n_threads> <N>\n", argv[0]); return 1; }
    int T = atoi(argv[1]);
    int n = atoi(argv[2]);
    if (T <= 0 || n <= 0) { fprintf(stderr, "Parametros invalidos.\n"); return 1; }
    if (T > n) T = n;   /* mais threads que linhas não faz sentido */

    size_t sz = (size_t)n * n;
    double *A = malloc(sz * sizeof(double));
    double *B = malloc(sz * sizeof(double));
    double *C = malloc(sz * sizeof(double));
    if (!A || !B || !C) { fprintf(stderr, "Erro de alocacao.\n"); return 1; }

    lcg_seed(12345UL);
    for (size_t i = 0; i < sz; i++) A[i] = lcg_next();
    for (size_t i = 0; i < sz; i++) B[i] = lcg_next();
    for (size_t i = 0; i < sz; i++) C[i] = 0.0;

    pthread_t *tid  = malloc((size_t)T * sizeof(pthread_t));
    ThreadArg *args = malloc((size_t)T * sizeof(ThreadArg));
    if (!tid || !args) { fprintf(stderr, "Erro de alocacao.\n"); return 1; }

    double t0 = agora_segundos();

    for (int t = 0; t < T; t++) {
        args[t].start_row = (int)((long)t       * n / T);
        args[t].end_row   = (int)((long)(t + 1) * n / T);
        args[t].n         = n;
        args[t].A         = A;
        args[t].B         = B;
        args[t].C         = C;
        if (pthread_create(&tid[t], NULL, worker, &args[t]) != 0) {
            perror("pthread_create"); return 1;
        }
    }
    for (int t = 0; t < T; t++) pthread_join(tid[t], NULL);

    double t1 = agora_segundos();

    double checksum = 0.0;
    for (size_t i = 0; i < sz; i++) checksum += C[i];

    printf("Threads: %d\n", T);
    printf("N: %d\n", n);
    printf("Checksum: %.6f\n", checksum);
    printf("Tempo: %.9f\n", t1 - t0);

    free(A); free(B); free(C); free(tid); free(args);
    return 0;
}
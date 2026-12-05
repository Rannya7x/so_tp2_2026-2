/*
 * produto_escalar_par.c — Produto escalar paralelo com pthreads (Q1)
 * Compilação: gcc -O2 -Wall -pthread produto_escalar_par.c -o produto_escalar_par
 * Uso:        ./produto_escalar_par <n_threads> <tamanho_vetor>
 *
 * Estratégia de particionamento:
 *   Cada thread t recebe o intervalo [ t*n/T , (t+1)*n/T )
 *   onde T = número de threads e n = tamanho do vetor.
 *
 * Por que essa fórmula?
 *   start = (long)t * n / T ;  end = (long)(t+1) * n / T
 *   - Cobre exatamente [0, n) sem sobreposição nem lacunas.
 *   - O RESTO da divisão é distribuído automaticamente: threads iniciais
 *     ficam com 1 elemento a mais quando n não é múltiplo de T. Ex.:
 *     n=10, T=3  →  [0,3) [3,6) [6,10) → tamanhos 3,3,4.
 *   - É a divisão "balanceada" clássica; evita o erro comum de usar
 *     n/T e deixar o resto sem processar (o que geraria resultado errado).
 *
 * Por que reduzir a soma parcial dentro de cada thread (variável local "s")
 * em vez de somar direto num acumulador global?
 *   - Evita condições de corrida e o custo de mutex a cada iteração.
 *   - Acesso a memória exclusivo na fase quente do laço (melhor cache).
 *   - A soma final das T parciais é feita na thread principal, O(T).
 *   - Já é determinístico o suficiente para o propósito didático (a soma
 *     de doubles tem ordem diferente da versão sequencial; o resultado
 *     pode variar minimamente na última casa decimal, o que é normal e
 *     deve ser comentado no relatório).
 */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>

typedef struct {
    long start, end;      /* intervalo [start, end) */
    const double *a, *b;
    double parcial;       /* soma parcial da thread */
} ThreadArg;

static void *worker(void *arg) {
    ThreadArg *t = (ThreadArg *)arg;
    double s = 0.0;
    for (long i = t->start; i < t->end; i++) s += t->a[i] * t->b[i];
    t->parcial = s;
    return NULL;
}

static double agora_segundos(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Uso: %s <n_threads> <tamanho_vetor>\n", argv[0]);
        return 1;
    }
    int    T = atoi(argv[1]);
    long   n = atol(argv[2]);
    if (T <= 0 || n <= 0) { fprintf(stderr, "Parametros invalidos.\n"); return 1; }
    if (T > n) T = (int)n;   /* não faz sentido ter mais threads que elementos */

    double *a = malloc((size_t)n * sizeof(double));
    double *b = malloc((size_t)n * sizeof(double));
    if (!a || !b) { fprintf(stderr, "Erro de alocacao.\n"); return 1; }

    for (long i = 0; i < n; i++) {
        a[i] = 1.0 + (double)(i % 100) * 0.01;
        b[i] = 0.5 + (double)(i % 50)  * 0.02;
    }

    pthread_t *tid   = malloc((size_t)T * sizeof(pthread_t));
    ThreadArg *args  = malloc((size_t)T * sizeof(ThreadArg));
    if (!tid || !args) { fprintf(stderr, "Erro de alocacao.\n"); return 1; }

    double t0 = agora_segundos();

    for (int t = 0; t < T; t++) {
        args[t].start   = (long)t       * n / T;   /* divisão balanceada */
        args[t].end     = (long)(t + 1) * n / T;
        args[t].a       = a;
        args[t].b       = b;
        args[t].parcial = 0.0;
        if (pthread_create(&tid[t], NULL, worker, &args[t]) != 0) {
            perror("pthread_create"); return 1;
        }
    }

    double soma = 0.0;
    for (int t = 0; t < T; t++) {
        pthread_join(tid[t], NULL);
        soma += args[t].parcial;
    }

    double t1 = agora_segundos();

    printf("Threads: %d\n", T);
    printf("Tamanho: %ld\n", n);
    printf("Resultado: %.6f\n", soma);
    printf("Tempo: %.9f\n", t1 - t0);

    free(a); free(b); free(tid); free(args);
    return 0;
}
/*
 * app_par.c — Quebrador de senha MD5 por força bruta (PARALELO) — Q3
 * Compilação: gcc -O2 -Wall -pthread app_par.c -o app_par -lcrypto
 * Uso:
 *   Modo interativo:  ./app_par
 *   Modo batch:       ./app_par <n_threads> <max_len> <senha_alvo>
 *
 * ESTRATÉGIA DE PARALELIZAÇÃO: particionamento do ESPAÇO DE BUSCA.
 *   Para cada comprimento L (1..max_len), o espaço total de 62^L
 *   candidatos é dividido em T partes iguais:
 *       thread t processa índices em [t·62^L/T , (t+1)·62^L/T)
 *   Cada thread converte seu índice em string base-62, calcula MD5 e
 *   compara com o alvo.
 *
 * SINCRONIZAÇÃO:
 *   - g_found: flag atômica (volatile int) que sinaliza "senha achada".
 *     Checada no topo de cada iteração — early exit cooperativo.
 *   - g_result_mutex: protege a string de resultado e a escrita da flag
 *     para evitar corrida quando duas threads acham simultaneamente
 *     (impossível na prática, mas garante consistência).
 *   - g_counter + g_counter_mutex: contador agregado de tentativas,
 *     atualizado em blocos de 500k para não pesar.
 *
 * DEMONSTRAÇÃO VISÍVEL: cada thread imprime "iniciando range" e
 * progresso a cada 500k tentativas. O resultado final (achou/não achou)
 * é impresso com o número total de tentativas — permitindo ao aluno
 * comparar com a versão sequencial e calcular speedup.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <openssl/md5.h>

#define ALPHA_SIZE 62
static const char alphabet[] =
    "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

/* ---------- estado compartilhado entre threads ---------- */
static volatile int g_found = 0;
static char         g_result[16] = {0};
static pthread_mutex_t g_result_mutex = PTHREAD_MUTEX_INITIALIZER;

static long long    g_counter = 0;
static pthread_mutex_t g_counter_mutex = PTHREAD_MUTEX_INITIALIZER;

static int          g_verbose = 0;   /* 1 = modo interativo (prints), 0 = batch */

/* ---------- utilitários ---------- */
static void idx_to_str(long long idx, int len, char *buf) {
    for (int i = len - 1; i >= 0; i--) {
        buf[i] = alphabet[idx % ALPHA_SIZE];
        idx /= ALPHA_SIZE;
    }
    buf[len] = '\0';
}

typedef struct {
    int        tid;
    int        len;
    long long  start, end;                 /* [start, end) */
    unsigned char target[MD5_DIGEST_LENGTH];
} ThreadArg;

/* ---------- corpo da thread ---------- */
static void *worker(void *arg) {
    ThreadArg *a = (ThreadArg *)arg;
    char buf[16];
    unsigned char digest[MD5_DIGEST_LENGTH];
    long long local = 0;

    if (g_verbose) {
        printf("[Thread-%d] iniciando L=%d, range [%lld, %lld) — %lld candidatos\n",
               a->tid, a->len, a->start, a->end, a->end - a->start);
        fflush(stdout);
    }

    for (long long i = a->start; i < a->end; i++) {
        if (g_found) break;                /* early exit cooperativo */

        idx_to_str(i, a->len, buf);
        MD5((unsigned char *)buf, (size_t)a->len, digest);
        local++;

        if (memcmp(digest, a->target, MD5_DIGEST_LENGTH) == 0) {
            pthread_mutex_lock(&g_result_mutex);
            if (!g_found) {
                strcpy(g_result, buf);
                g_found = 1;
                if (g_verbose)
                    printf("\n[Thread-%d] >>> ENCONTROU '%s' <<<\n", a->tid, buf);
            }
            pthread_mutex_unlock(&g_result_mutex);
            break;
        }

        /* progresso a cada 500k tentativas */
        if (g_verbose && (local % 500000 == 0)) {
            printf("[Thread-%d] %lld tentativas (última: '%s')\n",
                   a->tid, local, buf);
            fflush(stdout);
            pthread_mutex_lock(&g_counter_mutex);
            g_counter += 500000;
            pthread_mutex_unlock(&g_counter_mutex);
        }
    }

    long long restante = local % 500000;
    if (restante > 0) {
        pthread_mutex_lock(&g_counter_mutex);
        g_counter += restante;
        pthread_mutex_unlock(&g_counter_mutex);
    }
    return NULL;
}

/* ---------- orquestração: ataca um comprimento L com T threads ---------- */
static void atacar_len(int L, int T, const unsigned char *target) {
    long long total = 1;
    for (int i = 0; i < L; i++) total *= ALPHA_SIZE;
    if (g_verbose) {
        printf("\n[MAIN] L=%d: %lld candidatos, %d threads\n", L, total, T);
        fflush(stdout);
    }

    pthread_t *tids = malloc((size_t)T * sizeof(pthread_t));
    ThreadArg *args = malloc((size_t)T * sizeof(ThreadArg));
    for (int t = 0; t < T; t++) {
        args[t].tid    = t;
        args[t].len    = L;
        args[t].start  = (long long)t       * total / T;
        args[t].end    = (long long)(t + 1) * total / T;
        memcpy(args[t].target, target, MD5_DIGEST_LENGTH);
        if (pthread_create(&tids[t], NULL, worker, &args[t]) != 0) {
            perror("pthread_create"); exit(1);
        }
    }
    for (int t = 0; t < T; t++) pthread_join(tids[t], NULL);
    free(tids); free(args);
}

/* ---------- orquestração principal ---------- */
static int atacar(int T, int max_len, const unsigned char *target, int verbose) {
    g_found = 0;
    g_result[0] = 0;
    g_counter = 0;
    g_verbose = verbose;

    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);

    for (int L = 1; L <= max_len && !g_found; L++)
        atacar_len(L, T, target);

    clock_gettime(CLOCK_MONOTONIC, &t1);
    double dt = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;

    if (verbose) {
        if (g_found) printf("\n>>> SENHA: '%s'\n", g_result);
        else         printf("\n>>> NAO encontrada (max_len=%d)\n", max_len);
        printf("Tentativas (aprox): %lld\nTempo: %.6f\n", g_counter, dt);
    } else {
        if (g_found) printf("Senha: %s\n", g_result);
        else         printf("Senha: NAO_ENCONTRADA\n");
        printf("Tentativas: %lld\nTempo: %.6f\n", g_counter, dt);
    }
    return g_found;
}

int main(int argc, char **argv) {
    /* ---------- MODO BATCH: ./app_par <n_threads> <max_len> <senha_alvo> ---------- */
    if (argc == 4) {
        int T = atoi(argv[1]);
        int max_len = atoi(argv[2]);
        const char *pwd = argv[3];
        if (T < 1 || max_len < 1 || max_len > 6) {
            fprintf(stderr, "Uso: %s <n_threads> <max_len 1..6> <senha>\n", argv[0]);
            return 1;
        }
        unsigned char target[MD5_DIGEST_LENGTH];
        MD5((unsigned char *)pwd, strlen(pwd), target);
        atacar(T, max_len, target, 0);
        return 0;
    }

    /* ---------- MODO INTERATIVO (menu) ---------- */
    unsigned char target[MD5_DIGEST_LENGTH] = {0};
    int have_target = 0;
    int max_len = 4;
    int T = 4;
    char pwd[64] = {0};
    char input[256];

    while (1) {
        printf("\n===== Quebrador MD5 (PARALELO) =====\n");
        printf("Alvo: %s   MaxLen: %d   Threads: %d\n",
               have_target ? "'********'" : "NAO definido", max_len, T);
        printf("1) Definir senha alvo\n");
        printf("2) Definir comprimento maximo (1-6)\n");
        printf("3) Definir numero de threads\n");
        printf("4) Atacar\n");
        printf("5) Sair\n");
        printf("Escolha: "); fflush(stdout);
        if (!fgets(input, sizeof(input), stdin)) break;
        int op = atoi(input);

        if (op == 1) {
            printf("Digite a senha alvo: "); fflush(stdout);
            fgets(input, sizeof(input), stdin);
            input[strcspn(input, "\r\n")] = 0;
            strncpy(pwd, input, sizeof(pwd) - 1);
            MD5((unsigned char *)pwd, strlen(pwd), target);
            have_target = 1;
            printf("Hash MD5 definido.\n");
        } else if (op == 2) {
            printf("Comprimento maximo (1-6): "); fflush(stdout);
            fgets(input, sizeof(input), stdin);
            int v = atoi(input);
            if (v >= 1 && v <= 6) max_len = v;
            else printf("Valor invalido; mantido %d.\n", max_len);
        } else if (op == 3) {
            printf("Numero de threads: "); fflush(stdout);
            fgets(input, sizeof(input), stdin);
            int v = atoi(input);
            if (v >= 1 && v <= 64) T = v;
            else printf("Valor invalido; mantido %d.\n", T);
        } else if (op == 4) {
            if (!have_target) { printf("Defina a senha alvo primeiro!\n"); continue; }
            printf("\nIniciando ataque paralelo com %d threads...\n", T);
            atacar(T, max_len, target, 1);
        } else if (op == 5) {
            break;
        }
    }
    return 0;
}
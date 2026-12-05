/*
 * app_seq.c — Quebrador de senha MD5 por força bruta (SEQUENCIAL) — Q3
 * Compilação: gcc -O2 -Wall app_seq.c -o app_seq -lcrypto
 * Uso:
 *   Modo interativo:  ./app_seq
 *   Modo batch:       ./app_seq <max_len> <senha_alvo>
 *                     (imprime resultado + tempo, sem menu — usado pelo bench)
 *
 * Espaço de busca: senhas de comprimento 1..max_len sobre alfabeto
 *   "0-9A-Za-z" (62 caracteres).  Para L fixo, são 62^L candidatos.
 *
 * Fluxo: para cada comprimento L = 1..max_len, gera todas as 62^L
 * combinações em ordem lexicográfica, calcula MD5 e compara com o alvo.
 * Para no primeiro match (early exit).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <openssl/md5.h>

#define ALPHA_SIZE 62
static const char alphabet[] =
    "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

/* Converte um índice inteiro em string de comprimento L (base 62). */
static void idx_to_str(long long idx, int len, char *buf) {
    for (int i = len - 1; i >= 0; i--) {
        buf[i] = alphabet[idx % ALPHA_SIZE];
        idx /= ALPHA_SIZE;
    }
    buf[len] = '\0';
}

/* Calcula MD5 e compara com o alvo. Retorna 1 se bater. */
static int md5_matches(const char *str, int len, const unsigned char *target) {
    unsigned char digest[MD5_DIGEST_LENGTH];
    MD5((unsigned char *)str, (size_t)len, digest);
    return memcmp(digest, target, MD5_DIGEST_LENGTH) == 0;
}

/* Executa o ataque. verbose=1 imprime progresso; verbose=0 é silencioso. */
static int atacar(int max_len, const unsigned char *target,
                  char *result, int verbose) {
    long long total_tried = 0;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);

    for (int L = 1; L <= max_len; L++) {
        long long total = 1;
        for (int i = 0; i < L; i++) total *= ALPHA_SIZE;
        if (verbose) {
            printf("[SEQ] Comprimento %d: %lld candidatos\n", L, total);
            fflush(stdout);
        }
        char buf[16];
        for (long long i = 0; i < total; i++) {
            idx_to_str(i, L, buf);
            if (md5_matches(buf, L, target)) {
                strcpy(result, buf);
                total_tried += i + 1;
                clock_gettime(CLOCK_MONOTONIC, &t1);
                double dt = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;
                if (verbose) {
                    printf(">>> ENCONTRADA: '%s' (tentativas=%lld)\n", buf, total_tried);
                    printf("Tempo: %.6f\n", dt);
                } else {
                    printf("Senha: %s\n", buf);
                    printf("Tentativas: %lld\n", total_tried);
                    printf("Tempo: %.6f\n", dt);
                }
                return 1;
            }
        }
        total_tried += total;
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double dt = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;
    if (verbose) printf(">>> NAO encontrada (max_len=%d)\nTempo: %.6f\n", max_len, dt);
    else { printf("Senha: NAO_ENCONTRADA\nTempo: %.6f\n", dt); }
    return 0;
}

int main(int argc, char **argv) {
    /* ---------- MODO BATCH: ./app_seq <max_len> <senha_alvo> ---------- */
    if (argc == 3) {
        int max_len = atoi(argv[1]);
        const char *pwd = argv[2];
        if (max_len < 1 || max_len > 6) { fprintf(stderr, "max_len invalido (1..6)\n"); return 1; }
        unsigned char target[MD5_DIGEST_LENGTH];
        MD5((unsigned char *)pwd, strlen(pwd), target);
        char result[16] = {0};
        atacar(max_len, target, result, 0);
        return 0;
    }

    /* ---------- MODO INTERATIVO (menu) ---------- */
    unsigned char target[MD5_DIGEST_LENGTH] = {0};
    int have_target = 0;
    int max_len = 4;
    char pwd[64] = {0};
    char input[256];

    while (1) {
        printf("\n===== Quebrador MD5 (SEQUENCIAL) =====\n");
        printf("Alvo: %s   MaxLen: %d\n",
               have_target ? "'********'" : "NAO definido", max_len);
        printf("1) Definir senha alvo\n");
        printf("2) Definir comprimento maximo (1-6)\n");
        printf("3) Atacar\n");
        printf("4) Sair\n");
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
            if (!have_target) { printf("Defina a senha alvo primeiro!\n"); continue; }
            printf("\nIniciando ataque sequencial...\n");
            char result[16] = {0};
            atacar(max_len, target, result, 1);
        } else if (op == 4) {
            break;
        }
    }
    return 0;
}
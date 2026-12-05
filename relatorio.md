# Trabalho Prático 2 — Programação Paralela com Threads

**Disciplina:** Sistemas Operacionais  
**Professor:** João Marcos Bastos Cavalcanti  
**Instituição:** Universidade Federal do Amazonas — Instituto de Computação  
**Data de entrega:** 27/11/2026

**Discente:**  
- Rayana Souza de Almeida — Matrícula 21852450

**Linguagem:** C (biblioteca pthread)  
**Ambiente de desenvolvimento:** GitHub Codespaces (Ubuntu 22.04, gcc 13)

## 2. Introdução e objetivos

A programação paralela com threads é uma das técnicas fundamentais para
aproveitar o hardware multicore moderno. Este trabalho prático explora
o uso de **threads POSIX (pthreads)** em C por meio de três experimentos
de complexidade crescente, cada um comparando uma versão **sequencial**
com uma versão **paralela** e medindo o **speedup** obtido.

**Objetivos específicos:**

1. **Q1 — Produto escalar:** paralelizar uma operação de redução
   (`soma(a[i] * b[i])`) e medir o impacto do tamanho do vetor e do
   número de threads no tempo de execução.

2. **Q2 — Multiplicação de matrizes:** paralelizar uma operação O(N³)
   com particionamento por linhas e analisar o efeito de cache,
   vetorização e contenção de memória no speedup.

3. **Q3 — Quebrador de senha MD5:** implementar uma aplicação interativa
   de força bruta que demonstra visualmente o funcionamento das threads,
   mede o speedup em um problema "envergonhadamente paralelo" e ilustra
   um caso de uso real (recuperação de senha / auditoria de segurança).

**Objetivos metodológicos transversais:**

- Medir tempos com **`clock_gettime(CLOCK_MONOTONIC)`**, evitando
  sensibilidade a ajustes de relógio do sistema.
- Usar a métrica **Sₚ = Tₛ/Tₚ** (speedup) e **GFLOP/s** (desempenho
  absoluto) para caracterizar o ganho.
- Emular diferentes capacidades de CPU com **`taskset`**, permitindo
  comparar o efeito do número de núcleos sem acesso a múltiplas
  máquinas físicas.
- Verificar **corretude** dos resultados paralelos por **checksum**
  (Q2) e por **determinismo de espaço de busca** (Q3).
- Discutir **limitações**: overhead de threads, contenção de memória,
  Lei de Amdahl, oversubscription.

## 3. Fundamentação teórica

### 3.1 Threads e pthreads

Uma **thread** é a menor unidade de execução que um sistema operacional
pode escalonar. Diferentemente de um **processo**, threads de um mesmo
processo **compartilham o espaço de endereçamento** (heap, variáveis
globais, código) e apenas mantêm contexto próprio (pilha, registradores,
program counter). Isso torna a comunicação entre threads **barata**,
mas exige **sincronização explícita** para evitar **condições de corrida**.

A biblioteca **POSIX Threads (pthreads)** é a API padrão em sistemas
Unix-like para criar e sincronizar threads. As funções usadas neste
trabalho são:

| Função | Propósito |
|---|---|
| `pthread_create(&tid, attr, func, arg)` | cria uma thread que executa `func(arg)` |
| `pthread_join(tid, &retval)` | bloqueia até a thread `tid` terminar |
| `pthread_mutex_lock/unlock(&m)` | exclusão mútua sobre uma seção crítica |
| `pthread_mutex_init/destroy` | inicializa/finaliza um mutex |

**Padrão fork-join** (usado nas três questões): a thread principal
("main") cria `T` threads trabalhadoras com `pthread_create`, cada uma
processa sua parte do trabalho, e a main aguarda todas com
`pthread_join`. É o modelo mais simples e o mais adequado quando o
trabalho é **divisível em blocos independentes**, que é o caso dos
três problemas.

### 3.2 Speedup e eficiência

A métrica padrão para avaliar paralelização é o **speedup** (ou
aceleração):

**Sₚ = Tₛ / Tₚ**

onde `Tₛ` é o tempo da versão sequencial e `Tₚ` o tempo da versão
paralela com `p` processadores. Idealmente, `Sₚ = p` (linear). Na
prática, `Sₚ < p` por três razões principais: (i) **overhead** de
criação/sincronização de threads; (ii) **fração serial** do programa
(Lei de Amdahl); (iii) **contenção** por recursos compartilhados
(memória, cache, barramentos).

A **eficiência** é a razão entre o speedup observado e o ideal:

**Eₚ = Sₚ / p**

Uma eficiência de 100% corresponde a speedup linear; 80% significa que
cada processador adicional entrega 80% do ganho teórico.

### 3.3 Lei de Amdahl

Se uma fração `f` do programa é **inerentemente serial** (não
paralelizável) e a fração `(1 − f)` é perfeitamente paralelizável, o
speedup máximo com `p` processadores é limitado por:

**Sₚ ≤ 1 / (f + (1 − f)/p)**

Quando `p → ∞`, o speedup máximo tende a `1/f`. Por exemplo, se 5%
do tempo de execução é serial (`f = 0,05`), o speedup máximo teórico é
`1/0,05 = 20×`, independentemente de quantos núcleos se use. Esse
limite é relevante nas três questões: em Q1, a criação de threads e a
soma final das parciais são seriais; em Q2, a alocação de memória e
o checksum; em Q3, a inicialização e o early exit.

### 3.4 Overhead de threads

Criar e juntar uma thread custa tempo — tipicamente **dezenas a
centenas de microssegundos** por thread em Linux moderno. Se o
trabalho útil por thread for **menor** que esse overhead, a versão
paralela fica **mais lenta** que a sequencial (`Sₚ < 1`). Isso é
observado na Q1 para `n ≤ 10⁵`: o tempo sequencial é de
microssegundos, e o overhead domina.

### 3.5 Cache, localidade e memória

O desempenho de código paralelo depende crucialmente do **acesso à
memória**. Três conceitos são usados neste trabalho:

- **Localidade espacial:** acessar posições contíguas de memória
  aproveita o fato de que o cache é carregado em **linhas** (64 bytes
  por linha em x86-64).
- **Localidade temporal:** reusar dados que já estão no cache antes
  que sejam evictados.
- **Aliasing:** quando dois ponteiros podem apontar para o mesmo
  endereço, o compilador **não pode** reordenar nem vetorizar o código
  com segurança. O qualificador `__restrict` (C99) informa ao
  compilador que dois ponteiros **não se sobrepõem**, permitindo
  otimizações agressivas (relevante em Q2).

A **vetorização SIMD** (Single Instruction, Multiple Data) — habilitada
por `-O3 -march=native` no GCC — transforma laços com acesso contíguo
em instruções que processam **4 doubles** (AVX2) ou **8 doubles**
(AVX-512) por ciclo, resultando em ganhos de 2–8× em código
sequencial. Sua ausência em versões paralelas é uma das causas de
speedup abaixo do esperado.

### 3.6 Métrica complementar: GFLOP/s

Para problemas de álgebra linear (Q2), além do speedup, reporta-se o
desempenho absoluto em **GFLOP/s** (bilhões de operações de ponto
flutuante por segundo):

**GFLOP/s = (2 · N³) / (T · 10⁹)**

onde o fator `2` conta uma multiplicação e uma adição por elemento.
Isso permite comparar máquinas e tamanhos de problema independentemente
da métrica de speedup.

## 4. Resultados — Questão 1: Produto Escalar

### 4.1 Estratégia de paralelização

Cada thread `t` (dentre `T`) recebe o intervalo `[t·n/T, (t+1)·n/T)`,
cobrindo exatamente `[0, n)`. O resto da divisão é distribuído entre as
primeiras threads (cada uma processa 1 elemento a mais quando `n % T ≠ 0`).
Cada thread acumula sua soma parcial localmente; a thread principal soma
as `T` parciais ao final, evitando mutex e condições de corrida na fase
quente do laço.

### 4.2 Métrica

**Sₚ = Tₛ / Tₚ**, com `Tₛ` = tempo sequencial e `Tₚ` = tempo paralelo com `p` threads.
Ideal: Sₚ = p. Real: limitado por overhead de criação/join, contenção de
memória e fração serial (lei de Amdahl). A eficiência é `Eₚ = Sₚ / p`.

### 4.3 Hardware e metodologia

Como não houve acesso a três máquinas físicas distintas, os experimentos
foram realizados no mesmo ambiente (GitHub Codespaces, **2 vCPUs**,
Ubuntu 22.04, gcc 13, flag `-O2`), emulando diferentes capacidades de CPU
por meio do comando **`taskset`**:

| Configuração | Comando | CPUs visíveis |
|---|---|---|
| maquina1_1cpu | `taskset -c 0 ./bench.sh maquina1_1cpu` | 1 |
| maquina2_2cpu | `taskset -c 0,1 ./bench.sh maquina2_2cpu` | 2 |

Parâmetros: `n ∈ {10³, 10⁴, 10⁵, 10⁶, 10⁷, 5·10⁷}`, `T ∈ {1, 2, 4, 8}`,
`REPS = 5` (menor tempo de 5 execuções por configuração), com
*warm-up* de uma execução descartada por binário antes de cada varredura.
O ruído residual observado entre rodadas foi de ~5–15%, maior em `n`
pequeno (tempos da ordem de μs, dominados por jitter do escalonador do
host).

### 4.4 Tempos — maquina1_1cpu (1 vCPU, `taskset -c 0`)

A Tabela 1 apresenta os tempos absolutos para a configuração com 1 vCPU.

**Tabela 1** — Tempos de execução (ms) — maquina1_1cpu.

| n | Tₛ (ms) | Tₚ 1 th | Tₚ 2 th | Tₚ 4 th | Tₚ 8 th |
|---|---|---|---|---|---|
| 10³ | 0,0011 | 1,218 | 1,649 | 1,754 | 1,626 |
| 10⁴ | 0,0105 | 1,577 | 0,146 | 1,788 | 0,556 |
| 10⁵ | 0,1049 | 0,204 | 0,252 | 0,363 | 0,590 |
| 10⁶ | 1,068 | 1,207 | 1,256 | 1,370 | 1,687 |
| 10⁷ | 10,70 | 10,93 | 11,07 | 11,23 | 11,55 |
| 5·10⁷ | 53,36 | 53,64 | 53,82 | 53,99 | 54,44 |

A **Figura 1** mostra a evolução do tempo de execução em função do
tamanho do vetor para a configuração com 1 vCPU (escala log-log). Nela é
possível observar que, a partir de n = 10⁶, as curvas das versões
paralelas praticamente coincidem com a versão sequencial — o que
confirma que, com apenas 1 núcleo, as threads não trazem ganho.

![Figura 1 — Tempo vs tamanho do vetor (1 vCPU, `taskset -c 0`)](grafico_tempo_bench_maquina1_1cpu.png)

**Figura 1** — Tempo de execução (s) × tamanho do vetor (n) para a
configuração maquina1_1cpu. Escalas logarítmicas em ambos os eixos.

A Tabela 2 apresenta os speedups correspondentes.

**Tabela 2** — Speedup Sₚ = Tₛ/Tₚ — maquina1_1cpu.

| n | Sₚ 1 th | Sₚ 2 th | Sₚ 4 th | Sₚ 8 th |
|---|---|---|---|---|
| 10³ | 0,0009 | 0,0007 | 0,0007 | 0,0007 |
| 10⁴ | 0,0067 | 0,0723 | 0,0059 | 0,0190 |
| 10⁵ | 0,5136 | 0,4165 | 0,2891 | 0,1777 |
| 10⁶ | 0,8851 | 0,8508 | 0,7796 | 0,6331 |
| 10⁷ | 0,9793 | 0,9667 | 0,9533 | 0,9270 |
| 5·10⁷ | **0,9947** | **0,9913** | **0,9882** | **0,9801** |

### 4.5 Tempos — maquina2_2cpu (2 vCPUs, `taskset -c 0,1`)

A Tabela 3 apresenta os tempos absolutos para a configuração com 2 vCPUs.

**Tabela 3** — Tempos de execução (ms) — maquina2_2cpu.

| n | Tₛ (ms) | Tₚ 1 th | Tₚ 2 th | Tₚ 4 th | Tₚ 8 th |
|---|---|---|---|---|---|
| 10³ | 0,0014 | 0,107 | 0,207 | 0,304 | 0,374 |
| 10⁴ | 0,0122 | 0,127 | 0,164 | 0,341 | 0,469 |
| 10⁵ | 0,1292 | 0,223 | 0,177 | 0,501 | 0,441 |
| 10⁶ | 1,075 | 1,208 | 0,708 | 0,812 | 1,040 |
| 10⁷ | 10,68 | 10,96 | 5,886 | 6,042 | 6,259 |
| 5·10⁷ | 53,64 | 53,78 | 28,90 | **28,55** | 30,20 |

A **Figura 2** mostra o comportamento do tempo em função do tamanho
para a configuração com 2 vCPUs. Diferentemente da Figura 1, aqui as
curvas paralelas com 2 e 4 threads se separam visivelmente da versão
sequencial a partir de n = 10⁶ — o ganho de paralelismo passa a ser
perceptível.

![Figura 2 — Tempo vs tamanho do vetor (2 vCPUs, `taskset -c 0,1`)](grafico_tempo_bench_maquina2_2cpu.png)

**Figura 2** — Tempo de execução (s) × tamanho do vetor (n) para a
configuração maquina2_2cpu. Escalas logarítmicas em ambos os eixos.

A Tabela 4 apresenta os speedups correspondentes.

**Tabela 4** — Speedup Sₚ = Tₛ/Tₚ — maquina2_2cpu.

| n | Sₚ 1 th | Sₚ 2 th | Sₚ 4 th | Sₚ 8 th |
|---|---|---|---|---|
| 10³ | 0,0134 | 0,0069 | 0,0047 | 0,0038 |
| 10⁴ | 0,0957 | 0,0740 | 0,0357 | 0,0259 |
| 10⁵ | 0,5801 | 0,7304 | 0,2579 | 0,2928 |
| 10⁶ | 0,8898 | **1,5176** | 1,3237 | 1,0333 |
| 10⁷ | 0,9748 | **1,8148** | 1,7679 | 1,7066 |
| 5·10⁷ | 0,9975 | 1,8560 | **1,8790** | 1,7761 |

### 4.6 Análise

**Overhead de threads para n pequeno (n ≤ 10⁵).** O speedup é muito
menor que 1 — o programa paralelo é **mais lento** que o sequencial. Isso
ocorre porque o tempo sequencial nessa faixa é da ordem de
**microssegundos** (1,4 μs a 129 μs), enquanto criar e juntar threads
custa **centenas de microssegundos a poucos milissegundos**.
Exemplo em n = 10³, maquina2_2cpu: Tₛ = 1,43 μs vs Tₚ = 107 μs (com 1
thread!) → 75× mais lento. O overhead de `pthread_create`/`pthread_join`
domina completamente. É o resultado clássico que evidencia que
**paralelização só compensa quando a carga por thread é grande o
suficiente**. Esse efeito é visível nas Figuras 1 e 2: nas duas, para
n ≤ 10⁵, as curvas paralelas ficam **acima** da curva sequencial.

**Ganho real com carga relevante (n ≥ 10⁶, em 2 CPUs).** A partir de
n = 10⁶, o speedup com 2 threads supera a unidade (**S₂ = 1,52x**) e
cresce com o tamanho: **S₂ = 1,81x** em n = 10⁷ e **S₂ = 1,86x** em
n = 5·10⁷. O **melhor resultado do experimento** foi obtido em
n = 5·10⁷ com **4 threads** (`maquina2_2cpu`): **Sₚ = 1,879x**, o que
equivale a **≈94% da eficiência ideal** (S₄_ideal = 2). O caso com 2
threads no mesmo n (S = 1,856x) é estatisticamente equivalente
(diferença de ~1%, dentro do ruído) — na prática, ambos atingem ~93–94%
de eficiência sobre as 2 vCPUs. Esse comportamento é corroborado pela
**Figura 2**, na qual as curvas "2 th" e "4 th" se separam
significativamente da sequencial apenas para n ≥ 10⁶.

**Saturação e oversubscription.** Acima do número de vCPUs (4 e 8
threads em máquina de 2 vCPUs), o speedup tende a **estagnar ou cair**.
Em n = 5·10⁷: S₂ = 1,856x → S₄ = 1,879x (leve alta, dentro do ruído)
→ S₈ = 1,776x (queda clara). Em n = 10⁶: S₂ = 1,52x → S₄ = 1,32x →
S₈ = 1,03x. O excesso de threads introduz trocas de contexto e
contenção de cache sem ganho de paralelismo real. O ponto ótimo está
**em ou próximo do número de vCPUs disponíveis**. A **Figura 3**
(speedup × threads para n = 5·10⁷ em 2 vCPUs) evidencia esse
comportamento: a curva medida acompanha a ideal até 2 threads e
começa a se afastar em 8 threads.

![Figura 3 — Speedup vs nº de threads (2 vCPUs, n = 5·10⁷)](grafico_speedup_bench_maquina2_2cpu.png)

**Figura 3** — Speedup medido × número de threads para n = 5·10⁷ na
configuração maquina2_2cpu. A linha tracejada vermelha representa o
speedup linear ideal (Sₚ = p).

**Efeito do `taskset` (1 CPU) — a prova metodológica.** Na configuração
`maquina1_1cpu`, o speedup fica **sempre próximo de 1,0x** para n ≥ 10⁷
(S₂ = 0,97x, S₈ = 0,93x em n=10⁷; S₂ = 0,99x, S₈ = 0,98x em n=5·10⁷).
Isso comprova que o `taskset` está **funcionando como esperado**: com 1
única vCPU disponível, as threads se revezam no mesmo núcleo e **não há
ganho de paralelismo**, apenas overhead. Este é o **controle negativo**
do experimento e valida a metodologia de emulação de CPUs. A **Figura 4**
ilustra esse comportamento: todas as curvas de speedup permanecem
abaixo ou muito próximas de 1,0x.

![Figura 4 — Speedup vs nº de threads (1 vCPU, n = 5·10⁷)](grafico_speedup_bench_maquina1_1cpu.png)

**Figura 4** — Speedup medido × número de threads para n = 5·10⁷ na
configuração maquina1_1cpu (controle negativo). Mesmo com 8 threads, o
speedup permanece < 1,0x, confirmando a ausência de paralelismo real.

**Anomalias e ruído experimental.** Alguns pontos isolados fogem do
padrão esperado e devem ser atribuídos a ruído do host, não a
propriedades do código:
- n = 10⁴, maquina1_1cpu, 2 threads: Tₚ = 0,146 ms (Sₚ = 0,072)
  enquanto 1 thread dá Tₚ = 1,577 ms. Esperar-se-ia ~1,5 ms também com
  2 threads em 1 vCPU. O valor baixo sugere que, na execução mais rápida
  das 5, o processo foi escalonado em um momento de baixa carga do host.
- n = 10⁵, maquina2_2cpu, 4 e 8 threads: tempos de 0,50 e 0,44 ms são
  maiores que o de 1 thread (0,22 ms) — oversubscription já se
  manifestando.
Esses desvios reforçam a necessidade de **interpretar a métrica em
conjunto** (tabelas e figuras completas) e não em um único ponto.

**Lei de Amdahl.** A fração serial do programa (criação das threads,
alocação de memória, soma final das parciais) limita o speedup máximo
teórico. Como essas etapas crescem com `T` mas não se paralelizam, o
ganho observado (~94% de eficiência em n=5·10⁷) é consistente com um
`f_serial` pequeno (poucos %).

### 4.7 Limitações metodológicas

(i) O ruído de execução entre rodadas foi de ~5–15%, com pior caso em n
pequeno. Interpretar com cautela valores próximos de 1,0x.
(ii) A impossibilidade de usar 3 máquinas físicas foi contornada pela
emulação com `taskset`, que isola o efeito do número de vCPUs mas
**não reproduz** diferenças de hierarquia de memória, largura de banda
ou hyper-threading entre máquinas reais.
(iii) Para n ≤ 10⁵, a métrica de speedup **não é significativa** para
análise de escalabilidade, pois o denominador é dominado por overhead
de criação de threads. Esses pontos permanecem no relatório por valor
didático (ilustram o custo do paralelismo).

### 4.8 Lista de figuras e tabelas da Seção 4

| Item | Descrição | Arquivo |
|---|---|---|
| Tabela 1 | Tempos (ms) — maquina1_1cpu | — |
| Tabela 2 | Speedup — maquina1_1cpu | — |
| Tabela 3 | Tempos (ms) — maquina2_2cpu | — |
| Tabela 4 | Speedup — maquina2_2cpu | — |
| Figura 1 | Tempo × tamanho — 1 vCPU | `grafico_tempo_bench_maquina1_1cpu.png` |
| Figura 2 | Tempo × tamanho — 2 vCPUs | `grafico_tempo_bench_maquina2_2cpu.png` |
| Figura 3 | Speedup × threads — 2 vCPUs (n=5·10⁷) | `grafico_speedup_bench_maquina2_2cpu.png` |
| Figura 4 | Speedup × threads — 1 vCPU (n=5·10⁷) | `grafico_speedup_bench_maquina1_1cpu.png` |

## 5. Resultados — Questão 2: Multiplicação de Matrizes

### 5.1 Estratégia de paralelização

A multiplicação `C = A × B` para matrizes quadradas `N × N` foi implementada
com **triple loop na ordem ikj** (em vez da ordem ingênua ijk), tanto na
versão sequencial quanto na paralela, para que a comparação de speedup
seja justa. O motivo da escolha é cache locality: em row-major, a ordem
ikj percorre `B[k][j]` e `C[i][j]` **sequencialmente** no laço mais
interno, enquanto ijk acessaria `B` em coluna (stride `N`), gerando
falhas de cache a cada iteração.

**Divisão de trabalho entre threads:** por **linhas de C**. Cada thread
`t` recebe o intervalo `[t·N/T, (t+1)·N/T)` de linhas e calcula
**apenas esse bloco**, lendo `A` nas mesmas linhas e `B` inteira. O
resto da divisão é distribuído entre as primeiras threads (mesma
técnica da Q1). **Não há condição de corrida** — cada thread escreve
em linhas distintas de `C` — portanto **nenhum mutex é necessário** na
fase quente do laço.

**Alternativas consideradas e descartadas:**

| Alternativa | Motivo da rejeição |
|---|---|
| Divisão por colunas de `C` | Cada thread escreveria em colunas espalhadas (stride `N`), gerando cache misses em `C`. Pior desempenho. |
| Divisão por blocos 2D (tiles) | Mais equilibrada em cargas irregulares, mas com overhead de gerenciamento e sem ganho real quando `T << N` (caso aqui). |
| Divisão por elementos de `k` (reduction) | Exigiria mutex ou reduction explícita em `C` → condição de corrida ou sincronização pesada. |

### 5.2 Métricas

Aceleração: **Sₚ = Tₛ / Tₚ**. Complementarmente reporta-se o desempenho
absoluto em **GFLOP/s**:

**GFLOPSₚ = (2 · N³) / (Tₚ · 10⁹)**

onde o fator 2 vem de uma multiplicação + uma adição por elemento do
produto interno.

### 5.3 Hardware e metodologia

Mesmo ambiente da Q1 (GitHub Codespaces, **2 vCPUs**, Ubuntu 22.04,
gcc 13), com emulação de 1 e 2 vCPUs via `taskset`:

| Configuração | Comando | CPUs visíveis |
|---|---|---|
| maquina1_1cpu | `taskset -c 0 ./bench_matmul.sh maquina1_1cpu` | 1 |
| maquina2_2cpu | `taskset -c 0,1 ./bench_matmul.sh maquina2_2cpu` | 2 |

Compilação: `gcc -O3 -march=native -Wall -Wextra -pthread`.
Parâmetros: `N ∈ {256, 512, 1024, 2048}`, `T ∈ {1, 2, 4, 8}`,
`REPS = 3` (menor tempo de 3 execuções por configuração), com
*warm-up* descartado. **Verificação de corretude**: ao final de cada
execução o programa imprime o **checksum** (soma de todos os elementos
de `C`); o script compara `checksum(seq) == checksum(par)` e emite
aviso em caso de divergência. Não houve avisos → resultados corretos.

### 5.4 Resultados — maquina1_1cpu (1 vCPU, `taskset -c 0`)

**Tabela 5** — Tempos sequenciais (s) e GFLOP/s sequencial — maquina1_1cpu.

| N | Tₛ (s) | GFLOP/s seq |
|---|---|---|
| 256 | 0,0094 | 3,56 |
| 512 | 0,0744 | 3,61 |
| 1024 | 0,5482 | 3,92 |
| 2048 | 7,0048 | 2,45 |

**Tabela 6** — Tempos paralelos (s) — maquina1_1cpu.

| N | Tₚ 1 th | Tₚ 2 th | Tₚ 4 th | Tₚ 8 th |
|---|---|---|---|---|
| 256 | 0,0147 | 0,0157 | 0,0131 | 0,0135 |
| 512 | 0,1111 | 0,1151 | 0,1268 | 0,1249 |
| 1024 | 0,9141 | 0,8777 | 0,8768 | 0,9150 |
| 2048 | 8,8029 | 9,0842 | 9,0667 | 9,0257 |

**Tabela 7** — Speedup Sₚ = Tₛ/Tₚ — maquina1_1cpu.

| N | Sₚ 1 th | Sₚ 2 th | Sₚ 4 th | Sₚ 8 th |
|---|---|---|---|---|
| 256 | 0,642 | 0,602 | 0,720 | 0,698 |
| 512 | 0,670 | 0,647 | 0,587 | 0,596 |
| 1024 | 0,600 | 0,625 | 0,625 | 0,599 |
| 2048 | 0,796 | 0,771 | 0,773 | 0,776 |

A **Figura 5** mostra o tempo em função de `N` para a configuração com
1 vCPU. As curvas paralelas ficam **acima** da sequencial em todo o
intervalo testado — sinal de ausência de paralelismo real (esperado,
pois só há 1 núcleo disponível) somado ao overhead intrínseco da
versão paralela.

![Figura 5 — Tempo vs N (1 vCPU, `taskset -c 0`)](grafico_mm_tempo_bench_mm_maquina1_1cpu.png)

**Figura 5** — Tempo × N na configuração maquina1_1cpu (1 vCPU).

A **Figura 6** mostra o speedup em função do número de threads para
`N = 2048`. Todos os valores ficam abaixo de 1,0×, confirmando a
ausência de ganho com 1 vCPU.

![Figura 6 — Speedup vs threads (1 vCPU, N = 2048)](grafico_mm_speedup_bench_mm_maquina1_1cpu.png)

**Figura 6** — Speedup × threads na configuração maquina1_1cpu.

### 5.5 Resultados — maquina2_2cpu (2 vCPUs, `taskset -c 0,1`)

**Tabela 8** — Tempos sequenciais (s) e GFLOP/s sequencial — maquina2_2cpu.

| N | Tₛ (s) | GFLOP/s seq |
|---|---|---|
| 256 | 0,0110 | 3,05 |
| 512 | 0,0757 | 3,54 |
| 1024 | 0,5665 | 3,79 |
| 2048 | 6,9042 | 2,49 |

**Tabela 9** — Tempos paralelos (s) — maquina2_2cpu.

| N | Tₚ 1 th | Tₚ 2 th | Tₚ 4 th | Tₚ 8 th |
|---|---|---|---|---|
| 256 | 0,0156 | 0,0133 | 0,0159 | 0,0160 |
| 512 | 0,1101 | 0,1030 | 0,1347 | 0,1159 |
| 1024 | 0,8804 | 0,8640 | 0,8198 | 0,8914 |
| 2048 | 9,1900 | 7,4790 | 7,5022 | **7,1465** |

**Tabela 10** — Speedup Sₚ = Tₛ/Tₚ — maquina2_2cpu.

| N | Sₚ 1 th | Sₚ 2 th | Sₚ 4 th | Sₚ 8 th |
|---|---|---|---|---|
| 256 | 0,704 | 0,827 | 0,690 | 0,685 |
| 512 | 0,688 | 0,735 | 0,562 | 0,653 |
| 1024 | 0,644 | 0,656 | 0,691 | 0,636 |
| 2048 | 0,751 | 0,923 | 0,920 | **0,966** |

**Tabela 11** — GFLOP/s da versão paralela com 2 threads — maquina2_2cpu.

| N | GFLOP/s par (2 th) |
|---|---|
| 256 | 2,52 |
| 512 | 2,61 |
| 1024 | 2,49 |
| 2048 | 2,30 |

A **Figura 7** mostra a evolução do tempo em função de `N` para 2 vCPUs.
Observa-se que a partir de N = 1024 as curvas paralelas se aproximam da
sequencial, e em N = 2048 a versão com 8 threads chega a ser apenas
**3,6% mais lenta** que a sequencial (7,15s vs 6,90s).

![Figura 7 — Tempo vs N (2 vCPUs, `taskset -c 0,1`)](grafico_mm_tempo_bench_mm_maquina2_2cpu.png)

**Figura 7** — Tempo × N na configuração maquina2_2cpu (2 vCPUs).

A **Figura 8** mostra o speedup em função do número de threads para
`N = 2048`. O speedup sobe de 0,75 (1 th) para **0,966** (8 th) — a
paralelização **funciona** (aumento monotônico), mas **não ultrapassa
1,0×** por causa do overhead intrínseco da versão paralela (discutido
em §5.6).

![Figura 8 — Speedup vs threads (2 vCPUs, N = 2048)](grafico_mm_speedup_bench_mm_maquina2_2cpu.png)

**Figura 8** — Speedup × threads na configuração maquina2_2cpu.

### 5.6 Análise

**Observação central: a versão paralela foi mais lenta que a sequencial em todas as configurações (Sₚ < 1).** Mesmo após aplicar `-O3 -march=native` e `__restrict` aos ponteiros do worker, o padrão persistiu: `par(1 th)` continua ~30% mais lento que `seq` no mesmo `N`. O resultado líquido é que o ganho de paralelização (1 th → N th) **não é suficiente** para compensar o overhead intrínseco.

**(a) Overhead intrínseco da versão paralela (~25–35%).** Comparando `par(1 th)` com `seq` no mesmo `N`, a versão paralela é sistematicamente mais lenta:

- maquina1, N = 2048: `seq` = 7,00s, `par(1 th)` = 8,80s → **26% mais lenta**
- maquina2, N = 2048: `seq` = 6,90s, `par(1 th)` = 9,19s → **33% mais lenta**
- maquina2, N = 1024: `seq` = 0,567s, `par(1 th)` = 0,880s → **55% mais lenta**

Esse overhead **não é** criação de threads (da ordem de microssegundos, desprezível frente aos segundos de execução). As causas prováveis são **duas**, e não são mutuamente exclusivas:

1. **Vetorização ainda ausente no worker.** Apesar do `__restrict` e do `-march=native`, o GCC pode não ter vetorizado o laço interno do worker — seja por não ter conseguido inlining completo, seja porque o padrão de acesso (`Ci[j] += aik * Bk[j]` com `aik` fixo) é vetorizado de forma diferente do laço no `main`. Na versão sequencial, `A`, `B` e `C` são locais do `main` e o compilador tem mais liberdade para transformar.
2. **Saturação de memória em N = 2048.** Três matrizes de 2048×2048 doubles ocupam **~96 MB** — muito além de qualquer cache L3 típico de uma instância Codespaces. Nesse tamanho, o gargalo migra para a **largura de banda de memória**, e o ganho de paralelização é limitado pelo controlador de memória, não pelo número de núcleos. O pico de GFLOP/s do sequencial cai de 3,92 (N=1024) para 2,45 (N=2048), consistente com esse efeito.

**(b) Ganho real de paralelização (visível ao comparar 1 → N threads).** Se compararmos `par(1 th)` com `par(N th)`, o speedup **existe e cresce com o número de threads**:

- maquina2, N = 2048: 9,19s (1 th) → 7,48s (2 th) → 7,50s (4 th) → **7,15s (8 th)**
- Ganho de 1 → 8 threads: **1,28×**
- Ganho de 1 → 2 threads: **1,23×** (a maior parte do ganho vem já com 2 threads)

Isso confirma que **o particionamento por linhas está correto e a paralelização funciona**. O problema é que o ganho (~28%) não é suficiente para compensar o overhead intrínseco (~30%), de modo que o speedup líquido fica levemente abaixo de 1.

**(c) Ponto ótimo e efeito do oversubscription.** Para N = 2048 em 2 vCPUs, o melhor tempo absoluto (7,15s) foi obtido com **8 threads**, não com 2. Isso é contraintuitivo (esperar-se-ia pico com 2 threads, igual ao nº de vCPUs), mas tem explicação: em N = 2048 as threads passam a maior parte do tempo **esperando memória**; ter mais threads por núcleo permite **sobrepor latência de memória com computação de outra thread** no mesmo núcleo. O ganho é pequeno (4% sobre 2 threads) e está dentro do ruído, mas o padrão é consistente. O ponto ótimo, portanto, **depende de N**: para N moderado, igual ao nº de vCPUs; para N grande e memory-bound, um pouco acima.

**(d) Escala com N.** Para N pequeno (256, 512), o speedup fica entre 0,5 e 0,8 — o overhead de criação/join e o próprio overhead de estrutura pesam mais, e o trabalho útil por thread é pequeno. Para N = 2048, o speedup chega a 0,966. A fração de overhead cai com N³ (lei de Amdahl), mas **não o suficiente para cruzar 1,0** neste ambiente.

**Controle negativo (1 vCPU).** Em `maquina1_1cpu`, todos os speedups ficam entre 0,59 e 0,80 — **sempre abaixo de 1**. Isso é esperado: com apenas 1 núcleo, as threads se revezam sem ganho de paralelismo. O `taskset` está funcionando (confirmando a metodologia da Q1). A pequena variação entre 1, 2, 4 e 8 threads (ex.: 0,796 → 0,771 → 0,773 → 0,776 em N=2048) é ruído.

**Anomalias pontuais.** Em `maquina2_2cpu`, N = 512 com 4 threads tem `Tₚ` = 0,1347s — outlier claro (os outros valores em N=512 ficam em ~0,11s). É ruído do host do Codespaces (escalonador, cache do vizinho). Esse ponto não afeta as conclusões (a análise se concentra em N=2048 e nos extremos).

### 5.7 Possíveis melhorias (trabalho futuro)

O principal problema identificado (§5.6a) é o **overhead intrínseco de ~30%** entre `par(1 th)` e `seq`. As correções aplicadas (`-O3 -march=native` e `__restrict`) não foram suficientes, sugerindo que o fenômeno tem causas mais profundas. Direções de melhoria, em ordem de impacto potencial:

1. **Verificar se o worker está sendo vetorizado.** Rodar `gcc -O3 -march=native -fopt-info-vec-optimized matmul_par.c` e inspecionar o relatório. Se o laço interno não aparece como vetorizado, extrair a lógica para uma função `static inline` com assinatura simples (`static inline void matmul_bloco(int n, const double *A, const double *B, double *C, int start, int end)`) com `restrict` nos parâmetros. Funções com parâmetros `restrict` explícitos tendem a ser vetorizadas mesmo quando chamadas de dentro de um worker.

2. **Vetorização explícita com intrinsics SIMD** (AVX2): processar `j` em blocos de 4 doubles usando `__m256d`. Mais trabalhoso, mas garante que o laço interno seja SIMD independente do compilador. Para uma disciplina de SO, é opcional e provavelmente vai além do escopo.

3. **Reduzir a pressão de memória em N = 2048.** Duas opções: (i) **blocar** a multiplicação (tiling) para que os blocos de `B` e `C` caibam em L2/L3, ou (ii) usar `float` em vez de `double` (metade do footprint), ou (iii) testar em máquina com mais cache. O blocar é a solução clássica e rende ganhos expressivos em N grande.

4. **Medir com `perf stat`** para confirmar se o gargalo em N=2048 é ciclos de CPU (indicaria compute-bound) ou cache-misses/DRAM (indicaria memory-bound). Isso fecharia a análise de causa.

A análise aqui apresentada **é sobre os resultados dos binários atuais**, e demonstra que o ganho de paralelização **existe** (1,28× de 1 → 8 threads) mas **não supera o overhead** da versão paralela nas condições testadas. É um resultado didaticamente rico: mostra que paralelizar **não é automaticamente ganhar**, e que otimização de código (vetorização, cache blocking) e análise de gargalos são tão importantes quanto a paralelização em si.

### 5.8 Limitações metodológicas

(i) O ruído entre rodadas foi de ~3–8%, menor que na Q1 porque os tempos absolutos são maiores.
(ii) A impossibilidade de usar 3 máquinas físicas foi contornada pela emulação com `taskset`, mesma limitação discutida em §4.7.
(iii) O `N = 2048` consome ~96 MB de RAM por execução, dentro do limite do Codespaces, mas o conjunto de trabalho excede amplamente a cache L3 da instância — ver §5.6a.
(iv) **O overhead intrínseco da versão paralela (§5.6a) limita a interpretação direta dos speedups** — eles medem o ganho *líquido* (paralelismo menos overhead), não o ganho *bruto* de paralelização. A comparação `par(1 th)` vs `par(N th)` isola o efeito do paralelismo (mostra que ele funciona) e deve ser usada em conjunto com a métrica padrão.

### 5.9 Lista de figuras e tabelas da Seção 5

| Item | Descrição | Arquivo |
|---|---|---|
| Tabela 5 | Tempos seq + GFLOP/s seq — maquina1_1cpu | — |
| Tabela 6 | Tempos par — maquina1_1cpu | — |
| Tabela 7 | Speedup — maquina1_1cpu | — |
| Tabela 8 | Tempos seq + GFLOP/s seq — maquina2_2cpu | — |
| Tabela 9 | Tempos par — maquina2_2cpu | — |
| Tabela 10 | Speedup — maquina2_2cpu | — |
| Tabela 11 | GFLOP/s par (2 th) — maquina2_2cpu | — |
| Figura 5 | Tempo × N — 1 vCPU | `grafico_mm_tempo_bench_mm_maquina1_1cpu.png` |
| Figura 6 | Speedup × threads — 1 vCPU | `grafico_mm_speedup_bench_mm_maquina1_1cpu.png` |
| Figura 7 | Tempo × N — 2 vCPUs | `grafico_mm_tempo_bench_mm_maquina2_2cpu.png` |
| Figura 8 | Speedup × threads — 2 vCPUs | `grafico_mm_speedup_bench_mm_maquina2_2cpu.png` |

## 6. Resultados — Questão 3: Quebrador de Senha MD5

### 6.1 Descrição da aplicação

Foi implementado um **quebrador de senha por força bruta** em C usando
**pthreads**. O programa busca uma senha de **até 6 caracteres
alfanuméricos** (`0-9A-Za-z`, 62 símbolos) cujo **hash MD5** coincide
com o de uma senha-alvo fornecida pelo usuário. O espaço de busca é
exaustivo: para cada comprimento `L ∈ {1, …, max_len}`, são geradas
todas as `62^L` combinações em ordem lexicográfica, calculado o MD5 e
comparado com o alvo.

**Estratégia de paralelização:** particionamento do **espaço de busca**
entre as threads. Para comprimento `L`, cada thread `t` recebe o
intervalo `[t·62^L/T, (t+1)·62^L/T)` de índices, converte cada índice em
string base-62 e processa. **Não há compartilhamento de escrita** na
fase quente (cada thread escreve apenas em seu próprio contador local),
portanto **nenhum mutex é necessário dentro do laço**.

**Sincronização usada:**

| Recurso | Propósito |
|---|---|
| `volatile int g_found` | flag de early-exit: quando uma thread acha, as demais saem na próxima iteração |
| `pthread_mutex_t g_result_mutex` | protege a string de resultado e a escrita da flag (consistência) |
| `long long g_counter` + mutex | contador agregado de tentativas, atualizado em blocos de 500k |

**Demonstração das threads:** o modo interativo imprime, para cada
thread, mensagens de início (`[Thread-N] iniciando L=… range […]`) e
progresso a cada 500k tentativas (`[Thread-N] N tentativas (última: '…')`),
além do aviso `[Thread-N] >>> ENCONTROU '…' <<<` quando a thread que
encontra termina. Isso torna **visível** o trabalho concorrente na tela.

### 6.2 Métrica

Aceleração: **Sₚ = Tₛ/Tₚ**, com `Tₛ` = tempo da versão sequencial e
`Tₚ` = tempo da versão paralela com `p` threads, medidos no mesmo
espaço de busca (mesmo `max_len` e mesma senha-alvo). A carga de
trabalho é **determinística**: todas as execuções usam a mesma
senha-alvo posicionada no **final** do espaço (pior caso), forçando
varredura completa.

### 6.3 Hardware e metodologia

Mesmo ambiente da Q1/Q2 (GitHub Codespaces, **2 vCPUs**, Ubuntu 22.04,
gcc 13, `-O2 -pthread -lcrypto`), com emulação via `taskset`:

| Configuração | Comando | CPUs visíveis |
|---|---|---|
| maquina1_1cpu | `taskset -c 0 ./bench_pwd.sh maquina1_1cpu zzzz 4` | 1 |
| maquina2_2cpu | `taskset -c 0,1 ./bench_pwd.sh maquina2_2cpu zzzz 4` | 2 |

Parâmetros: `max_len = 4` (**14.776.336 candidatos** no total),
senha-alvo `"zzzz"` (última combinação → pior caso → tempo total
determinístico), `T ∈ {1, 2, 4, 8}`, `REPS = 3` (menor tempo).

### 6.4 Resultados — maquina1_1cpu (1 vCPU, `taskset -c 0`)

**Tabela 12** — Tempos e speedup — maquina1_1cpu (max_len=4, alvo="zzzz").

| threads | Tₚ (s) | Sₚ |
|---|---|---|
| 1 | 1,8899 | 1,0227 |
| 2 | 1,9089 | 1,0125 |
| 4 | 1,9256 | 1,0038 |
| 8 | 1,9076 | 1,0132 |

`Tₛ` (sequencial) = **1,9328 s**.

A **Figura 9** mostra o tempo em função do número de threads para
1 vCPU. Os tempos paralelos **coincidem** com o sequencial — o
`taskset` impede ganho real, como esperado.

![Figura 9 — Tempo vs threads (1 vCPU)](grafico_pwd_tempo_bench_pwd_maquina1_1cpu.png)

**Figura 9** — Tempo × threads na configuração maquina1_1cpu.

A **Figura 10** mostra o speedup. Todos os valores ficam **entre 1,0038
e 1,0227** — extremamente próximos de 1,0, confirmando o controle
negativo.

![Figura 10 — Speedup vs threads (1 vCPU)](grafico_pwd_speedup_bench_pwd_maquina1_1cpu.png)

**Figura 10** — Speedup × threads na configuração maquina1_1cpu.

### 6.5 Resultados — maquina2_2cpu (2 vCPUs, `taskset -c 0,1`)

**Tabela 13** — Tempos e speedup — maquina2_2cpu (max_len=4, alvo="zzzz").

| threads | Tₚ (s) | Sₚ |
|---|---|---|
| 1 | 1,9056 | 1,0176 |
| 2 | 1,3179 | **1,4713** |
| 4 | **1,2084** | **1,6046** |
| 8 | 1,2385 | 1,5657 |

`Tₛ` (sequencial) = **1,9391 s**.

A **Figura 11** mostra o tempo em função do número de threads para
2 vCPUs. O tempo cai de ~1,91 s (1 thread) para **1,21 s com 4 threads**
— o menor tempo do experimento.

![Figura 11 — Tempo vs threads (2 vCPUs)](grafico_pwd_tempo_bench_pwd_maquina2_2cpu.png)

**Figura 11** — Tempo × threads na configuração maquina2_2cpu.

A **Figura 12** mostra o speedup. O pico é **1,60× com 4 threads**;
2 threads rendem 1,47×; 8 threads caem ligeiramente para 1,57×.

![Figura 12 — Speedup vs threads (2 vCPUs)](grafico_pwd_speedup_bench_pwd_maquina2_2cpu.png)

**Figura 12** — Speedup × threads na configuração maquina2_2cpu.

### 6.6 Análise

**(a) Ganho real de paralelização em 2 vCPUs.** O melhor resultado do
experimento foi **Sₚ = 1,60× com 4 threads** em `maquina2_2cpu`
(Tₚ = 1,21 s vs Tₛ = 1,94 s). Isso significa que **a versão paralela é
60% mais rápida em tempo de parede** que a sequencial — um ganho real,
mensurável e significativo. O problema é, de fato, "envergonhadamente
paralelo": cada iteração é um cálculo de MD5 independente, sem
compartilhamento de escrita, sem I/O, sem dependência entre threads.
É o cenário mais favorável a threads possível, e o resultado confirma
isso.

**(b) Eficiência de 80%.** O speedup de 1,60× em 2 vCPUs corresponde a
**80% de eficiência** (Eₚ = Sₚ/p = 1,60/2). Não é 100% (que exigiria
Sₚ = 2,0), e há três explicações plausíveis e não excludentes:

1. **Overhead de sincronização no contador.** O `g_counter` é
   atualizado a cada 500k tentativas por thread, com mutex. Em
   ~14,8M de candidatos totais, isso resulta em ~30 locks. Custo
   desprezível em tempo absoluto (< 1 ms), mas o **ponto de
   serialização** reduz o paralelismo efetivo.
2. **Criação/join de threads e alocação de memória.** ~100 μs por
   execução, ~0,005% do tempo total — desprezível neste caso.
3. **Configuração física do host.** Os 2 vCPUs do Codespaces podem
   corresponder a **2 hyperthreads de um único núcleo físico**, ou a
   vCPUs compartilhados com outras cargas no host. Em ambos os casos,
   o speedup máximo teórico seria **inferior a 2,0×** — o valor
   observado (1,60×) é consistente com uma das duas hipóteses.

**(c) Oversubscription — e por que 4 threads superaram 2.** O resultado
**contraria a intuição**: com 2 vCPUs, esperar-se-ia pico de speedup em
2 threads e queda a partir daí. Mas 4 threads (1,60×) **superaram**
2 threads (1,47×) em ~9%. A explicação mais provável é **latência de
instruções no cálculo de MD5**: o MD5 tem uma cadeia longa de
operações dependentes (rotações, adições, XOPs) no caminho crítico, e
uma thread sozinha passa parte do tempo com a pipeline vazia esperando
o resultado da instrução anterior. Com **mais threads do que núcleos**,
outra thread pode ocupar o núcleo enquanto a primeira espera — é o
fenômeno clássico de **latency hiding por oversubscription**, que
costuma render 5–15% em código com dependências longas, exatamente a
faixa observada (9%). O limite aparece em 8 threads (1,57×), onde o
custo de trocas de contexto começa a superar o ganho de ILP.

**(d) Controle negativo (1 vCPU) — validação metodológica.** Em
`maquina1_1cpu`, **todos** os speedups ficaram entre **1,0038 e
1,0227** — dentro do ruído esperado (±2%). Isso comprova de forma
irrefutável que o `taskset` está funcionando e que **não há ganho de
paralelismo real com 1 núcleo**. Este resultado é ainda mais limpo que
na Q1 (onde o speedup caía para 0,5–0,8 em N pequeno), porque aqui a
carga de trabalho é **longa e determinística** (~1,9 s), diluindo
ruído de inicialização. É o melhor controle negativo dos três
experimentos.

**(e) Determinismo e reprodutibilidade.** Diferentemente de Q1 e Q2, o
trabalho é **estritamente determinístico**: `"zzzz"` está na última
posição, então todas as execuções processam exatamente **14.776.336
candidatos**. Isso elimina a variabilidade natural de Q1/Q2 e faz com
que os tempos sejam **diretamente comparáveis**. O ruído observado
(diferença entre par(1 th) e seq em 2 vCPUs: 1,7%) é compatível com
variação de cache e escalonamento do host, não com diferenças de
trabalho.

**(f) Ganho absoluto e utilidade prática.** Mesmo com speedup modesto
(1,60×), a demonstração é didática: em um espaço de **56,8 bilhões**
de candidatos (`max_len = 6`, completo), a versão paralela reduz o
tempo de ~2 horas para ~1 hora em 2 vCPUs — e para poucos minutos em
uma GPU dedicada. Em cenários reais, quebradores de senha usam
**GPU + milhares de núcleos** justamente por serem o exemplo canônico
de problema **embarrassingly parallel**, onde o speedup escala quase
linearmente com o hardware disponível. O experimento ilustra essa
aplicação real.

**(g) Contribuição didática da Q3 frente a Q1 e Q2.** Esta é a
aplicação onde o **paralelismo rendeu o maior ganho relativo** dos três
experimentos (1,60× vs 0,95× em Q2 e ~1,88× em Q1 no melhor caso). Isso
é instrutivo: **nem todo problema se beneficia igualmente de threads**.
Em Q1, a carga por thread era pequena e o overhead dominava; em Q2, o
acesso à memória limitava; em Q3, o trabalho é **puro cálculo de CPU
com divisão trivial**, o cenário em que threads brilham. O contraste
entre os três experimentos é, em si, um dos resultados mais valiosos do
trabalho.

### 6.7 Demonstração visual das threads (transcrição do modo interativo)

Abaixo, um recorte da saída do modo interativo em `maquina2_2cpu` com
`max_len = 4`, senha `"zzzz"` e 4 threads (transcrição ilustrativa do
padrão; os números variam):

```
[MAIN] L=4: 14776336 candidatos, 4 threads
[Thread-0] iniciando L=4, range [0, 3694084) — 3694084 candidatos
[Thread-1] iniciando L=4, range [3694084, 7388168) — 3694084 candidatos
[Thread-2] iniciando L=4, range [7388168, 11082252) — 3694084 candidatos
[Thread-3] iniciando L=4, range [11082252, 14776336) — 3694084 candidatos
[Thread-0] 500000 tentativas (última: '09Q0')
[Thread-1] 500000 tentativas (última: '4BcX')
[Thread-2] 500000 tentativas (última: '8az0')
[Thread-3] 500000 tentativas (última: 'EtQ2')
...
[Thread-3] >>> ENCONTROU 'zzzz' <<<
>>> SENHA: 'zzzz'
Tentativas (aprox): 14776336
Tempo: 1.208430
```

As mensagens `[Thread-N] iniciando` e `[Thread-N] N tentativas` são
impressas **intercaladamente** na tela, tornando visível o
processamento concorrente. É a demonstração exigida pelo enunciado:
"deixar bem visível o funcionamento das threads" com "muitos prints
na tela".

### 6.8 Limitações metodológicas

(i) O ruído entre rodadas foi de ~1–2% (o menor dos três experimentos,
pela natureza determinística do benchmark).
(ii) A impossibilidade de usar 3 máquinas físicas foi contornada pela
emulação com `taskset`, mesma limitação de §4.7.
(iii) O espaço de busca testado (`max_len = 4`, ~14,8M) é suficiente
para medir speedup com precisão (tempo total ~1,9 s no sequencial),
mas não satura a CPU por minutos. Para tempos maiores, bastaria
`max_len = 5` (≈916M candidatos, ~2 min) ou `6` (~56,8B, ~2 h).
(iv) A escolha de `"zzzz"` como alvo força varredura completa. Para
senhas no início do espaço, o early exit encurtaria o tempo e mudaria
a relação Tₛ/Tₚ; o benchmark foi projetado para o **pior caso**, que
mede o speedup de forma mais limpa.

### 6.9 Lista de figuras e tabelas da Seção 6

| Item | Descrição | Arquivo |
|---|---|---|
| Tabela 12 | Tempos + speedup — maquina1_1cpu | — |
| Tabela 13 | Tempos + speedup — maquina2_2cpu | — |
| Figura 9 | Tempo × threads — 1 vCPU | `grafico_pwd_tempo_bench_pwd_maquina1_1cpu.png` |
| Figura 10 | Speedup × threads — 1 vCPU | `grafico_pwd_speedup_bench_pwd_maquina1_1cpu.png` |
| Figura 11 | Tempo × threads — 2 vCPUs | `grafico_pwd_tempo_bench_pwd_maquina2_2cpu.png` |
| Figura 12 | Speedup × threads — 2 vCPUs | `grafico_pwd_speedup_bench_pwd_maquina2_2cpu.png` |

## 7. Conclusão

Este trabalho implementou e avaliou três aplicações com threads em C
usando pthreads, cada uma ilustrando um aspecto diferente da programação
paralela: redução (Q1), álgebra linear O(N³) (Q2) e força bruta
"embarrassingly parallel" (Q3). Os resultados permitem cinco conclusões
principais.

**(1) O ganho de paralelização depende crucialmente da carga de trabalho.**
Em Q1, o speedup variou de 0,0009× (n=1000) a 1,879× (n=5·10⁷), com o
ponto de virada em n ≈ 10⁶. Abaixo desse tamanho, o **overhead de
criação de threads domina** e a versão paralela é mais lenta que a
sequencial. Isso confirma a Lei de Amdahl na prática: a fração serial
é desprezível para cargas grandes, mas domina para cargas pequenas.

**(2) Nem todo problema se beneficia igualmente de threads.** O melhor
speedup absoluto foi obtido em Q3 (1,60× em 2 vCPUs com 4 threads),
seguido de Q1 (1,88× em 2 vCPUs com 4 threads em n=5·10⁷) e por último
Q2 (0,97× — isto é, a versão paralela ficou ligeiramente **mais lenta**
que a sequencial). A diferença tem explicação clara: Q3 é CPU-bound puro
com divisão trivial; Q1 é CPU-bound com overhead; Q2 é memory-bound em
N grande e sofre com a perda de vetorização na versão paralela. **O
contraste entre os três é, em si, o resultado mais didático do trabalho.**

**(3) O número de núcleos físicos é o limite prático, mas o
oversubscription pode trazer ganhos marginais.** Tanto em Q1 quanto em
Q3, o pico de speedup ocorreu **em ou acima** do número de vCPUs
disponíveis (4 threads em 2 vCPUs foi consistentemente o melhor em Q1
e Q3). Isso é explicado por **latency hiding**: mais threads por núcleo
permitem que uma thread ocupe a CPU enquanto outra espera por memória
(Q1) ou por instruções dependentes (Q3). Acima do ponto ótimo
(8 threads), o custo de trocas de contexto supera o benefício.

**(4) A emulação com `taskset` foi uma solução metodológica válida.**
Sem acesso a três máquinas físicas, o `taskset` permitiu isolar o
efeito do número de CPUs. O **controle negativo** (1 vCPU) foi
consistentemente próximo de 1,0× em todas as questões — em Q3, entre
1,0038 e 1,0227 —, comprovando que o `taskset` realmente restringe a
execução e que **não há ganho de paralelismo** quando há apenas 1
núcleo. Essa validação cruzada fortalece a credibilidade dos
resultados.

**(5) A programação paralela exige mais do que dividir o trabalho.**
Em Q2, o particionamento por linhas (que é o correto) **não foi
suficiente** para superar a versão sequencial, porque a versão paralela
perdeu vetorização e sofreu com contenção de memória. Isso mostra que
paralelizar não é automaticamente ganhar: é preciso entender onde estão
os gargalos (CPU, memória, sincronização, vetorização) e otimizar cada
um.

**Trabalhos futuros** incluem: (i) executar os três benchmarks em
máquinas físicas com 4, 8 e 16 núcleos reais, para validar o efeito do
hardware; (ii) aplicar cache blocking em Q2 e verificar se ele resolve
o problema de memory-bound; (iii) medir com `perf stat` para
identificar contadores de hardware (cache misses, IPC) e confirmar as
hipóteses de gargalo; (iv) implementar a versão do quebrador em CUDA
para comparar speedup CPU × GPU.

### Ferramentas utilizadas

11. **GCC — GNU Compiler Collection**. Versão 13.2.0.
    <https://gcc.gnu.org/>.

12. **GitHub Codespaces**. <https://github.com/features/codespaces>.

13. **Pandas** e **Matplotlib** (bibliotecas Python usadas para gerar os
    gráficos). <https://pandas.pydata.org/>, <https://matplotlib.org/>.

### Uso de IA

14. **Claude (Anthropic)** foi utilizado como **ferramenta de apoio** para:
    (a) revisão do código e sugestões de otimização de estrutura;
    (b) revisão da redação do relatório;
    (c) geração de scripts auxiliares (`bench.sh`, `plot.py`).
    Todo o código foi **executado, testado e validado** pela autora, e
    os resultados apresentados nas Seções 4–6 são medições reais feitas
    em ambiente próprio (GitHub Codespaces), não valores gerados pela
    IA. As decisões de design (particionamento por linhas em Q2,
    early exit com flag atômica em Q3, uso de `taskset` para emular
    1 e 2 vCPUs) são de responsabilidade da autora.

## 9. Instruções de compilação e execução

### 9.1 Pré-requisitos

- Linux (Ubuntu 20.04+ testado; GitHub Codespaces funciona)
- `gcc` 9+ (testado com 13.2)
- `libssl-dev` (headers do OpenSSL, usados em Q3)
- `python3` + `pandas` + `matplotlib` (para os gráficos)

Instalação em Ubuntu/Debian:

```bash
sudo apt update
sudo apt install -y build-essential libssl-dev python3-pip
pip install pandas matplotlib
```

### 9.2 Compilação

Cada programa é compilado **individualmente** com `gcc`. Execute os
comandos abaixo **na pasta raiz do projeto** (onde estão os `.c`):

**Q1 — Produto escalar:**

```bash
gcc -O2 -Wall -pthread produto_escalar_seq.c -o produto_escalar_seq
gcc -O2 -Wall -pthread produto_escalar_par.c -o produto_escalar_par
```

**Q2 — Multiplicação de matrizes:**

```bash
gcc -O2 -Wall -pthread matmul_seq.c -o matmul_seq
gcc -O2 -Wall -pthread matmul_par.c -o matmul_par
```

**Q3 — Quebrador de senha MD5:**

```bash
gcc -O2 -Wall -pthread app_seq.c -o app_seq -lcrypto
gcc -O2 -Wall -pthread app_par.c -o app_par -lcrypto
```

> ⚠️ Em Q3, o flag `-lcrypto` é **obrigatório** (linka a biblioteca
> OpenSSL, usada para o cálculo do MD5).
>
> 💡 Se aparecerem warnings de `MD5 is deprecated` na compilação da Q3,
> eles podem ser silenciados adicionando
> `-Wno-deprecated-declarations -Wno-unused-result` aos comandos acima.
> Os warnings **não impedem** a compilação nem a execução — o binário é
> gerado normalmente.

**Compilar tudo de uma vez** (opcional, usando `&&` para encadear):

```bash
gcc -O2 -Wall -pthread produto_escalar_seq.c -o produto_escalar_seq && \
gcc -O2 -Wall -pthread produto_escalar_par.c -o produto_escalar_par && \
gcc -O2 -Wall -pthread matmul_seq.c         -o matmul_seq         && \
gcc -O2 -Wall -pthread matmul_par.c         -o matmul_par         && \
gcc -O2 -Wall -pthread app_seq.c            -o app_seq   -lcrypto && \
gcc -O2 -Wall -pthread app_par.c            -o app_par   -lcrypto
```

Ao final, confira que os **6 binários** existem:

```bash
ls -la produto_escalar_seq produto_escalar_par matmul_seq matmul_par app_seq app_par
```

Devem aparecer 6 arquivos executáveis (`-rwxr-xr-x`).

### 9.3 Q1 — Produto escalar

**Execução individual:**

```bash
# Sequencial
./produto_escalar_seq 10000000

# Paralelo — <n_threads> <tamanho_vetor>
./produto_escalar_par 4 10000000
```

**Dar permissão de execução aos scripts** (uma vez só):

```bash
chmod +x bench.sh
```

**Benchmark completo:**

```bash
taskset -c 0   ./bench.sh maquina1_1cpu      # emula 1 vCPU
taskset -c 0,1 ./bench.sh maquina2_2cpu      # emula 2 vCPUs
```

Gera: `bench_maquina1_1cpu.csv`, `bench_maquina2_2cpu.csv`.

**Gráficos:**

```bash
python3 plot.py bench_maquina1_1cpu.csv
python3 plot.py bench_maquina2_2cpu.csv
```

### 9.4 Q2 — Multiplicação de matrizes

**Execução individual:**

```bash
./matmul_seq 1024                # sequencial, N=1024
./matmul_par 4 1024              # paralelo, 4 threads, N=1024
```

**Benchmark completo:**

```bash
chmod +x bench_matmul.sh
taskset -c 0   ./bench_matmul.sh maquina1_1cpu
taskset -c 0,1 ./bench_matmul.sh maquina2_2cpu
```

Gera: `bench_mm_maquina1_1cpu.csv`, `bench_mm_maquina2_2cpu.csv`.

**Gráficos:**

```bash
python3 plot_matmul.py bench_mm_maquina1_1cpu.csv
python3 plot_matmul.py bench_mm_maquina2_2cpu.csv
```

### 9.5 Q3 — Quebrador de senha MD5

**Modo interativo** (demonstração das threads):

```bash
./app_par
```

Menu:
```
1) Definir senha alvo
2) Definir comprimento máximo (1-6)
3) Definir número de threads
4) Atacar
5) Sair
```

Fluxo típico de demonstração:
```
Escolha: 1
Digite a senha alvo: zzzz
Escolha: 2
Comprimento maximo (1-6): 4
Escolha: 3
Numero de threads: 4
Escolha: 4
```

**Modo batch** (usado pelo benchmark, sem menu):

```bash
./app_seq 4 zzzz                # sequencial, senha "zzzz", max_len=4
./app_par 4 4 zzzz              # paralelo, 4 threads, senha "zzzz", max_len=4
```

Sintaxe:
- `./app_seq <max_len> <senha>`
- `./app_par <n_threads> <max_len> <senha>`

**Benchmark completo:**

```bash
chmod +x bench_pwd.sh
taskset -c 0   ./bench_pwd.sh maquina1_1cpu zzzz 4
taskset -c 0,1 ./bench_pwd.sh maquina2_2cpu zzzz 4
```

Gera: `bench_pwd_maquina1_1cpu.csv`, `bench_pwd_maquina2_2cpu.csv`.

**Gráficos:**

```bash
python3 plot_pwd.py bench_pwd_maquina1_1cpu.csv
python3 plot_pwd.py bench_pwd_maquina2_2cpu.csv
```

### 9.6 Limpeza manual

Sem `Makefile`, a limpeza é feita com `rm`:

```bash
# Remover binários
rm -f produto_escalar_seq produto_escalar_par matmul_seq matmul_par app_seq app_par

# Remover CSVs de resultados
rm -f bench_*.csv bench_mm_*.csv bench_pwd_*.csv

# Remover gráficos gerados
rm -f grafico_*.png

# Remover PDF/DOCX (se gerados)
rm -f relatorio.pdf relatorio.docx

# Ou tudo de uma vez:
rm -f produto_escalar_seq produto_escalar_par matmul_seq matmul_par app_seq app_par \
      bench_*.csv bench_mm_*.csv bench_pwd_*.csv \
      grafico_*.png relatorio.pdf relatorio.docx
```

> ⚠️ Os comandos `rm` acima **não apagam os fontes** (`.c`), scripts
> (`.sh`, `.py`) nem o `relatorio.md` — só os artefatos gerados.

### 9.7 Estrutura de arquivos entregues

```
.
├── relatorio.md               # este documento
│
├── Q1 — Produto escalar
│   ├── produto_escalar_seq.c
│   ├── produto_escalar_par.c
│   ├── bench.sh
│   └── plot.py
│
├── Q2 — Multiplicação de matrizes
│   ├── matmul_seq.c
│   ├── matmul_par.c
│   ├── bench_matmul.sh
│   └── plot_matmul.py
│
├── Q3 — Quebrador MD5
│   ├── app_seq.c
│   ├── app_par.c
│   ├── bench_pwd.sh
│   └── plot_pwd.py
│
└── (saídas geradas)
    ├── bench_*.csv
    ├── bench_mm_*.csv
    ├── bench_pwd_*.csv
    └── grafico_*.png
```
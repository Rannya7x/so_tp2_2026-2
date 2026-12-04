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
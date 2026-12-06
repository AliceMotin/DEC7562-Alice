# Análise Didática e Fundamentada dos Algoritmos da Pasta `Exemplos_Zephyr`

> **Escopo e Fontes Utilizadas:** Este documento baseia-se exclusivamente nos arquivos contidos na pasta `Exemplos_Zephyr` (códigos-fonte, `CMakeLists.txt`, `prj.conf`, `app.overlay`, `README.rst`, `tests.yaml` e artefatos de configuração gerados nos diretórios `build/` presentes) e na documentação oficial do Zephyr RTOS (`docs.zephyrproject.org`).

---

## 1. Visão Geral do Ambiente e dos Projetos Analisados

A pasta `Exemplos_Zephyr` reúne **9 projetos independentes** escritos em C para o Zephyr RTOS:

| Projeto | Algoritmo / Padrão Principal | API / Subsistema Zephyr | Diretório `build/` presente? |
| :--- | :--- | :--- | :---: |
| `kthreads` | Execução concorrente de duas *threads* sem bloqueio (alternância por *time slicing*) | Kernel Nativo (`k_thread`) | Sim |
| `pthread` | Execução concorrente de duas *threads* POSIX sem bloqueio | Camada POSIX (`pthread`) sobre `k_thread` | Sim |
| `semaforo` | Sincronização por alternância estrita (*ping-pong*) com dois semáforos binários | Camada POSIX (`sem_t`, `pthread`, `sleep`) | Sim |
| `ksem` | Sincronização por alternância estrita (*ping-pong*) com dois semáforos binários | Kernel Nativo (`k_sem`, `k_thread`, `k_msleep`) | Não |
| `jantar_fil` | Jantar dos Filósofos com prevenção de *deadlock* por quebra de simetria (hierarquia de recursos) | Kernel Nativo (`k_sem`, `k_thread`, `k_msleep`) | Não |
| `comunicacao` | Produtor–Consumidor com buffer circular FIFO | Kernel Nativo (`k_msgq`, `k_thread`, `k_msleep`) | Sim |
| `alertas` | *Pipeline* Produtor → Filtro/Despachante → Atuador de Alerta orientado a eventos | Kernel Nativo (`k_msgq`, `k_sem`, `k_thread`) | Sim |
| `digital_io` | Leitura contínua (*polling*) e espelhamento de pino digital (GPIO) | Driver GPIO (`device`, `gpio_pin_*`) | Sim |
| `analog` | Aquisição periódica de sinal analógico (LDR) via Devicetree | Driver ADC (`adc_dt_spec`, `adc_sequence`) | Sim |

### Contexto de Compilação e Escalonamento Observado na Pasta
Nos 7 projetos que possuem `build/build_info.yml` e `build/zephyr/.config`, observa-se a seguinte configuração comum:
* **Placa alvo (`board`):** `esp32_devkitc` (`qualifiers: 'esp32/procpu'`), arquitetura Xtensa ESP32.
* **Versão do Zephyr:** `4.4.99` (conforme `build/build_info.yml`).
* **Configuração do escalonador (`.config`):**
  * `CONFIG_PREEMPT_ENABLED=y` e `CONFIG_COOP_ENABLED=y` (suporte simultâneo a *threads* preemptivas e cooperativas).
  * `CONFIG_NUM_PREEMPT_PRIORITIES=15` e `CONFIG_MAIN_THREAD_PRIORITY=0`.
  * `CONFIG_TIMESLICING=y`, `CONFIG_TIMESLICE_SIZE=20` (fatia de tempo de 20 ms) e `CONFIG_TIMESLICE_PRIORITY=0`.
  * `CONFIG_TICKLESS_KERNEL=y`.

---

## 2. Análise Detalhada dos Algoritmos

---

### 2.1. `kthreads` — Concorrência de *Threads* Nativas com *Time Slicing*

* **Arquivos:** [main.c](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/kthreads/src/main.c), [prj.conf](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/kthreads/prj.conf), [CMakeLists.txt](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/kthreads/CMakeLists.txt)

#### O que faz e qual problema resolve
Demonstra a execução concorrente de duas tarefas independentes (`tarefa_1` e `tarefa_2`) de mesma prioridade no kernel nativo do Zephyr, resolvendo o problema básico de **multitarefa sem cooperação explícita** (nenhuma das duas tarefas chama `k_msleep()` ou `k_yield()`).

#### Organização lógica no código
1. **Estruturas de dados:**
   * Duas pilhas estáticas alocadas em tempo de compilação com `K_THREAD_STACK_DEFINE(stack_1, STACK_SIZE)` e `K_THREAD_STACK_DEFINE(stack_2, STACK_SIZE)` (`STACK_SIZE = 1024` bytes, linhas 5 e 10–11).
   * Um vetor de blocos de controle de *thread* (TCB) `struct k_thread tids[2]` declarado em `main()` (linha 15).
2. **Etapas principais:**
   * `main()` cria `tids[0]` (`tarefa_1`) e `tids[1]` (`tarefa_2`) via `k_thread_create(...)` com prioridade `8` (preemptiva, pois `prio >= 0`), opções `0` e atraso inicial `K_NO_WAIT` (linhas 17–37).
   * `main()` chama `k_thread_join(&tids[0], K_FOREVER)` (linha 39), bloqueando-se indefinidamente à espera do término de `tids[0]`.
   * Como `tarefa_1` e `tarefa_2` executam laços infinitos `while (1)` imprimindo mensagens na console (`printf`), nenhuma retorna e `main()` permanece bloqueada.
3. **Mecanismo de alternância e complexidade:**
   * Sem *time slicing*, a primeira *thread* pronta monopolizaria a CPU para sempre (*starvation* da segunda), pois não há bloqueio nem cessão voluntária.
   * No `.config` do projeto (`kthreads/build/zephyr/.config`), `CONFIG_TIMESLICING=y`, `CONFIG_TIMESLICE_SIZE=20` e `CONFIG_TIMESLICE_PRIORITY=0` estão ativos: a cada 20 ms de execução contínua, o escalonador força a troca de contexto (*round-robin*) entre *threads* prontas de mesma prioridade preemptiva (`8 >= 0`).
   * **Custo/Complexidade:** O espaço de pilha é estático e fixo ($O(1)$ por *thread*, 1024 bytes cada, mais alinhamentos de pilha exigidos pela arquitetura). O uso de CPU é de 100% em *busy-loop* enquanto as tarefas imprimem continuamente.

#### Papel em sistemas embarcados / tempo real no Zephyr
É o bloco fundamental para estruturar aplicações embarcadas concorrentes. Entretanto, em um sistema real de tempo real ou baixo consumo, laços `while (1)` sem bloqueio (`k_msleep` ou espera em objetos do kernel) impedem que a *thread* ociosa (*idle thread*) entre em modos de economia de energia e desperdiçam ciclos de CPU.

#### Relação com a documentação oficial do Zephyr
* **Threads (`kernel/services/threads/index.html`):** define `struct k_thread`, `K_THREAD_STACK_DEFINE`, `k_thread_create()` (com assinatura, prioridades negativas cooperativas vs. não negativas preemptivas, `options` e `delay` = `K_NO_WAIT`) e `k_thread_join()`.
* **Scheduling (`kernel/services/threads/scheduling.html`):** explica o escalonador preemptivo baseado em prioridades e o algoritmo de **Time Slicing** controlado por `CONFIG_TIMESLICING`, `CONFIG_TIMESLICE_SIZE` e `CONFIG_TIMESLICE_PRIORITY`.
* **Observação sobre `prj.conf`:** `kthreads/prj.conf` habilita `CONFIG_POSIX_API=y`, `CONFIG_THREAD_STACK_INFO=y`, `CONFIG_DYNAMIC_THREAD=y`, `CONFIG_DYNAMIC_THREAD_POOL_SIZE=5` e `CONFIG_POSIX_THREAD_THREADS_MAX=5`, embora `src/main.c` não utilize nenhuma API POSIX nem *threads* dinâmicas.

---

### 2.2. `pthread` — Concorrência via API POSIX sobre o Kernel Zephyr

* **Arquivos:** [main.c](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/pthread/src/main.c), [prj.conf](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/pthread/prj.conf), [CMakeLists.txt](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/pthread/CMakeLists.txt)

#### O que faz e qual problema resolve
Implementa o mesmo algoritmo de execução concorrente de duas tarefas em laço infinito visto em `kthreads`, mas resolvendo o problema de **portabilidade de código POSIX** (`pthread_create`, `pthread_join`) sobre o RTOS Zephyr.

#### Organização lógica no código
1. **Estruturas de dados:**
   * Vetor `pthread_t tids[2]` em `main()` (linha 10). As pilhas não são declaradas manualmente no código C; a camada POSIX do Zephyr gerencia os recursos internamente.
2. **Etapas principais:**
   * `main()` cria `tids[0]` (`thread_1`) e `tids[1]` (`thread_2`) com atributos padrão (`NULL`) usando `pthread_create(&tids[i], NULL, ..., NULL)` (linhas 12–13).
   * `main()` chama `pthread_join(tids[0], NULL)` (linha 15), bloqueando até o término de `thread_1` (que nunca ocorre devido ao `while (1)`).
   * `thread_1` e `thread_2` executam `while (1) { printf(...); }` (linhas 20–32) e alternam entre si por meio do *time slicing* do escalonador do Zephyr (`CONFIG_TIMESLICING=y`, `CONFIG_TIMESLICE_SIZE=20` em `pthread/build/zephyr/.config`).

#### Papel em sistemas embarcados / tempo real no Zephyr
Permite reaproveitar código ou bibliotecas legadas baseadas em POSIX sem reescrever chamadas para `k_thread`. No entanto, introduz sobrecarga de memória (*heap* adicional e limites configuráveis) em comparação com a API nativa `k_thread`.

#### Relação com a documentação oficial do Zephyr
* **POSIX Support (`services/portability/posix/index.html`):** a camada POSIX do Zephyr mapeia `pthread` diretamente sobre `struct k_thread` do kernel nativo.
* **Kconfig observados:**
  * `pthread/prj.conf` define `CONFIG_POSIX_API=y` e `CONFIG_POSIX_THREAD_THREADS_MAX=5`.
  * Na documentação oficial do Zephyr, `CONFIG_POSIX_API` é tratado como opção legada/congelada em favor de opções granulares (como `CONFIG_POSIX_THREADS`), sendo que no `.config` gerado em `pthread/build/zephyr/.config` observa-se `CONFIG_POSIX_API=y` ativando `CONFIG_POSIX_THREADS=y`, `CONFIG_POSIX_THREAD_THREADS_MAX=5` e `CONFIG_HEAP_MEM_POOL_ADD_SIZE_POSIX_THREADS=256` (com `# CONFIG_DYNAMIC_THREAD is not set`).

---

### 2.3. `semaforo` — Sincronização em Alternância Estrita (*Ping-Pong*) via POSIX

* **Arquivos:** [main.c](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/semaforo/src/main.c), [prj.conf](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/semaforo/prj.conf), [CMakeLists.txt](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/semaforo/CMakeLists.txt)

#### O que faz e qual problema resolve
Implementa um algoritmo de **sincronização sequencial por alternância estrita** (*handshaking* / *ping-pong*) entre duas *threads* (`thread_1` e `thread_2`). Resolve a condição de corrida e o desalinhamento de ordem de execução entre duas tarefas que precisam executar estritamente uma após a outra (`thread_2` → `thread_1` → `thread_2` → ...).

#### Organização lógica no código
1. **Estruturas de dados:**
   * Dois semáforos POSIX globais: `sem_t s_th_1, s_th_2` (linha 9).
   * `s_th_1` é inicializado com valor `0` (indisponível) e `s_th_2` com valor `1` (disponível), ambos compartilhados entre *threads* (`pshared = 0`, linhas 15–16).
2. **Etapas principais:**
   * `main()` inicializa os semáforos, cria `tids[0]` (`thread_1`) e `tids[1]` (`thread_2`), e aguarda `pthread_join(tids[0], NULL)` (linhas 11–24).
   * **Passo 1 (`thread_2`):** executa `sem_wait(&s_th_2)` (sucesso imediato porque `s_th_2 == 1`, decrementando-o para `0`), imprime `"Thread 2 executando ...\n"`, dorme `sleep(2)` (2 segundos) e executa `sem_post(&s_th_1)` (libera `thread_1`, linhas 36–44).
   * **Passo 2 (`thread_1`):** estava bloqueada em `sem_wait(&s_th_1)` (pois iniciou em `0`); ao acordar, imprime `"Thread 1 executando ...\n"`, dorme `sleep(3)` (3 segundos) e executa `sem_post(&s_th_2)` (libera `thread_2`, linhas 26–34).
3. **Complexidade / Temporalidade:**
   * Cada operação `sem_wait`/`sem_post` tem custo constante $O(1)$ para dois participantes. O ciclo completo determinístico tem período aproximado de `2 s + 3 s = 5 s`, sem espera ocupada (*busy-waiting*).
   * **Detalhe de código:** `main.c` chama `sleep(...)` sem incluir `<unistd.h>` explicitamente (depende de inclusão implícita ou aviso do compilador).

#### Papel em sistemas embarcados / tempo real no Zephyr
Modula dependências ordenadas entre produtor/consumidor ou etapas de processamento em série (ex.: adquirir dado → processar → enviar), mantendo a CPU livre (bloqueada) durante as esperas.

#### Relação com a documentação oficial do Zephyr
* **POSIX Support (`services/portability/posix/index.html`):** Zephyr implementa o grupo de opções `_POSIX_SEMAPHORES` (`sem_init`, `sem_wait`, `sem_post`), mapeado no `.config` gerado (`semaforo/build/zephyr/.config`) via `CONFIG_POSIX_SEMAPHORES=y` e `CONFIG_POSIX_THREADS=y`.
* **`prj.conf`:** habilita `CONFIG_POSIX_API=y`, `CONFIG_THREAD_STACK_INFO=y`, `CONFIG_DYNAMIC_THREAD=y`, `CONFIG_DYNAMIC_THREAD_POOL_SIZE=5` e `CONFIG_POSIX_THREAD_THREADS_MAX=5`.

---

### 2.4. `ksem` — Sincronização em Alternância Estrita (*Ping-Pong*) Nativa

* **Arquivos:** [main.c](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/ksem/src/main.c), [prj.conf](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/ksem/prj.conf), [CMakeLists.txt](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/ksem/CMakeLists.txt)

#### O que faz e qual problema resolve
É a **versão nativa em Zephyr** do mesmo algoritmo de sincronização por alternância estrita implementado em `semaforo`, resolvendo o sequenciamento determinístico entre duas tarefas sem depender da camada POSIX.

#### Organização lógica no código
1. **Estruturas de dados:**
   * Pilhas estáticas `stack_1` e `stack_2` (`STACK_SIZE = 1024`, linhas 5 e 10–11) e `struct k_thread tids[2]` (linha 17).
   * Dois semáforos nativos globais: `struct k_sem k_th_s1, k_th_s2` (linha 13).
2. **Etapas principais:**
   * `main()` inicializa `k_sem_init(&k_th_s1, 0, 1)` (contagem inicial `0`, limite máximo `1`) e `k_sem_init(&k_th_s2, 1, 1)` (contagem inicial `1`, limite máximo `1`) (linhas 20–21).
   * Cria `tarefa_1` e `tarefa_2` com prioridade `8` e `K_NO_WAIT` (linhas 23–43), e bloqueia em `k_thread_join(&tids[0], K_FOREVER)` (linha 45).
   * `tarefa_2` adquire `k_th_s2` (`k_sem_take(&k_th_s2, K_FOREVER)`), imprime, suspende por `k_msleep(3000)` (3000 ms) e sinaliza `k_sem_give(&k_th_s1)` (linhas 60–68).
   * `tarefa_1` adquire `k_th_s1`, imprime, suspende por `k_msleep(2000)` (2000 ms) e sinaliza `k_sem_give(&k_th_s2)` (linhas 50–58).
   * *(Nota: os tempos de espera estão invertidos em relação ao projeto `semaforo`: aqui `tarefa_1` dorme 2000 ms e `tarefa_2` dorme 3000 ms, mantendo o ciclo total de ~5000 ms).*

#### Papel em sistemas embarcados / tempo real no Zephyr
Substitui a implementação POSIX com menor consumo de RAM e sem necessidade de *heap* dinâmico para *threads* ou semáforos, sendo o padrão recomendado pela arquitetura do Zephyr para sinalização binária entre *threads* (ou de ISR para *thread*, visto que `k_sem_give()` é seguro em contexto de interrupção).

#### Relação com a documentação oficial do Zephyr
* **Semaphores (`kernel/services/synchronization/semaphores.html`):** descreve `struct k_sem`, `k_sem_init(sem, initial_count, limit)`, `k_sem_take(sem, timeout)` (com `K_FOREVER`) e `k_sem_give(sem)`.
* **Threads (`kernel/services/threads/index.html`):** descreve `k_thread_create()`, `k_thread_join()` e `k_msleep()`.
* **Observação sobre `prj.conf`:** assim como em `kthreads`, `ksem/prj.conf` traz diretivas POSIX que não são usadas em `src/main.c`.

---

### 2.5. `jantar_fil` — Jantar dos Filósofos com Quebra de Simetria (Prevenção de *Deadlock*)

* **Arquivos:** [main.c](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/jantar_fil/src/main.c), [prj.conf](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/jantar_fil/prj.conf), [CMakeLists.txt](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/jantar_fil/CMakeLists.txt)

#### O que faz e qual problema resolve
Implementa o clássico **Problema do Jantar dos Filósofos** para $N = 5$ tarefas concorrentes que disputam $N = 5$ recursos compartilhados exclusivos (os "garfos" dispostos em anel). Resolve o problema de **exclusão mútua sem *deadlock* (impasse)** quando múltiplas tarefas precisam adquirir simultaneamente dois recursos adjacentes.

#### Organização lógica no código
1. **Estruturas de dados:**
   * Constantes `#define N 5`, `#define SLEEP_EATING 3000` e `#define SLEEP_SLEEP 2000` (linhas 6–8).
   * Cinco pilhas estáticas `stack_1`..`stack_5` (`STACK_SIZE = 1024`, linhas 16–20) e `struct k_thread tids[N]` (linha 26).
   * Vetor de $N = 5$ semáforos binários `struct k_sem k_th[N]` (linha 22), inicializados com `k_sem_init(&k_th[i], 1, 1)` (linhas 30–31), onde cada semáforo representa um garfo disponível.
   * Vetor `int indexes[N] = {0, 1, 2, 3, 4}` (linha 27), cujo endereço `&indexes[i]` é passado como `p1` (`arg1`) de cada *thread*.
2. **Etapas principais e algoritmo de prevenção de *deadlock*:**
   * Cada filósofo calcula seu índice `idx = *(int *)arg1` e o vizinho circular `next = (idx + 1) % N`.
   * **Filósofos `0` a `3` (`tarefa_1`..`tarefa_4`, linhas 93–163):** adquirem primeiro o garfo à esquerda (`k_th[idx]`) e depois o garfo à direita (`k_th[next]`):
     ```c
     k_sem_take(&k_th[idx], K_FOREVER);
     k_sem_take(&k_th[next], K_FOREVER);
     ```
   * **Filósofo `4` (`tarefa_5`, linhas 165–181):** **inverte a ordem de aquisição**, pegando primeiro `k_th[next]` (garfo `0`) e só depois `k_th[idx]` (garfo `4`):
     ```c
     k_sem_take(&k_th[next], K_FOREVER);
     k_sem_take(&k_th[idx], K_FOREVER);
     ```
   * **Por que evita *deadlock*:** Se todos os 5 filósofos pegassem na mesma ordem (`idx` depois `next`), ocorreria espera circular caso todos pegassem o primeiro garfo simultaneamente. Ao inverter a ordem no filósofo `4`, estabelece-se uma **ordenação total estrita de recursos** ($0 < 1 < 2 < 3 < 4$): todos os filósofos sempre tentam adquirir primeiro o garfo de menor índice e depois o de maior índice (para $i \in \{0,1,2,3\}$, $idx < next$; para $i = 4$, $next = 0 < idx = 4$). Isso quebra a condição de espera circular e garante ausência de *deadlock*.
   * Após adquirir ambos, a tarefa imprime `"Filosofo %i esta comendo...\n"`, aguarda `SLEEP_EATING` (3000 ms), libera ambos os semáforos com `k_sem_give`, imprime `"Filosofo %i esta dormindo...\n"` e dorme `SLEEP_SLEEP` (2000 ms).
3. **Observação de qualidade de código:**
   * As funções `tarefa_1` a `tarefa_4` são idênticas (código duplicado); todas poderiam compartilhar uma única função parametrizada por `idx`.

#### Papel em sistemas embarcados / tempo real no Zephyr
Modela o acesso concorrente a múltiplos periféricos ou barramentos compartilhados (por exemplo, múltiplos sensores que exigem dois recursos simultâneos como barramento SPI + pino *chip-select* ou *buffers* em par). Mostra como impor hierarquia de aquisição previne travamentos permanentes no firmware.

#### Relação com a documentação oficial do Zephyr
* **Semaphores (`kernel/services/synchronization/semaphores.html`):** uso de `k_sem` como trava binária (`initial_count = 1`, `limit = 1`), com `k_sem_take(..., K_FOREVER)` e `k_sem_give()`. *(Nota: na documentação do Zephyr, para exclusão mútua com herança de prioridade contra inversão de prioridade, costuma-se preferir `k_mutex`, embora `k_sem` binário funcione quando todas as tarefas têm a mesma prioridade `8`, como neste exemplo).*
* **Threads (`kernel/services/threads/index.html`):** passagem de argumento `p1` (`&indexes[i]`) em `k_thread_create()`.

---

### 2.6. `comunicacao` — Produtor–Consumidor com Fila de Mensagens (`k_msgq`)

* **Arquivos:** [main.c](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/comunicacao/src/main.c), [prj.conf](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/comunicacao/prj.conf), [CMakeLists.txt](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/comunicacao/CMakeLists.txt)

#### O que faz e qual problema resolve
Implementa o padrão **Produtor–Consumidor assíncrono** usando uma fila de mensagens em *ring buffer* (FIFO). Resolve o problema de **transferência segura de dados de tamanho fixo entre *threads*** sem necessidade de proteger manualmente um *buffer* compartilhado com semáforos ou *mutexes*.

#### Organização lógica no código
1. **Estruturas de dados:**
   * Constantes `#define OFFSET 4`, `#define QUEUE_SIZE 5`, `#define MSG_ARRAY_SIZE 10` (linhas 7–9).
   * Fila de mensagens estática: `K_MSGQ_DEFINE(f_mensagem, QUEUE_SIZE, sizeof(int), OFFSET);` (linha 17).
   * Pilhas `stack_1`, `stack_2` (`STACK_SIZE = 1024`) e `struct k_thread tids[2]`.
2. **Etapas principais:**
   * `main()` cria `tarefa_1` (produtora) e `tarefa_2` (consumidora) com prioridade `8` e `K_NO_WAIT`, e bloqueia em `k_thread_join(&tids[0], K_FOREVER)` (linhas 19–48).
   * **Produtor (`tarefa_1`, linhas 50–61):** mantém o vetor cíclico `mensagens[10] = {1,2,3,4,5,6,7,8,9,0}` e índice `idx = (idx + 1) % MSG_ARRAY_SIZE`. A cada `1000 ms`, envia `&mensagens[idx]` para `f_mensagem` via `k_msgq_put(&f_mensagem, &mensagens[idx], K_FOREVER)`.
   * **Consumidor (`tarefa_2`, linhas 63–73):** bloqueia em `k_msgq_get(&f_mensagem, &msg_recebida, K_FOREVER)`, imprime o valor recebido e dorme `k_msleep(1000)`.
   * **Complexidade:** `k_msgq_put` e `k_msgq_get` operam em tempo $O(1)$ sobre o *ring buffer* interno (cópia por valor de `q_msg_size` bytes).

3. **ALERTA CRÍTICO NO CÓDIGO — Inversão de parâmetros em `K_MSGQ_DEFINE`:**
   * Conforme a documentação oficial do Zephyr, a macro tem a assinatura:
     ```c
     K_MSGQ_DEFINE(q_name, q_msg_size, q_max_msgs, q_align)
     ```
     onde o **2.º parâmetro** é o **tamanho de cada mensagem em bytes (`q_msg_size`)** e o **3.º parâmetro** é o **número máximo de mensagens (`q_max_msgs`)**.
   * Na linha 17 de `comunicacao/src/main.c`, foi escrito:
     `K_MSGQ_DEFINE(f_mensagem, QUEUE_SIZE, sizeof(int), OFFSET);`
     o que passa `q_msg_size = 5` bytes (`QUEUE_SIZE`) e `q_max_msgs = 4` mensagens (`sizeof(int)` em ESP32 32-bit)!
   * **Consequências documentadas:**
     1. A fila armazena no máximo **4 mensagens de 5 bytes**, em vez de **5 mensagens de 4 bytes**.
     2. `k_msgq_put` lê 5 bytes a partir de um `int` de 4 bytes e `k_msgq_get` grava 5 bytes em `int msg_recebida` (4 bytes na pilha), provocando **leitura/escrita fora dos limites (1 byte de corrupção de pilha / comportamento indefinido)**.
     3. A documentação oficial exige que `q_msg_size` seja múltiplo de `q_align` para alinhamento no *ring buffer*; `5` não é múltiplo de `OFFSET = 4`.
   * A forma correta seria: `K_MSGQ_DEFINE(f_mensagem, sizeof(int), QUEUE_SIZE, OFFSET);`.

#### Papel em sistemas embarcados / tempo real no Zephyr
`k_msgq` é o principal mecanismo do Zephyr para passar amostras de sensores, comandos ou eventos tipados entre *threads* (ou de uma ISR para uma *thread* usando `K_NO_WAIT`). Desacopla o ritmo de produção do ritmo de consumo usando enfileiramento limitado e determinístico.

#### Relação com a documentação oficial do Zephyr
* **Message Queues (`kernel/services/data_passing/message_queues.html`):** especifica `K_MSGQ_DEFINE(q_name, q_msg_size, q_max_msgs, q_align)`, a regra de alinhamento (`q_msg_size` múltiplo de `q_align`, com `q_align` potência de 2), e as funções `k_msgq_put()` e `k_msgq_get()`.

---

### 2.7. `alertas` — *Pipeline* Produtor → Filtro/Despachante → Atuador de Alerta

* **Arquivos:** [main.c](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/alertas/src/main.c), [prj.conf](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/alertas/prj.conf), [CMakeLists.txt](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/alertas/CMakeLists.txt)

#### O que faz e qual problema resolve
Integra os dois padrões anteriores (**fila de mensagens + semáforo binário**) em um *pipeline* de **3 estágios** para monitoramento e disparo assíncrono de alertas:
1. Geração/coleta de estado (`tarefa_1`).
2. Classificação/filtragem de evento (`tarefa_2`).
3. Acionamento isolado de alerta (`tarefa_3`).

Resolve o problema de **separação de responsabilidades (acoplamento fraco)** entre quem detecta um dado bruto, quem decide se há anomalia e quem executa a ação de alerta.

#### Organização lógica no código
1. **Estruturas de dados:**
   * Fila `K_MSGQ_DEFINE(msg_queue, QUEUE_SIZE, sizeof(int), 2);` (linha 20; com `QUEUE_SIZE = 5` e macros não utilizadas `OFFSET = 4` e `MSG_ARRAY_SIZE = 10` nas linhas 8–10).
   * Semáforo binário `struct k_sem s;` inicializado com `k_sem_init(&s, 0, 1);` (linhas 22 e 28).
   * Três pilhas (`stack_1`, `stack_2`, `stack_3` de 1024 bytes) e `struct k_thread tids[3]`.
2. **Etapas principais:**
   * `main()` inicializa `s` (`0, 1`), cria as 3 *threads* com prioridade `8` e `K_NO_WAIT`, e aguarda `k_thread_join(&tids[0], K_FOREVER)` (linhas 24–66).
   * **Estágio 1 — Produtor (`tarefa_1`, linhas 68–76):** a cada `2000 ms`, seleciona pseudo-aleatoriamente `0` ou `1` do vetor `const int msg[] = {0, 1}` via `rand() % 2` e envia para `msg_queue` via `k_msgq_put`.
   * **Estágio 2 — Filtro/Despachante (`tarefa_2`, linhas 78–95):** retira o inteiro de `msg_queue` (`k_msgq_get(..., K_FOREVER)`). No `switch (msg_recebida)`:
     * Se `1`: aciona o semáforo `k_sem_give(&s)` (desbloqueia `tarefa_3`).
     * Caso contrário (`0`): imprime `"Tudo ok\n"`.
     * Ao final da iteração, dorme `k_msleep(2000)`.
   * **Estágio 3 — Atuador de Alerta (`tarefa_3`, linhas 97–105):** bloqueia em `k_sem_take(&s, K_FOREVER)`; ao ser liberada, imprime `"<-- O alerta foi acionado -->\n"` e dorme `k_msleep(2000)`.
3. **Observações e bugs identificados no código:**
   * **Mesmo erro de parâmetros em `K_MSGQ_DEFINE`:** na linha 20, `K_MSGQ_DEFINE(msg_queue, QUEUE_SIZE, sizeof(int), 2)` passa `q_msg_size = 5`, `q_max_msgs = 4` e `q_align = 2` (deveria ser `sizeof(int), QUEUE_SIZE, 4`), acarretando o mesmo risco de leitura/escrita fora dos limites de `int` e violação de alinhamento (`5` não é múltiplo de `2`).
   * **Semente do PRNG:** `rand()` de `<stdlib.h>` é chamado sem `srand()`, produzindo a mesma sequência pseudo-aleatória a cada reinicialização.
   * **Temporização redundante:** `tarefa_2` e `tarefa_3` já bloqueiam em `k_msgq_get` e `k_sem_take` com `K_FOREVER`; o `k_msleep(2000)` adicional no consumidor limita artificialmente sua vazão máxima (se `tarefa_1` produzisse mais rápido que 2000 ms, a fila encheria).

#### Papel em sistemas embarcados / tempo real no Zephyr
É a arquitetura clássica de **processamento de eventos em camadas**: uma tarefa de aquisição envia leituras para uma fila; uma tarefa de decisão analisa limiares/regras; uma tarefa dedicada de atuação (LED, sirene, envio de pacote de rede, log crítico) só consome CPU quando o semáforo de alerta é sinalizado.

#### Relação com a documentação oficial do Zephyr
* **Message Queues (`kernel/services/data_passing/message_queues.html`):** `K_MSGQ_DEFINE`, `k_msgq_put`, `k_msgq_get`.
* **Semaphores (`kernel/services/synchronization/semaphores.html`):** `k_sem_init`, `k_sem_take`, `k_sem_give` (sinalização produtor-consumidor / evento binário).
* **Threads (`kernel/services/threads/index.html`):** `k_thread_create`, `k_thread_join`, `k_msleep`.

---

### 2.8. `digital_io` — Leitura por *Polling* e Espelhamento de GPIO

* **Arquivos:** [main.c](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/digital_io/src/main.c), [prj.conf](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/digital_io/prj.conf), [CMakeLists.txt](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/digital_io/CMakeLists.txt)

#### O que faz e qual problema resolve
Configura dois pinos digitais do controlador `gpio0` (pino `18` como saída e pino `19` como entrada) e executa um laço contínuo que **espelha o nível lógico da entrada na saída**. Resolve a interface básica com periféricos digitais (como ler um sensor digital/botão e acionar um LED/atuador on-off).

#### Organização lógica no código
1. **Estruturas de dados:**
   * Ponteiro de dispositivo `const struct device *driver = DEVICE_DT_GET(DT_NODELABEL(gpio0));` (linha 10).
   * Constantes `#define SAIDA 18` e `#define ENTRADA 19` (linhas 5–6).
2. **Etapas principais:**
   * Verifica se o driver `gpio0` foi inicializado com `device_is_ready(driver)`; em caso negativo, imprime erro e retorna `-1` (linhas 12–15).
   * Configura o pino `18` como saída inicialmente inativa (`GPIO_OUTPUT_INACTIVE`) e o pino `19` como entrada (`GPIO_INPUT`) via `gpio_pin_configure(...)` (linhas 17–18).
   * Em `while (1)` (linhas 20–29), lê continuamente `int entrada = gpio_pin_get(driver, ENTRADA);` e escreve `1` ou `0` no pino `SAIDA` com `gpio_pin_set(driver, SAIDA, ...)`.
3. **Pontos críticos observados:**
   * **Polling sem bloqueio (*busy-wait*):** o laço `while (1)` não chama `k_msleep()` nem `k_yield()`, consumindo 100% da CPU na *thread* `main` (que tem prioridade `0`, conforme `CONFIG_MAIN_THREAD_PRIORITY=0` em `digital_io/build/zephyr/.config`). Em um sistema multi-thread com prioridades menores (ex.: `8`), `main` causaria *starvation* total das demais *threads*!
   * **Endereçamento fixo de pinos:** usa números inteiros `18` e `19` diretamente via `gpio_pin_*` em vez de um nó no Devicetree com `gpio_dt_spec`, reduzindo portabilidade entre placas.
   * **Cabeçalho ausente:** usa `printf` na linha 13 sem `#include <stdio.h>`.

#### Papel em sistemas embarcados / tempo real no Zephyr
Fornece a camada de entrada/saída digital discreta. Em aplicações reais de RTOS, recomenda-se substituir o *polling* contínuo por **interrupções GPIO** (`gpio_pin_interrupt_configure` + *callback* sinalizando um `k_sem` ou `k_msgq`) ou, quando a resposta periódica for suficiente, adicionar `k_msleep(...)` para liberar a CPU.

#### Relação com a documentação oficial do Zephyr
* **Device Driver Model (`kernel/drivers/index.html`) e Devicetree:** uso de `DEVICE_DT_GET(DT_NODELABEL(gpio0))` e `device_is_ready()` para obter em tempo de compilação a referência ao nó `gpio0` (definido em `digital_io/build/zephyr/zephyr.dts`, `compatible = "espressif,esp32-gpio"`, `ngpios = <0x20>`).
* **GPIO Driver API (`hardware/peripherals/gpio/index.html`, `<zephyr/drivers/gpio.h>`):** funções `gpio_pin_configure()`, `gpio_pin_get()`, `gpio_pin_set()` e flags `GPIO_OUTPUT_INACTIVE`, `GPIO_INPUT`.
* **Kconfig:** `CONFIG_GPIO=y` em `digital_io/prj.conf`.

---

### 2.9. `analog` — Aquisição Periódica de Sensor Analógico via ADC e Devicetree

* **Arquivos:** [main.c](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/analog/src/main.c), [app.overlay](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/analog/app.overlay), [prj.conf](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/analog/prj.conf), [CMakeLists.txt](file:///c:/Users/alice/OneDrive/Documentos/SOE/DEC7562-Alice/Exemplos_Zephyr/analog/CMakeLists.txt)

#### O que faz e qual problema resolve
Configura via Devicetree o canal `6` do conversor analógico-digital `adc0` do ESP32 (associado à variável `adc_ldr`, indicando leitura de um fotoresistor LDR) e realiza **amostragem periódica a cada 300 ms**. Resolve o problema de aquisição determinística de grandezas físicas contínuas usando a abstração portátil de Devicetree do Zephyr.

#### Organização lógica no código
1. **Configuração de hardware em `app.overlay` (e consolidada em `analog/build/zephyr/zephyr.dts`):**
   * Cria o nó `/zephyr,user` com `io-channels = <&adc0 6>;` (linhas 3–7 de `app.overlay`).
   * Habilita `&adc0` (`status = "okay"`) e configura o subnó `channel@6` (linhas 9–22):
     * `reg = <6>` (canal 6)
     * `zephyr,gain = "ADC_GAIN_1_4"` (atenuação/ganho de 1/4)
     * `zephyr,reference = "ADC_REF_INTERNAL"` (referência interna)
     * `zephyr,acquisition-time = <ADC_ACQ_TIME_DEFAULT>`
     * `zephyr,resolution = <12>` (resolução de 12 bits, valores brutos na faixa $0\text{--}4095$)
2. **Estruturas de dados em `src/main.c`:**
   * `static const struct adc_dt_spec adc_ldr = ADC_DT_SPEC_GET_BY_IDX(ADC_NODE, 0);` (linha 7), onde `ADC_NODE` é `DT_PATH(zephyr_user)` (linha 5).
   * `int16_t buffer;` e `struct adc_sequence seq = {.buffer = &buffer, .buffer_size = sizeof(buffer)};` (linhas 11–14).
3. **Etapas principais:**
   * Verifica prontidão do controlador com `adc_is_ready_dt(&adc_ldr)` (linha 16).
   * Configura o canal no hardware com `adc_channel_setup_dt(&adc_ldr)` (linha 18).
   * Em `while (1)` (linhas 20–25):
     1. Inicializa os campos da sequência (`channels`, `resolution`, etc.) a partir do Devicetree usando `adc_sequence_init_dt(&adc_ldr, &seq)`.
     2. Executa a conversão síncrona com `adc_read_dt(&adc_ldr, &seq)`.
     3. Imprime o valor bruto em `buffer` (`printf("Valor lido...: %d\n", buffer)`).
     4. Suspende a *thread* por `k_msleep(300)` (taxa de amostragem aproximada de $\approx 3{,}33\text{ Hz}$).
4. **Observações de código:**
   * Não verifica o retorno de erro (`int < 0`) de `adc_channel_setup_dt` nem de `adc_read_dt`.
   * Usa `printf` sem `#include <stdio.h>`.
   * Imprime apenas a contagem bruta do ADC (não utiliza `adc_raw_to_millivolts_dt()` para converter para milivolts).

#### Papel em sistemas embarcados / tempo real no Zephyr
É o padrão oficial do Zephyr para **leitura de sensores analógicos desacoplada de registradores específicos da placa**. O uso de `k_msleep(300)` libera a CPU entre amostragens, permitindo convivência harmoniosa com outras *threads* (como filtragem, controle ou alertas).

#### Relação com a documentação oficial do Zephyr
* **ADC Driver API (`hardware/peripherals/adc/index.html`, `<zephyr/drivers/adc.h>`):** descreve `struct adc_dt_spec`, `ADC_DT_SPEC_GET_BY_IDX`, `adc_is_ready_dt()`, `adc_channel_setup_dt()`, `struct adc_sequence`, `adc_sequence_init_dt()` e `adc_read_dt()`.
* **Devicetree (`build/dts/index.html`):** padrão `zephyr,user` + `io-channels` para vincular canais ADC à aplicação sem alterar os arquivos `.dts` da placa.
* **Kconfig:** `CONFIG_ADC=y` (e `CONFIG_GPIO=y`) em `analog/prj.conf`.

---

## 3. Lacunas Identificadas (Limites das Fontes Permitidas)

Conforme solicitado, registram-se explicitamente as informações que **não podem ser determinadas** apenas a partir dos arquivos da pasta `Exemplos_Zephyr` e da documentação oficial do Zephyr:

1. **Ausência da definição do "problema proposto":**
   * Nenhum arquivo da pasta descreve qual problema específico de engenharia ou aplicação final deve ser resolvido.
   * Os arquivos `README.rst` e `tests.yaml` presentes em `alertas`, `comunicacao`, `jantar_fil`, `ksem`, `kthreads`, `pthread` e `semaforo` são cópias idênticas do template `samples/hello_world` do Zephyr e não documentam os exemplos nem um enunciado de projeto.
2. **Especificação física do hardware em `digital_io` e `analog`:**
   * Em `digital_io/src/main.c`, sabe-se que os pinos `18` e `19` de `gpio0` do ESP32 são usados como saída e entrada, mas **não consta na pasta** qual sensor/botão ou atuador/LED está conectado fisicamente, nem se há resistores de *pull-up/pull-down* externos (o código usa apenas `GPIO_INPUT`, sem `GPIO_PULL_UP` ou `GPIO_PULL_DOWN`).
   * Em `analog/src/main.c` e `analog/app.overlay`, o identificador `adc_ldr` sugere um fotoresistor (LDR) no canal `6` de `adc0`, mas **não há informação** sobre o circuito divisor de tensão, resistência fixa utilizada, faixa de tensão aplicada ao pino ou tabela de conversão para luminosidade/limiares.
3. **Critério real de disparo em `alertas`:**
   * `alertas/src/main.c` gera estímulos sintéticos com `rand() % 2`, não havendo indicação no código sobre qual sensor ou condição lógica real originaria o valor `1` (alerta).
4. **Ausência de artefatos de build em `ksem` e `jantar_fil`:**
   * Diferentemente das outras 7 pastas, `ksem` e `jantar_fil` não possuem diretório `build/` com `.config` ou `zephyr.dts` gerados. Assume-se apenas que `prj.conf` e `CMakeLists.txt` seguem o mesmo alvo (`esp32_devkitc/esp32/procpu`), pois não há arquivo `.config` compilado para confirmar as opções efetivas nesses dois projetos.
5. **Diretivas POSIX sobressalentes nos `prj.conf`:**
   * `kthreads`, `ksem`, `jantar_fil`, `comunicacao` e `alertas` contêm opções POSIX e de *threads* dinâmicas em `prj.conf` que não são usadas pelos respectivos `src/main.c`; apenas com o conteúdo da pasta não é possível afirmar se foram mantidas propositalmente para extensão futura ou apenas copiadas de um modelo base.

---

## 4. Componentes e Algoritmos Mais Relevantes (e Justificativa Técnica)

Como o enunciado específico do "problema proposto" não integra a pasta fornecida (lacuna 1 acima), a recomendação abaixo avalia quais algoritmos/componentes da pasta formam a **base mais relevante para resolver um problema típico de sistema embarcado de tempo real no Zephyr** (aquisição de sensores, processamento/decisão concorrente e atuação/alerta):

### 4.1. Núcleo Mais Relevante: Arquitetura de *Pipeline* (`alertas` + `comunicacao`)
* **Componentes:** *threads* nativas (`k_thread`), fila de mensagens (`k_msgq`) e semáforo binário (`k_sem`).
* **Justificativa:**
  1. **Desacoplamento produtor–consumidor (`comunicacao`):** `k_msgq` implementa transferência FIFO por cópia em $O(1)$ com capacidade limitada (`q_max_msgs`), evitando que uma tarefa rápida de aquisição perca leituras ou dispute memória compartilhada diretamente com a tarefa de processamento.
  2. **Reatividade orientada a eventos (`alertas`):** combinar `k_msgq` (passagem de dados) com `k_sem` (sinalização binária para uma tarefa atuadora) garante que a tarefa de alerta permaneça bloqueada (`K_FOREVER`) sem consumir CPU até que o evento realmente ocorra.
  3. **Correção obrigatória ao reaproveitar:** deve-se corrigir a ordem dos argumentos em `K_MSGQ_DEFINE(nome, sizeof(tipo), capacidade, alinhamento)` (corrigindo a inversão presente em `comunicacao` e `alertas`).

### 4.2. Camada de Aquisição e Atuação Física (`analog` + `digital_io`)
* **Componentes:** Driver ADC via Devicetree (`app.overlay` + `adc_dt_spec`) e Driver GPIO (`gpio0`).
* **Justificativa:**
  1. **`analog` é o modelo de referência para sensores:** demonstra o padrão oficial do Zephyr (`zephyr,user`, `io-channels`, `adc_dt_spec`, `adc_sequence_init_dt`, `adc_read_dt`) aliado a `k_msleep(300)` para amostragem periódica sem bloquear a CPU.
  2. **`digital_io` é relevante pela API GPIO, mas requer adaptação:** a leitura e escrita via `gpio_pin_configure`, `gpio_pin_get` e `gpio_pin_set` servem para interface digital (botões, chaves, relés, LEDs), porém o *polling* em `while (1)` sem `k_msleep` deve ser substituído por **interrupções GPIO** ou leitura periódica temporizada (e preferencialmente usando `gpio_dt_spec` no Devicetree).

### 4.3. Escolha entre APIs Nativas (`kthreads`/`ksem`) vs. POSIX (`pthread`/`semaforo`)
* **Mais relevantes para o problema no Zephyr:** as APIs nativas (**`kthreads`**, **`ksem`**) são preferíveis às equivalentes POSIX (**`pthread`**, **`semaforo`**).
* **Justificativa (código + documentação oficial):**
  1. No `.config` gerado para `pthread` e `semaforo`, a camada POSIX exige alocação adicional de *heap* (`CONFIG_HEAP_MEM_POOL_ADD_SIZE_POSIX_THREADS=256`, `CONFIG_HEAP_MEM_POOL_ADD_SIZE_POSIX_SEMAPHORES=256`) e traduz chamadas POSIX para objetos `k_thread` e semáforos do kernel.
  2. Na documentação oficial do Zephyr, `CONFIG_POSIX_API` é classificado como legado/congelado, enquanto as APIs nativas (`k_thread`, `k_sem`, `k_msgq`) dão controle explícito sobre prioridades preemptivas/cooperativas, tamanho exato de pilha (`K_THREAD_STACK_DEFINE`) e integração direta com ISRs (`k_sem_give`, `k_msgq_put` com `K_NO_WAIT`).
  3. **`pthread` e `semaforo` só se tornam mais relevantes** se o problema exigir explicitamente portabilidade com código C/POSIX existente.

### 4.4. Papel de `jantar_fil`
* **Relevância condicional:** o algoritmo de quebra de simetria / ordenação de recursos de `jantar_fil` torna-se essencial **se e somente se** o problema proposto exigir que múltiplas *threads* adquiram simultaneamente **dois ou mais recursos exclusivos compartilhados** (evitando *deadlock* por espera circular). Caso contrário, a comunicação por `k_msgq` (`comunicacao`/`alertas`) e a sinalização simples por `k_sem` (`ksem`) resolvem a coordenação com menor complexidade.

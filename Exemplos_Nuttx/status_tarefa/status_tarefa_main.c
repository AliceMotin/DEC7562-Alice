#include <nuttx/config.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sched.h>
#include <errno.h>

static int worker_task(int argc, char *argv[])
{
  printf("  [Worker] Tarefa auxiliar iniciada (PID: %d)\n", getpid());
  sleep(2);
  printf("  [Worker] Tarefa auxiliar finalizando\n");
  return 0;
}

static const char *state_to_str(uint8_t state)
{
  switch (state)
    {
      case 0: return "INVALID";
      case 1: return "PENDING";
      case 2: return "READYTORUN";
      case 3: return "RUNNING";
      case 4: return "INACTIVE";
      case 5: return "WAIT_SEM";
      case 6: return "WAIT_SIG";
      default: return "OTHER/BLOCKED";
    }
}

int main(int argc, FAR char *argv[])
{
  struct task_status_s st;
  int ret;

  printf("\n==================================================\n");
  printf("  Teste da Chamada de Sistema: task_getstatus     \n");
  printf("==================================================\n\n");

  //Teste 1: Consulta da propria tarefa (PID 0)
  printf("[Teste 1] Consultando status da propria tarefa (PID 0)...\n");
  ret = task_getstatus(0, &st);
  if (ret == 0)
    {
      printf("  -> [PASS] Retorno: %d\n", ret);
      printf("  -> PID: %d\n", st.pid);
      printf("  -> Nome: %s\n", st.name);
      printf("  -> Prioridade: %u (inicial: %u)\n", st.priority, st.init_priority);
      printf("  -> Estado: %u (%s)\n", st.task_state, state_to_str(st.task_state));
      printf("  -> Tipo de thread: %u (0=task, 1=pthread, 2=kernel)\n", st.ttype);
      printf("  -> Tamanho da pilha: %zu bytes\n", st.stack_size);
      printf("  -> Lockcount: %d\n", st.lockcount);
    }
  else
    {
      printf("  -> [FAIL] Retorno inesperado: %d, errno: %d\n", ret, errno);
    }

  //Teste 2: Verificacao do contador lockcount com sched_lock
  printf("\n[Teste 2] Verificando lockcount com sched_lock() e sched_unlock()...\n");
  sched_lock();
  task_getstatus(0, &st);
  printf("  -> Lockcount com preempcao travada: %d (esperado: >= 1)\n", st.lockcount);
  if (st.lockcount >= 1)
    {
      printf("  -> [PASS] sched_lock refletido corretamente na estrutura interna do TCB!\n");
    }
  else
    {
      printf("  -> [FAIL] lockcount nao incrementado.\n");
    }

  sched_unlock();
  task_getstatus(0, &st);
  printf("  -> Lockcount apos sched_unlock: %d (esperado: 0)\n", st.lockcount);
  if (st.lockcount == 0)
    {
      printf("  -> [PASS] Preempcao restaurada com sucesso!\n");
    }
  else
    {
      printf("  -> [FAIL] lockcount diferente de 0 apos unlock.\n");
    }

  //Teste 3: Consulta de outra tarefa via PID
  printf("\n[Teste 3] Criando tarefa auxiliar e consultando status por PID...\n");
  int worker_pid = task_create("worker_demo", 115, 2048, worker_task, NULL);
  if (worker_pid > 0)
    {
      printf("  -> Tarefa worker_demo criada com PID: %d\n", worker_pid);
      //Aguarda para que a tarefa execute
      usleep(50000);

      ret = task_getstatus(worker_pid, &st);
      if (ret == 0)
        {
          printf("  -> [PASS] Status da tarefa auxiliar obtido com sucesso:\n");
          printf("     PID: %d | Nome: %s | Prioridade: %u | Estado: %s | Pilha: %zu\n",
                 st.pid, st.name, st.priority, state_to_str(st.task_state), st.stack_size);
        }
      else
        {
          printf("  -> [FAIL] Erro ao consultar worker_pid: errno=%d\n", errno);
        }

      //Aguarda a tarefa auxiliar concluir
      sleep(3);
    }
  else
    {
      printf("  -> [FAIL] Falha ao criar tarefa auxiliar.\n");
    }

  //Testes de Erro e Validacao de Parametros
  printf("\n--- Testes de Validacao de Parametros e Tratamento de Erros ---\n");

  //Teste 4: Ponteiro de status NULL (deve falhar com EINVAL)
  printf("[Teste 4] Chamada com ponteiro NULL (task_getstatus(0, NULL))...\n");
  ret = task_getstatus(0, NULL);
  if (ret == -1 && errno == EINVAL)
    {
      printf("  -> [PASS] Retornou -1 e errno=EINVAL (%d) corretamente!\n", errno);
    }
  else
    {
      printf("  -> [FAIL] Retorno inesperado: %d, errno: %d (esperado: EINVAL=%d)\n",
             ret, errno, EINVAL);
    }

  //Teste 5: PID inexistente (deve falhar com ESRCH)
  printf("[Teste 5] Chamada com PID inexistente (task_getstatus(9999, &st))...\n");
  ret = task_getstatus(9999, &st);
  if (ret == -1 && errno == ESRCH)
    {
      printf("  -> [PASS] Retornou -1 e errno=ESRCH (%d) corretamente!\n", errno);
    }
  else
    {
      printf("  -> [FAIL] Retorno inesperado: %d, errno: %d (esperado: ESRCH=%d)\n",
             ret, errno, ESRCH);
    }

  //Teste 6: PID negativo invalido (deve falhar com EINVAL)
  printf("[Teste 6] Chamada com PID negativo (task_getstatus(-5, &st))...\n");
  ret = task_getstatus(-5, &st);
  if (ret == -1 && errno == EINVAL)
    {
      printf("  -> [PASS] Retornou -1 e errno=EINVAL (%d) corretamente!\n", errno);
    }
  else
    {
      printf("  -> [FAIL] Retorno inesperado: %d, errno: %d (esperado: EINVAL=%d)\n",
             ret, errno, EINVAL);
    }

  printf("\n==================================================\n");
  printf("  Fim dos testes da chamada task_getstatus\n");
  printf("==================================================\n\n");

  return 0;
}

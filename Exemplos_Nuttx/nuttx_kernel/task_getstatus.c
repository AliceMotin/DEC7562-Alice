#include <nuttx/config.h>

#include <sys/types.h>
#include <sched.h>
#include <string.h>
#include <errno.h>

#include <nuttx/irq.h>
#include <nuttx/sched.h>

#include "sched/sched.h"
#include "task/task.h"

//função que acessa o status da task, retornando um ponteiro para a estrutura task_status_s
//função que acessa as estruturas de dados internas do escalonador
int nxtask_getstatus(pid_t pid, FAR struct task_status_s *status)
{
  //FAR é uma convensão do NuttX para indicar que o ponteiro pode apontar para uma região de memória 
  //que não está no mesmo segmento de memória do código, como em sistemas embarcados com memória segmentada.
  FAR struct tcb_s *tcb;
  //irqstate_t é um tipo de dado usado para armazenar o estado das interrupções do sistema. 
  //Ele é usado para salvar o estado atual das interrupções antes de entrar em uma seção crítica e 
  //restaurá-lo depois.
  irqstate_t flags;

  if (status == NULL || pid < 0)
    {
      return -EINVAL;
    }

  flags = enter_critical_section();

  if (pid == 0)
    {
      tcb = this_task();
    }
  else
    {
      tcb = nxsched_get_tcb(pid);
    }

  if (tcb == NULL)
    {
      leave_critical_section(flags);
      return -ESRCH;
    }

  status->pid           = tcb->pid;
  status->priority      = tcb->sched_priority;
  status->init_priority = tcb->init_priority;
  status->task_state    = (uint8_t)tcb->task_state;
  status->ttype         = (uint8_t)((tcb->flags & TCB_FLAG_TTYPE_MASK) >>
                                    TCB_FLAG_TTYPE_SHIFT);
  status->stack_size    = tcb->adj_stack_size;
  status->lockcount     = tcb->lockcount;

#if CONFIG_TASK_NAME_SIZE > 0
  strlcpy(status->name, get_task_name(tcb), sizeof(status->name));
#else
  strlcpy(status->name, "<noname>", sizeof(status->name));
#endif

  leave_critical_section(flags);
  return OK;
}

int task_getstatus(pid_t pid, FAR struct task_status_s *status)
{
  int ret = nxtask_getstatus(pid, status);

  if (ret < 0)
    {
      set_errno(-ret);
      return ERROR;
    }

  return OK;
}

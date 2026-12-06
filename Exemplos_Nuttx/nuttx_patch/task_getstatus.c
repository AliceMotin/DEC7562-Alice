#include <nuttx/config.h>

#include <sys/types.h>
#include <sched.h>
#include <string.h>
#include <errno.h>

#include <nuttx/irq.h>
#include <nuttx/sched.h>

#include "sched/sched.h"
#include "task/task.h"

int nxtask_getstatus(pid_t pid, FAR struct task_status_s *status)
{
  FAR struct tcb_s *tcb;

  irqstate_t flags;

  if (status == NULL || pid < 0)
    {
      return -EINVAL; //argumento inválido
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
      return -ESRCH; //No such process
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

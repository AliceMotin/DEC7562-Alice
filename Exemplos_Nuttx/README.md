# Segundo Trabalho Prático — DEC7562 (UFSC)

**Aluna:** Alice Motin | **Prof.:** Anderson Luiz Fernandes Perez

## Ideia Geral

Implementação da chamada de sistema `task_getstatus(pid, status)` no kernel do Apache NuttX para consultar dados do TCB de uma tarefa ativa ou da própria tarefa (`pid == 0`), preenchendo `struct task_status_s` e tratando erros via `errno` (`EINVAL` e `ESRCH`).

## O que foi feito

- **Kernel:** Adição de `task_getstatus.c` e registro da syscall (`sched.h`, `task.h`, `Make.defs`, `CMakeLists.txt`, `syscall.csv` e `syscall_lookup.h`), com leitura protegida do TCB.
- **Teste (`status_tarefa`):** Aplicação no NuttShell validando consulta própria (`pid = 0`), efeito de `sched_lock()`/`sched_unlock()`, consulta de outra tarefa por PID e casos de erro (`NULL`, PID inexistente e PID negativo).
- **Execução:** Compilação para ESP32-DevKitC no NuttX, gravação via `make download` e execução do comando `status_tarefa` no terminal serial.

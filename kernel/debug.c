// kernel/debug.c
#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

// External symbols
extern struct proc proc[NPROC];
extern char end[];

// Parse string to integer
int
atoi(const char *s)
{
  int n = 0;
  while(*s >= '0' && *s <= '9') {
    n = n * 10 + (*s - '0');
    s++;
  }
  return n;
}

// Command: help
void
cmd_help(void)
{
  printf("\nKernel Debug Shell Commands:\n");
  printf("  help       - Show this help\n");
  printf("  ps         - List all processes\n");
  printf("  proc <pid> - Show process details\n");
  printf("  mem        - Show memory stats\n");
  printf("  exit       - Exit (or press Ctrl+P)\n\n");
}

// Command: ps
void
cmd_ps(void)
{
  static char *states[] = {
    [UNUSED]    "unused",
    [USED]      "used",
    [SLEEPING]  "sleep",
    [RUNNABLE]  "runble",
    [RUNNING]   "run",
    [ZOMBIE]    "zombie"
  };
  
  printf("\nPID\tSTATE\t\tNAME\n");
  
  struct proc *p;
  for(p = proc; p < &proc[NPROC]; p++) {
    if(p->state == UNUSED)
      continue;
    printf("%d\t%s\t\t%s\n", p->pid, states[p->state], p->name);
  }
  printf("\n");
}

// Command: proc <pid>
void
cmd_proc(int pid)
{
  struct proc *p;
  int found = 0;
  
  for(p = proc; p < &proc[NPROC]; p++) {
    if(p->pid == pid) {
      found = 1;
      printf("\n=== Process %d ===\n", pid);
      printf("Name:       %s\n", p->name);
      printf("State:      %d\n", p->state);
      printf("Parent:     %d\n", p->parent ? p->parent->pid : 0);
      printf("Size:       %ld bytes\n", (uint64)p->sz);
      printf("Pagetable:  %p\n", p->pagetable);
      printf("Trapframe:  %p\n", p->trapframe);
      printf("Killed:     %d\n", p->killed);
      printf("\n");
      break;
    }
  }
  
  if(!found)
    printf("\nProcess %d not found\n\n", pid);
}

// Command: mem
void
cmd_mem(void)
{
  int free_pages = count_free_pages();
  
  printf("\n=== Memory Stats ===\n");
  printf("Free pages:  %d\n", free_pages);
  printf("Free memory: %d KB\n", (free_pages * PGSIZE) / 1024);
  printf("Page size:   %d bytes\n", PGSIZE);
  printf("Phys memory: %p - %p\n", end, (void*)PHYSTOP);
  printf("\n");
}

// Main command executor
void
debug_execute(char *cmd)
{
  // Skip leading spaces
  while(*cmd == ' ' || *cmd == '\t')
    cmd++;
  
  // Empty command
  if(cmd[0] == 0 || cmd[0] == '\n')
    return;
  
  // Parse commands
  if(strcmp(cmd, "help") == 0) {
    cmd_help();
  }
  else if(strcmp(cmd, "ps") == 0) {
    cmd_ps();
  }
  else if(strcmp(cmd, "mem") == 0) {
    cmd_mem();
  }
  else if(strcmp(cmd, "exit") == 0) {
    printf("\nPress Ctrl+P to exit debug shell\n\n");
  }
  else if(strncmp(cmd, "proc ", 5) == 0) {
    char *arg = cmd + 5;
    while(*arg == ' ') arg++;
    
    if(*arg >= '0' && *arg <= '9') {
      int pid = atoi(arg);
      cmd_proc(pid);
    } else {
      printf("\nUsage: proc <pid>\n\n");
    }
  }
  else {
    printf("\nUnknown command: %s\n", cmd);
    printf("Type 'help' for commands\n\n");
  }
}

// kernel/debug.c
#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"


// Flag để track KDB state
static int kdb_active = 0;

int
kdb_is_active(void)
{
  return kdb_active;
}

void
kdb_set_active(int active)
{
  kdb_active = active;
}


struct process_snapshot {
  uint64 timestamp;      // When snapshot taken (ticks)
  int pid;              // Process ID
  uint64 sz;            // Memory size
  enum procstate state; // Process state
  char name[16];        // Process name
  uint32 checksum;      // Memory checksum (simple)
};

#define MAX_SNAPSHOTS 100
static struct process_snapshot snapshots[MAX_SNAPSHOTS];
static int snapshot_idx = 0;

extern uint ticks;  // Timer ticks from kernel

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


uint32
calculate_checksum(struct proc *p)
{
  uint32 checksum = 0;
  
  // Simple hash based on size and state
  // (Real implementation would hash actual memory)
  checksum = (uint32)p->sz;
  checksum ^= (uint32)(p->state << 16);
  checksum ^= (uint32)((uint64)p->pagetable >> 32);
  
  return checksum;
}

void
take_all_snapshots(void)
{
  struct proc *p;
  
  for(p = proc; p < &proc[NPROC]; p++) {
    if(p->state == UNUSED) continue;
    
    struct process_snapshot *snap = &snapshots[snapshot_idx];
    snap->timestamp = ticks;
    snap->pid = p->pid;
    snap->sz = p->sz;
    snap->state = p->state;
    snap->checksum = calculate_checksum(p);
    
    // Copy name safely
    int i;
    for(i = 0; i < 15 && p->name[i]; i++) {
      snap->name[i] = p->name[i];
    }
    snap->name[i] = 0;
    
    snapshot_idx = (snapshot_idx + 1) % MAX_SNAPSHOTS;
  }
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

  printf("  snapshot   - Take snapshot now\n"); 
  printf("  snapshots [pid] - List all snapshots\n");
  printf("  compare <id1> <id2> - Compare two snapshots\n");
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


void
cmd_snapshots(int pid)
{
  printf("\n");
  if(pid > 0) {
    printf("Snapshot History for PID %d:\n", pid);
  } else {
    printf("All Process Snapshots:\n");
  }
  printf("\n");
  
  printf("+------+--------+-----+----------+--------+--------------+\n");
  printf("|  ID  |  TICK  | PID |  STATE   |  SIZE  |     NAME     |\n");
  printf("+------+--------+-----+----------+--------+--------------+\n");
  
  static char *states[] = {
    [UNUSED]    "unused  ",
    [USED]      "used    ",
    [SLEEPING]  "sleep   ",
    [RUNNABLE]  "runnable",
    [RUNNING]   "running ",
    [ZOMBIE]    "zombie  "
  };
  
  int count = 0;
  int i;
  for(i = 0; i < MAX_SNAPSHOTS; i++) {
    struct process_snapshot *s = &snapshots[i];
    
    if(s->timestamp == 0) continue;  // Empty slot
    if(pid > 0 && s->pid != pid) continue;  // Filter by PID
    
    printf("| %d | %d | %d | %s | %d KB| %s |\n",
           i,
           (int)s->timestamp,
           s->pid,
           states[s->state],
           (int)(s->sz / 1024),
           s->name);
    count++;
  }
  
  printf("+------+--------+-----+----------+--------+--------------+\n");
  printf("Total: %d snapshot(s)\n\n", count);
}

void
cmd_compare(int id1, int id2)
{
  // ===== DEBUG OUTPUT =====
  printf("\n========== DEBUG INFO ==========\n");
  printf("Comparing snapshot #%d with #%d\n", id1, id2);
  printf("================================\n");
  
  // Validate IDs
  if(id1 >= MAX_SNAPSHOTS || id2 >= MAX_SNAPSHOTS || id1 < 0 || id2 < 0) {
    printf("\nInvalid snapshot IDs (must be 0-%d)\n", MAX_SNAPSHOTS-1);
    printf("Use 'snapshots' to see valid IDs\n\n");
    return;
  }
  
  struct process_snapshot *s1 = &snapshots[id1];
  struct process_snapshot *s2 = &snapshots[id2];
  
  // ===== DEBUG: Show what we retrieved =====
  printf("\nSnapshot #%d data:\n", id1);
  printf("  - PID:       %d\n", s1->pid);
  printf("  - Name:      %s\n", s1->name);
  printf("  - Timestamp: %d\n", (int)s1->timestamp);
  printf("  - State:     %d\n", s1->state);
  printf("  - Size:      %ld KB\n", s1->sz / 1024);
  
  printf("\nSnapshot #%d data:\n", id2);
  printf("  - PID:       %d\n", s2->pid);
  printf("  - Name:      %s\n", s2->name);
  printf("  - Timestamp: %d\n", (int)s2->timestamp);
  printf("  - State:     %d\n", s2->state);
  printf("  - Size:      %ld KB\n", s2->sz / 1024);
  printf("================================\n\n");
  
  // Check if snapshots exist
  if(s1->timestamp == 0 || s2->timestamp == 0) {
    printf("\nSnapshot not found\n");
    if(s1->timestamp == 0) printf("  Snapshot #%d is empty\n", id1);
    if(s2->timestamp == 0) printf("  Snapshot #%d is empty\n", id2);
    printf("\n");
    return;
  }
  
  // Check same process
  if(s1->pid != s2->pid) {
    printf("\nDifferent processes!\n");
    printf("  Snapshot #%d: PID %d (%s)\n", id1, s1->pid, s1->name);
    printf("  Snapshot #%d: PID %d (%s)\n", id2, s2->pid, s2->name);
    printf("\nCan only compare snapshots of the same process\n\n");
    return;
  }
  
  // Display comparison
  printf("\n");
  printf("========================================================\n");
  printf("       Snapshot Comparison: #%d -> #%d\n", id1, id2);
  printf("       Process: %s (PID %d)\n", s1->name, s1->pid);
  printf("========================================================\n");
  
  // Time Delta
  long time_delta = (long)s2->timestamp - (long)s1->timestamp;
  printf("  Time Delta:     %ld ticks (%ld.%ld sec)\n",
         time_delta, time_delta / 10, time_delta % 10);
  
  // Memory Size Change
  printf("  Memory Size:    %ld KB -> %ld KB",
         s1->sz / 1024, s2->sz / 1024);
  
  if(s2->sz != s1->sz) {
    long delta = (long)s2->sz - (long)s1->sz;
    if(delta > 0) {
      printf(" (+%ld KB)", delta / 1024);
    } else {
      printf(" (%ld KB)", delta / 1024);
    }
  } else {
    printf(" (no change)");
  }
  printf("\n");
  
  // State Change
  static char *states[] = {
    [UNUSED]    "UNUSED",
    [USED]      "USED",
    [SLEEPING]  "SLEEPING",
    [RUNNABLE]  "RUNNABLE",
    [RUNNING]   "RUNNING",
    [ZOMBIE]    "ZOMBIE"
  };
  
  printf("  State:          %s -> %s", states[s1->state], states[s2->state]);
  
  if(s2->state != s1->state) {
    printf(" (changed)");
  } else {
    printf(" (same)");
  }
  printf("\n");
  
  // Memory Checksum (detect modifications)
  printf("  Memory Hash:    0x%x -> 0x%x", s1->checksum, s2->checksum);
  
  if(s2->checksum != s1->checksum) {
    printf(" (modified)");
  } else {
    printf(" (same)");
  }
  printf("\n");
  
  printf("========================================================\n");
  
  // Summary
  printf("\n");
  if(s2->sz > s1->sz && s2->checksum != s1->checksum) {
    printf("WARNING: Potential memory leak detected!\n");
    printf("  Memory grew by %ld KB and content changed\n", 
           ((long)s2->sz - (long)s1->sz) / 1024);
  } else if(s2->state != s1->state) {
    printf("INFO: Process state transition detected\n");
    printf("  %s -> %s\n", states[s1->state], states[s2->state]);
  } else if(s2->sz == s1->sz && s2->checksum == s1->checksum) {
    printf("OK: Process appears stable (no significant changes)\n");
  }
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

  else if(strcmp(cmd, "snapshot") == 0) {           // ← THÊM BLOCK NÀY
    take_all_snapshots();
    printf("\nSnapshot taken! Use 'snapshots' to view.\n\n");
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

  else if(strcmp(cmd, "snapshots") == 0) {
    cmd_snapshots(0);  // Show all
  }
  else if(strncmp(cmd, "snapshots ", 10) == 0) {
    char *arg = cmd + 10;
    while(*arg == ' ') arg++;
    if(*arg >= '0' && *arg <= '9') {
      int pid = atoi(arg);
      cmd_snapshots(pid);
    } else {
      printf("\nUsage: snapshots [pid]\n\n");
    }
  }
  else if(strncmp(cmd, "compare ", 8) == 0) {
    char *arg = cmd + 8;
    while(*arg == ' ') arg++;
    
    // Parse first ID
    int id1 = 0;
    if(*arg >= '0' && *arg <= '9') {
      id1 = atoi(arg);
      
      // Skip to second ID
      while(*arg >= '0' && *arg <= '9') arg++;
      while(*arg == ' ') arg++;
      
      // Parse second ID
      if(*arg >= '0' && *arg <= '9') {
        int id2 = atoi(arg);
        cmd_compare(id1, id2);
      } else {
        printf("\nUsage: compare <id1> <id2>\n");
        printf("Example: compare 5 10\n\n");
      }
    } else {
      printf("\nUsage: compare <id1> <id2>\n");
      printf("Example: compare 5 10\n\n");
    }
  }

  else {
    printf("\nUnknown command: %s\n", cmd);
    printf("Type 'help' for commands\n\n");
  }


}
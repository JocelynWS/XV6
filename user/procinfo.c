#include "kernel/types.h"
#include "kernel/stat.h"
#include "user.h"

int
main(void)
{
  printf("user: calling procinfo() syscall\n");
  procinfo();
  printf("user: procinfo() returned to hoang ha 20233847\n");
  exit(0);
}
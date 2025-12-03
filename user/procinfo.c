#include "kernel/types.h"
#include "kernel/stat.h"
#include "user.h"

int
main(void)
{
  printf("user: calling procinfo() syscall\n");
  procinfo();
  printf("user: procinfo() returned to ha lan 20233861\n");
  exit(0);
}
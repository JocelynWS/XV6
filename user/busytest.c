#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int main(void) {
    printf("Process %d starting BUSY loop...\n", getpid());
    
    volatile int sum = 0;
    
    // Loop NHIỀU HƠN và có sleep để dễ snapshot
    for (int i = 0; i < 100; i++) {
        // Busy work
        for (int j = 0; j < 100000; j++) {
            sum += j * j;
        }
        
        printf("PID %d: iteration %d (sum=%d)\n", getpid(), i, sum);
        sleep(5);  // Sleep 0.5 giây để dễ bắt
    }
    
    printf("Process %d done (final sum=%d)\n", getpid(), sum);
    exit(0);
}